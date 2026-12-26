/*
 * obsidian_tools.c — on-device tool/script layer for Obsidian AI.
 *
 * Native (pure C, POSIX) implementations of the agent's local tools so the
 * background agent works without leaning on the JVM for the heavy lifting:
 *   - run_bash (fork/exec + poll, 25s timeout, merged stdout/stderr, capped output)
 *   - list_files / read_file / grep_search / edit_file / write_new_file
 *   - path confinement (repo root) + a bash safety denylist (native port of
 *     SafetyGuard.java; defense in depth, no JVM round-trip)
 *
 * Every public function returns a malloc'd UTF-8 string; caller frees it.
 */
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <poll.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define MAX_OUTPUT_CAPACITY (24000)
#define GREP_MAX_MATCHES (80)
#define LIST_MAX_ENTRIES (300)
#define FILE_READ_LIMIT (1024 * 1024)
#define GREP_FILE_LIMIT (512 * 1024)

/* ------------------------------------------------------------ str helpers */
static char *str_dup_n(const char *s, size_t n) {
    char *out = (char *)malloc(n + 1);
    if (!out) return NULL;
    memcpy(out, s, n);
    out[n] = '\0';
    return out;
}
static char *str_dup(const char *s) { return str_dup_n(s ? s : "", s ? strlen(s) : 0); }
static char *str_lower(const char *s) {
    size_t n = strlen(s);
    char *out = (char *)malloc(n + 1);
    if (!out) return NULL;
    for (size_t i = 0; i < n; i++) out[i] = (char)tolower((unsigned char)s[i]);
    out[n] = '\0';
    return out;
}
static int contains_ci(const char *lower_hay, const char *lower_needle) {
    return strstr(lower_hay, lower_needle) != NULL;
}
/* word-boundary search in a lowercased haystack */
static int contains_word(const char *lower_hay, const char *word) {
    size_t wl = strlen(word);
    const char *p = lower_hay;
    while ((p = strstr(p, word)) != NULL) {
        int left_ok = (p == lower_hay) || !isalnum((unsigned char)p[-1]);
        int right_ok = (p[wl] == '\0') || !isalnum((unsigned char)p[wl]);
        if (left_ok && right_ok) return 1;
        p++;
    }
    return 0;
}

typedef struct { char *data; size_t len, cap; } strbuf;
static int sb_init(strbuf *b) {
    b->data = (char *)malloc(64);
    b->len = 0;
    b->cap = 64;
    if (b->data) b->data[0] = '\0';
    return b->data != NULL;
}
static void sb_destroy(strbuf *b) { free(b->data); b->data = NULL; b->len = b->cap = 0; }
static void sb_reserve(strbuf *b, size_t extra) {
    if (b->len + extra + 1 <= b->cap) return;
    size_t ncap = b->cap * 2;
    while (ncap < b->len + extra + 1) ncap *= 2;
    char *nd = (char *)realloc(b->data, ncap);
    if (nd) { b->data = nd; b->cap = ncap; }
}
static void sb_putn(strbuf *b, const char *s, size_t n) {
    sb_reserve(b, n);
    memcpy(b->data + b->len, s, n);
    b->len += n;
    b->data[b->len] = '\0';
}
static void sb_puts(strbuf *b, const char *s) { sb_putn(b, s, strlen(s)); }
static void sb_printf(strbuf *b, const char *fmt, ...) {
    char tmp[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(tmp, sizeof(tmp), fmt, ap);
    va_end(ap);
    sb_puts(b, tmp);
}
static char *sb_finish(strbuf *b) {
    if (!b->data) return str_dup("ERROR: out of memory");
    return b->data;
}

/* ----------------------------------------------- path confinement (safe) */
/* Resolve rel inside root. Returns malloc'd absolute path, or NULL if unsafe.
 * Rejects absolute paths, "..", .git and .obsidian_ai_meta.json segments, and
 * any target whose canonical path escapes root (symlink-safe: each existing
 * component is canonicalized with realpath()).                             */
static char *resolve_safe(const char *root, const char *rel) {
    if (!root || !*root || !rel || !*rel) return NULL;

    char clean[PATH_MAX];
    size_t j = 0;
    const char *s = rel;
    while (s[0] == '.' && s[1] == '/') s += 2;
    for (size_t i = 0; s[i] && j < sizeof(clean) - 1; i++) {
        char c = s[i];
        clean[j++] = (c == '\\') ? '/' : c;
    }
    clean[j] = '\0';
    if (clean[0] == '\0' || clean[0] == '/') return NULL;

    /* segment-level validation */
    char token[PATH_MAX];
    size_t k = 0;
    for (size_t i = 0;; i++) {
        char c = clean[i];
        if (c == '/' || c == '\0') {
            token[k] = '\0';
            if (k > 0) {
                if (strcmp(token, "..") == 0) return NULL;
                if (strcmp(token, ".git") == 0) return NULL;
                if (strcmp(token, ".obsidian_ai_meta.json") == 0) return NULL;
            }
            k = 0;
            if (c == '\0') break;
        } else if (k < sizeof(token) - 1) {
            token[k++] = c;
        }
    }

    char rootcanon[PATH_MAX];
    if (!realpath(root, rootcanon)) return NULL;

    /* walk components: canonicalize existing ones, append the rest lexically */
    char final_path[PATH_MAX];
    snprintf(final_path, sizeof(final_path), "%s", rootcanon);
    const char *rest = clean;
    while (*rest) {
        while (*rest == '/') rest++;
        if (!*rest) break;
        const char *slash = strchr(rest, '/');
        size_t sl = slash ? (size_t)(slash - rest) : strlen(rest);
        char next[2 * PATH_MAX];
        snprintf(next, sizeof(next), "%s/%.*s", final_path, (int)sl, rest);
        struct stat s2;
        if (stat(next, &s2) == 0) {
            char canon[PATH_MAX];
            if (realpath(next, canon)) {
                memcpy(final_path, canon, strlen(canon) + 1);
            } else {
                size_t nl = strlen(next);
                if (nl >= sizeof(final_path)) nl = sizeof(final_path) - 1;
                memcpy(final_path, next, nl);
                final_path[nl] = '\0';
            }
            rest = slash ? slash + 1 : "";
        } else {
            /* nothing exists below this point — append the remainder lexically;
             * it contains no ".." by construction, so it stays inside root */
            size_t fl = strlen(final_path);
            if (fl + 1 + strlen(rest) >= sizeof(final_path)) return NULL;
            final_path[fl] = '/';
            memcpy(final_path + fl + 1, rest, strlen(rest) + 1);
            break;
        }
    }

    size_t rl = strlen(rootcanon);
    if (!(strncmp(final_path, rootcanon, rl) == 0 && (final_path[rl] == '/' || final_path[rl] == '\0'))) {
        return NULL;
    }
    return str_dup(final_path);
}

static char *rel_from_root(const char *root, const char *abs) {
    size_t rl = strlen(root);
    const char *p = abs;
    if (strncmp(abs, root, rl) == 0) {
        p = abs + rl;
        while (*p == '/' || *p == '\\') p++;
    }
    char *out = str_dup(p);
    for (char *c = out; *c; c++) if (*c == '\\') *c = '/';
    return out;
}

/* ------------------------------------------------- bash safety (native) */
/* Returns NULL when allowed, otherwise malloc'd "BLOCKED_BY_SAFETY_GUARD: ..." */
char *obsidian_check_bash_command(const char *raw_command, const char *repo_root) {
    const char *why = NULL;
    if (!raw_command || !*raw_command) {
        return str_dup("BLOCKED_BY_SAFETY_GUARD: Empty bash command");
    }
    char *lower = str_lower(raw_command);
    char *root_lower = repo_root ? str_lower(repo_root) : NULL;
    if (!lower || (repo_root && !root_lower)) {
        free(lower);
        free(root_lower);
        return str_dup("BLOCKED_BY_SAFETY_GUARD: out of memory");
    }

    if (contains_ci(lower, ":(){:|:&};:") || contains_ci(lower, ":(){ :|:& };:")) {
        why = "Fork bomb blocked";
        goto out;
    }
    if (contains_ci(lower, "gh repo delete") ||
        (contains_ci(lower, "api.github.com/repos") && contains_ci(lower, "delete"))) {
        why = "Repository deletion commands are strictly forbidden";
        goto out;
    }
    /* dangerous rm — require recursive+force flags AND a protected target */
    for (const char *p = lower; (p = strstr(p, "rm ")) != NULL; p += 2) {
        const char *q = p + 3;
        while (*q == ' ') q++;
        int rf = 0;
        for (;;) {
            int rflag = 0, fflag = 0;
            if (*q != '-') break;
            q++;
            while (*q && *q != ' ') {
                if (*q == 'r' || *q == 'R') rflag = 1;
                if (*q == 'f' || *q == 'F') fflag = 1;
                q++;
            }
            if (rflag && fflag) rf = 1;
            while (*q == ' ') q++;
        }
        if (!rf) continue;
        const char *seg_end = q;
        while (*seg_end && *seg_end != ';' && *seg_end != '|' && *seg_end != '&' && *seg_end != '\n') seg_end++;
        const char *w = q;
        while (w < seg_end) {
            while (w < seg_end && isspace((unsigned char)*w)) w++;
            const char *we = w;
            while (we < seg_end && !isspace((unsigned char)*we)) we++;
            size_t wl = (size_t)(we - w);
            if (wl > 0 && wl < PATH_MAX) {
                char word[PATH_MAX];
                memcpy(word, w, wl);
                word[wl] = '\0';
                if (word[0] == '/' || strcmp(word, ".") == 0 || strcmp(word, "..") == 0 ||
                    strcmp(word, "*") == 0 || strcmp(word, "~") == 0 ||
                    strncmp(word, "../", 3) == 0 || strstr(word, ".git") != NULL ||
                    strstr(word, "obsidian_ai_meta.json") != NULL ||
                    (root_lower && strcmp(word, root_lower) == 0)) {
                    why = "Recursive or root-level deletion is blocked to protect the repository";
                    goto out;
                }
            }
            w = we;
        }
    }
    if (contains_ci(lower, "rmdir .") ||
        (contains_ci(lower, "find ") && contains_ci(lower, "-delete") &&
         (contains_ci(lower, "find .") || contains_ci(lower, "find /")))) {
        why = "Recursive or root-level deletion is blocked to protect the repository";
        goto out;
    }
    if (contains_ci(lower, "mkfs") || contains_ci(lower, "fdisk") || contains_ci(lower, "parted") ||
        contains_ci(lower, "wipefs") || contains_ci(lower, "dd if=") || contains_ci(lower, "reboot") ||
        contains_ci(lower, "shutdown") || contains_ci(lower, "poweroff") || contains_ci(lower, "halt") ||
        contains_word(lower, "sudo") || contains_word(lower, "su")) {
        why = "Privileged or destructive system command blocked";
        goto out;
    }
    if ((contains_ci(lower, "curl") || contains_ci(lower, "wget") || contains_ci(lower, "fetch")) &&
        (contains_ci(lower, "| sh") || contains_ci(lower, "|sh") || contains_ci(lower, "| bash") ||
         contains_ci(lower, "|bash") || contains_ci(lower, "| ash") || contains_ci(lower, "|ash") ||
         contains_ci(lower, "| zsh") || contains_ci(lower, "|zsh"))) {
        why = "Piping remote scripts directly into a shell is blocked";
        goto out;
    }
    if (contains_ci(lower, "git push") &&
        (contains_ci(lower, "--force") || contains_ci(lower, "-f ") || contains_ci(lower, "force-with-lease")) &&
        (contains_word(lower, "main") || contains_word(lower, "master"))) {
        why = "Force-pushing protected main/master branch is blocked";
        goto out;
    }
    if (contains_ci(lower, "git push") &&
        (contains_ci(lower, "--delete main") || contains_ci(lower, "--delete master") ||
         contains_ci(lower, ":main") || contains_ci(lower, ":master"))) {
        why = "Deleting protected main/master branch is blocked";
        goto out;
    }
    if (contains_ci(lower, ".obsidian_ai_meta.json") &&
        (contains_ci(lower, "rm ") || contains_ci(lower, "mv ") || contains_ci(lower, ">"))) {
        why = "Modifying internal workspace metadata is blocked";
        goto out;
    }
    if (contains_ci(lower, "/data/data/") || contains_ci(lower, "/data/user/") ||
        contains_ci(lower, "/system/") || contains_ci(lower, "/vendor/") ||
        contains_ci(lower, "/proc/") || contains_ci(lower, "/sdcard/") ||
        contains_ci(lower, "/storage/") || contains_ci(lower, "shared_prefs") ||
        contains_ci(lower, "obsidian_prefs")) {
        why = "Access outside the repository sandbox to system or app-private paths is blocked";
        goto out;
    }
    if (root_lower &&
        (contains_ci(lower, "rm -rf ") || contains_ci(lower, "rm -fr ")) &&
        contains_ci(lower, root_lower)) {
        why = "Deleting repository root directory is forbidden";
        goto out;
    }
    if (contains_ci(lower, "../..") || contains_ci(lower, ".. /")) {
        why = "Parent directory traversal in shell command is blocked";
        goto out;
    }

out:
    free(lower);
    free(root_lower);
    if (!why) return NULL;
    {
        char msg[512];
        snprintf(msg, sizeof(msg), "BLOCKED_BY_SAFETY_GUARD: %s", why);
        return str_dup(msg);
    }
}

/* ------------------------------------------------------------ file utils */
static int read_file_full(const char *path, unsigned char **out, size_t *out_len, size_t limit) {
    int fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0) return -1;
    struct stat st;
    if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode)) { close(fd); errno = EINVAL; return -1; }
    if ((size_t)st.st_size > limit) { close(fd); errno = EFBIG; return -1; }
    unsigned char *buf = (unsigned char *)malloc((size_t)st.st_size + 1);
    if (!buf) { close(fd); return -1; }
    size_t done = 0, size = (size_t)st.st_size;
    while (done < size) {
        ssize_t n = read(fd, buf + done, size - done);
        if (n <= 0) { free(buf); close(fd); return -1; }
        done += (size_t)n;
    }
    close(fd);
    buf[done] = '\0';
    *out = buf;
    *out_len = done;
    return 0;
}
static int looks_binary(const unsigned char *b, size_t n) {
    size_t lim = n < 512 ? n : 512;
    for (size_t i = 0; i < lim; i++) if (b[i] == 0) return 1;
    return 0;
}
static void normalize_crlf(unsigned char *buf, size_t *len) {
    size_t j = 0;
    for (size_t i = 0; i < *len; i++) {
        if (buf[i] == '\r' && i + 1 < *len && buf[i + 1] == '\n') continue;
        buf[j++] = buf[i];
    }
    buf[j] = '\0';
    *len = j;
}
/* create directory chain for the parent directory of path */
static int mkdirs_parent(const char *path) {
    char tmp[PATH_MAX];
    snprintf(tmp, sizeof(tmp), "%s", path);
    char *last = strrchr(tmp, '/');
    if (!last) return 0;
    *last = '\0'; /* operate on the directory part only, never on the filename */
    for (char *p = tmp + 1; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            if (strlen(tmp) > 0 && mkdir(tmp, 0755) != 0 && errno != EEXIST) return -1;
            *p = '/';
        }
    }
    if (mkdir(tmp, 0755) != 0 && errno != EEXIST) return -1;
    return 0;
}

/* ---------------------------------------------------------- tools: read */
char *obsidian_read_file_range(const char *root, const char *rel, int start_line, int end_line) {
    char *abs = resolve_safe(root, rel);
    if (!abs) {
        char msg[700];
        snprintf(msg, sizeof(msg), "ERROR: BLOCKED_BY_SAFETY_GUARD: File path is outside or protected: %s", rel ? rel : "");
        return str_dup(msg);
    }
    struct stat st;
    if (stat(abs, &st) != 0 || !S_ISREG(st.st_mode)) {
        char msg[600];
        snprintf(msg, sizeof(msg), "ERROR: File not found: %s", rel);
        free(abs);
        return str_dup(msg);
    }
    if ((size_t)st.st_size > FILE_READ_LIMIT) {
        char msg[256];
        snprintf(msg, sizeof(msg), "ERROR: File too large (%lld bytes) to read directly", (long long)st.st_size);
        free(abs);
        return str_dup(msg);
    }
    unsigned char *buf = NULL;
    size_t len = 0;
    if (read_file_full(abs, &buf, &len, FILE_READ_LIMIT) != 0) {
        free(abs);
        return str_dup("ERROR: Cannot read file");
    }
    normalize_crlf(buf, &len);
    free(abs);

    size_t cap = 256, n = 0, total = 0;
    size_t *starts = (size_t *)malloc(cap * sizeof(size_t));
    if (!starts) { free(buf); return str_dup("ERROR: out of memory"); }
    starts[n++] = 0;
    for (size_t i = 0; i < len; i++) {
        if (buf[i] == '\n') {
            if (n == cap) {
                cap *= 2;
                size_t *ns = (size_t *)realloc(starts, cap * sizeof(size_t));
                if (!ns) { free(buf); free(starts); return str_dup("ERROR: out of memory"); }
                starts = ns;
            }
            starts[n++] = i + 1;
            total++;
        }
    }
    if (len > 0 && buf[len - 1] != '\n') total++;
    if (len == 0) total = 0;

    int s = start_line <= 0 ? 1 : start_line;
    int e = end_line <= 0 ? (int)((s + 199) < (int)total ? (s + 199) : (int)total)
                          : (int)((size_t)end_line < total ? (size_t)end_line : total);
    if (e - s > 250) e = s + 250;
    if ((size_t)s > total) {
        char msg[256];
        snprintf(msg, sizeof(msg), "ERROR: start_line %d exceeds total lines (%zu)", s, total);
        free(buf); free(starts);
        return str_dup(msg);
    }

    strbuf out; sb_init(&out);
    sb_printf(&out, "File: %s (lines %d-%d of %zu)\n", rel, s, e, total);
    for (int ln = s; ln <= e; ln++) {
        size_t from = starts[ln - 1];
        size_t to = (ln < (int)n) ? starts[ln] - 1 : len;
        if (to > from && buf[to - 1] == '\n') to -= 1;
        sb_printf(&out, "%4d | ", ln);
        sb_putn(&out, (const char *)buf + from, to - from);
        sb_puts(&out, "\n");
    }
    free(buf);
    free(starts);
    return sb_finish(&out);
}

/* ---------------------------------------------------------- tools: list */
typedef struct {
    char name[NAME_MAX + 1];
    int is_dir;
    long size;
} DirEntry;

static int cmp_dirent(const void *a, const void *b) {
    const DirEntry *ea = (const DirEntry *)a, *eb = (const DirEntry *)b;
    if (ea->is_dir != eb->is_dir) return ea->is_dir ? -1 : 1;
    return strcasecmp(ea->name, eb->name);
}

static void list_walk(const char *root, const char *dir_abs,
                      int depth, int max_depth, strbuf *out, int *count) {
    if (*count >= LIST_MAX_ENTRIES) return;
    DIR *d = opendir(dir_abs);
    if (!d) return;
    DirEntry entries[LIST_MAX_ENTRIES + 64];
    int n = 0;
    struct dirent *ent;
    while ((ent = readdir(d)) != NULL && n < (int)(sizeof(entries) / sizeof(entries[0]))) {
        if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0) continue;
        if (strcmp(ent->d_name, ".git") == 0 || strcmp(ent->d_name, ".obsidian_ai_meta.json") == 0) continue;
        char child[PATH_MAX];
        snprintf(child, sizeof(child), "%s/%s", dir_abs, ent->d_name);
        struct stat st;
        int isdir = (stat(child, &st) == 0 && S_ISDIR(st.st_mode)) ? 1 : 0;
        snprintf(entries[n].name, sizeof(entries[n].name), "%s", ent->d_name);
        entries[n].is_dir = isdir;
        entries[n].size = (!isdir && stat(child, &st) == 0) ? (long)st.st_size : 0;
        n++;
    }
    closedir(d);
    qsort(entries, (size_t)n, sizeof(DirEntry), cmp_dirent);

    for (int i = 0; i < n; i++) {
        if (*count >= LIST_MAX_ENTRIES) {
            sb_printf(out, "... (truncated at %d entries)\n", LIST_MAX_ENTRIES);
            return;
        }
        char child[PATH_MAX + NAME_MAX + 2];
        if (strlen(dir_abs) + 1 + strlen(entries[i].name) >= sizeof(child)) continue;
        snprintf(child, sizeof(child), "%s/%s", dir_abs, entries[i].name);
        char *rel = rel_from_root(root, child);
        if (entries[i].is_dir) {
            sb_printf(out, "%s/\n", rel);
            (*count)++;
            if (depth + 1 < max_depth) list_walk(root, child, depth + 1, max_depth, out, count);
        } else {
            sb_printf(out, "%s (%ld B)\n", rel, entries[i].size);
            (*count)++;
        }
        free(rel);
    }
}

char *obsidian_list_dir(const char *root, const char *sub, int max_depth) {
    const char *base_in = (sub == NULL || !*sub || strcmp(sub, ".") == 0) ? "." : sub;
    char *base = resolve_safe(root, base_in);
    if (!base) {
        char msg[700];
        snprintf(msg, sizeof(msg), "Directory not found: %s", sub ? sub : ".");
        return str_dup(msg);
    }
    struct stat st;
    if (stat(base, &st) != 0 || !S_ISDIR(st.st_mode)) {
        char msg[700];
        snprintf(msg, sizeof(msg), "Directory not found: %s", sub ? sub : ".");
        free(base);
        return str_dup(msg);
    }
    int depthCap = max_depth <= 0 ? 4 : (max_depth > 8 ? 8 : max_depth);
    char rootcanon[PATH_MAX];
    if (!realpath(root, rootcanon)) { free(base); return str_dup("ERROR: Cannot resolve repository root"); }
    strbuf out; sb_init(&out);
    int count = 0;
    list_walk(rootcanon, base, 0, depthCap, &out, &count);
    free(base);
    if (count == 0) { sb_destroy(&out); return str_dup("(empty directory)"); }
    return sb_finish(&out);
}

/* ---------------------------------------------------------- tools: grep */
static void grep_file(const char *root, const char *abs, const char *query,
                      strbuf *out, int *hits) {
    unsigned char *buf = NULL;
    size_t len = 0;
    if (read_file_full(abs, &buf, &len, GREP_FILE_LIMIT) != 0) return;
    normalize_crlf(buf, &len);
    if (looks_binary(buf, len)) { free(buf); return; }
    char *rel = rel_from_root(root, abs);
    size_t line_no = 1, start = 0;
    for (size_t i = 0; i <= len; i++) {
        if (i == len || buf[i] == '\n') {
            size_t line_len = i - start;
            if (line_len > 0) {
                char *line = str_dup_n((const char *)buf + start, line_len);
                if (line && strstr(line, query)) {
                    char *t = line;
                    while (*t == ' ' || *t == '\t') t++;
                    sb_printf(out, "%s:%zu: %s\n", rel, line_no, t);
                    (*hits)++;
                }
                free(line);
                if (*hits >= GREP_MAX_MATCHES) break;
            }
            line_no++;
            start = i + 1;
        }
    }
    free(rel);
    free(buf);
}

static void grep_walk(const char *root, const char *abs, const char *query,
                      strbuf *out, int *hits) {
    if (*hits >= GREP_MAX_MATCHES) return;
    struct stat st;
    if (stat(abs, &st) != 0) return;
    if (S_ISREG(st.st_mode)) {
        if ((size_t)st.st_size <= GREP_FILE_LIMIT) grep_file(root, abs, query, out, hits);
        return;
    }
    if (!S_ISDIR(st.st_mode)) return;
    DIR *d = opendir(abs);
    if (!d) return;
    struct dirent *ent;
    while ((ent = readdir(d)) != NULL && *hits < GREP_MAX_MATCHES) {
        if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0) continue;
        if (strcmp(ent->d_name, ".git") == 0 || strcmp(ent->d_name, ".obsidian_ai_meta.json") == 0) continue;
        char child[PATH_MAX + NAME_MAX + 2];
        snprintf(child, sizeof(child), "%s/%s", abs, ent->d_name);
        grep_walk(root, child, query, out, hits);
    }
    closedir(d);
}

char *obsidian_grep(const char *root, const char *query, const char *sub) {
    if (!query || !*query) return str_dup("ERROR: Empty search query");
    const char *base_in = (sub == NULL || !*sub || strcmp(sub, ".") == 0) ? "." : sub;
    char *base = resolve_safe(root, base_in);
    if (!base) {
        char msg[700];
        snprintf(msg, sizeof(msg), "ERROR: Path not found: %s", sub ? sub : ".");
        return str_dup(msg);
    }
    struct stat st;
    if (stat(base, &st) != 0) {
        char msg[700];
        snprintf(msg, sizeof(msg), "ERROR: Path not found: %s", sub ? sub : ".");
        free(base);
        return str_dup(msg);
    }
    char rootcanon[PATH_MAX];
    if (!realpath(root, rootcanon)) { free(base); return str_dup("ERROR: Cannot resolve repository root"); }
    strbuf out; sb_init(&out);
    int hits = 0;
    grep_walk(rootcanon, base, query, &out, &hits);
    free(base);
    if (hits == 0) {
        char msg[700];
        snprintf(msg, sizeof(msg), "No matches for: %s", query);
        sb_destroy(&out);
        return str_dup(msg);
    }
    if (hits >= GREP_MAX_MATCHES) sb_puts(&out, "... (truncated at 80 matches)\n");
    return sb_finish(&out);
}

/* ---------------------------------------------------------- tools: write */
char *obsidian_write_file(const char *root, const char *rel, const char *content) {
    char *abs = resolve_safe(root, rel);
    if (!abs) {
        char msg[700];
        snprintf(msg, sizeof(msg), "ERROR: BLOCKED_BY_SAFETY_GUARD: Path escapes repository root: %s", rel ? rel : "");
        return str_dup(msg);
    }
    struct stat st;
    if (stat(abs, &st) == 0) {
        if (S_ISDIR(st.st_mode)) {
            char msg[600];
            snprintf(msg, sizeof(msg), "ERROR: Path is a directory: %s", rel);
            free(abs);
            return str_dup(msg);
        }
        if (st.st_size > 0) {
            char msg[700];
            snprintf(msg, sizeof(msg), "ERROR: Refusing to overwrite existing non-empty file '%s' from scratch. Use read_file + edit_file for incremental edits.", rel);
            free(abs);
            return str_dup(msg);
        }
    }
    if (mkdirs_parent(abs) != 0) {
        char msg[600];
        snprintf(msg, sizeof(msg), "ERROR: Failed to create directories for %s", rel);
        free(abs);
        return str_dup(msg);
    }
    const char *text = content ? content : "";
    int fd = open(abs, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) { free(abs); return str_dup("ERROR: Cannot open file for writing"); }
    size_t len = strlen(text), done = 0;
    while (done < len) {
        ssize_t n = write(fd, text + done, len - done);
        if (n <= 0) { close(fd); free(abs); return str_dup("ERROR: Write failed"); }
        done += (size_t)n;
    }
    close(fd);
    int lines = 0;
    if (len > 0) {
        lines = 1;
        for (size_t i = 0; i < len; i++) if (text[i] == '\n') lines++;
        if (text[len - 1] == '\n') lines--;
    }
    char msg[768];
    snprintf(msg, sizeof(msg), "Created new file %s (%d lines, %zu bytes)", rel, lines, len);
    free(abs);
    return str_dup(msg);
}

/* ---------------------------------------------------------- tools: edit */
char *obsidian_edit_file(const char *root, const char *rel, const char *old_text, const char *new_text) {
    const char *norm_new_in = new_text ? new_text : "";
    char *abs = resolve_safe(root, rel);
    if (!abs) {
        char msg[700];
        snprintf(msg, sizeof(msg), "ERROR: BLOCKED_BY_SAFETY_GUARD: Path escapes repository root: %s", rel ? rel : "");
        return str_dup(msg);
    }
    struct stat st;
    if (stat(abs, &st) != 0 || !S_ISREG(st.st_mode)) {
        char msg[600];
        snprintf(msg, sizeof(msg), "ERROR: File does not exist: %s. Use write_new_file only for brand-new files.", rel);
        free(abs);
        return str_dup(msg);
    }
    if (!old_text || !*old_text) {
        free(abs);
        return str_dup("ERROR: old_text must not be empty. Read the file first and provide the exact lines to replace.");
    }
    unsigned char *raw = NULL;
    size_t raw_len = 0;
    if (read_file_full(abs, &raw, &raw_len, FILE_READ_LIMIT) != 0) {
        free(abs);
        return str_dup("ERROR: Cannot read file");
    }
    int had_crlf = 0;
    for (size_t i = 0; i + 1 < raw_len; i++) {
        if (raw[i] == '\r' && raw[i + 1] == '\n') { had_crlf = 1; break; }
    }
    normalize_crlf(raw, &raw_len);

    /* normalize old/new CRLF the same way */
    size_t old_len = strlen(old_text), new_len = strlen(norm_new_in);
    char *oldn = (char *)malloc(old_len + 1);
    char *newn = (char *)malloc(new_len + 1);
    if (!oldn || !newn) { free(raw); free(abs); free(oldn); free(newn); return str_dup("ERROR: out of memory"); }
    size_t oi = 0;
    for (size_t i = 0; i < old_len; i++) {
        if (old_text[i] == '\r' && i + 1 < old_len && old_text[i + 1] == '\n') continue;
        oldn[oi++] = old_text[i];
    }
    oldn[oi] = '\0';
    size_t ni = 0;
    for (size_t i = 0; i < new_len; i++) {
        if (norm_new_in[i] == '\r' && i + 1 < new_len && norm_new_in[i + 1] == '\n') continue;
        newn[ni++] = norm_new_in[i];
    }
    newn[ni] = '\0';
    if (strcmp(oldn, newn) == 0) {
        free(raw); free(abs); free(oldn); free(newn);
        return str_dup("ERROR: new_text is identical to old_text; no change made.");
    }

    char *first = strstr((char *)raw, oldn);
    if (!first) {
        char msg[700];
        snprintf(msg, sizeof(msg), "ERROR: old_text not found in %s. Call read_file first to verify exact whitespace and lines.", rel);
        free(raw); free(abs); free(oldn); free(newn);
        return str_dup(msg);
    }
    char *second = strstr(first + strlen(oldn), oldn);
    if (second) {
        char msg[700];
        snprintf(msg, sizeof(msg), "ERROR: old_text matches multiple locations in %s. Include more surrounding context lines.", rel);
        free(raw); free(abs); free(oldn); free(newn);
        return str_dup(msg);
    }

    size_t prefix_len = (size_t)(first - (char *)raw);
    size_t suffix_len = raw_len - prefix_len - strlen(oldn);
    size_t out_len = prefix_len + strlen(newn) + suffix_len;
    char *updated = (char *)malloc(out_len + 1);
    if (!updated) { free(raw); free(abs); free(oldn); free(newn); return str_dup("ERROR: out of memory"); }
    memcpy(updated, raw, prefix_len);
    memcpy(updated + prefix_len, newn, strlen(newn));
    memcpy(updated + prefix_len + strlen(newn), first + strlen(oldn), suffix_len);
    updated[out_len] = '\0';

    /* write back, restoring CRLF if the file originally had it */
    char *to_write = updated;
    char *crlf_buf = NULL;
    size_t to_write_len = out_len;
    if (had_crlf) {
        size_t extra = 0;
        for (size_t i = 0; i < out_len; i++) if (updated[i] == '\n') extra++;
        crlf_buf = (char *)malloc(out_len + extra + 1);
        if (crlf_buf) {
            size_t k = 0;
            for (size_t i = 0; i < out_len; i++) {
                if (updated[i] == '\n') crlf_buf[k++] = '\r';
                crlf_buf[k++] = updated[i];
            }
            crlf_buf[k] = '\0';
            to_write = crlf_buf;
            to_write_len = k;
        }
    }
    int fd = open(abs, O_WRONLY | O_TRUNC, 0644);
    if (fd < 0) {
        free(crlf_buf); free(updated); free(raw); free(abs); free(oldn); free(newn);
        return str_dup("ERROR: Cannot write file");
    }
    size_t done = 0;
    while (done < to_write_len) {
        ssize_t n = write(fd, to_write + done, to_write_len - done);
        if (n <= 0) break;
        done += (size_t)n;
    }
    close(fd);

    int start_line = 1;
    for (size_t i = 0; i < prefix_len; i++) if (raw[i] == '\n') start_line++;

    strbuf out; sb_init(&out);
    sb_printf(&out, "Edited %s\n--- a/%s\n+++ b/%s\n", rel, rel, rel);
    int old_lines = 1;
    for (const char *p = oldn; *p; p++) if (*p == '\n') old_lines++;
    int new_lines = 1;
    for (const char *p = newn; *p; p++) if (*p == '\n') new_lines++;
    sb_printf(&out, "@@ -%d,%d +%d,%d @@\n", start_line, old_lines, start_line, new_lines);
    for (const char *p = oldn; ; ) {
        const char *nl = strchr(p, '\n');
        size_t l = nl ? (size_t)(nl - p) : strlen(p);
        sb_puts(&out, "- ");
        sb_putn(&out, p, l);
        sb_puts(&out, "\n");
        if (!nl) break;
        p = nl + 1;
    }
    for (const char *p = newn; ; ) {
        const char *nl = strchr(p, '\n');
        size_t l = nl ? (size_t)(nl - p) : strlen(p);
        sb_puts(&out, "+ ");
        sb_putn(&out, p, l);
        sb_puts(&out, "\n");
        if (!nl) break;
        p = nl + 1;
    }

    free(crlf_buf);
    free(updated);
    free(raw);
    free(abs);
    free(oldn);
    free(newn);
    return sb_finish(&out);
}

/* ---------------------------------------------------------- tools: bash */
char *obsidian_run_bash(const char *workdir, const char *command) {
    char *guard = obsidian_check_bash_command(command, workdir);
    if (guard) return guard;
    if (!workdir || !*workdir) {
        return str_dup("ERROR: No synced repository directory available.");
    }
    struct stat st;
    if (stat(workdir, &st) != 0 || !S_ISDIR(st.st_mode)) {
        return str_dup("ERROR: No synced repository directory available.");
    }
    const char *shell = (access("/system/bin/sh", X_OK) == 0) ? "/system/bin/sh" : "/bin/sh";

    int pfd[2];
    if (pipe(pfd) != 0) return str_dup("ERROR: pipe() failed");
    int fl = fcntl(pfd[0], F_GETFL, 0);
    if (fl >= 0) fcntl(pfd[0], F_SETFL, fl | O_NONBLOCK);

    pid_t pid = fork();
    if (pid < 0) {
        close(pfd[0]);
        close(pfd[1]);
        return str_dup("ERROR: fork() failed");
    }
    if (pid == 0) {
        close(pfd[0]);
        if (chdir(workdir) != 0) _exit(127);
        dup2(pfd[1], STDOUT_FILENO);
        dup2(pfd[1], STDERR_FILENO);
        if (pfd[1] > STDERR_FILENO) close(pfd[1]);
        execl(shell, "sh", "-c", command, (char *)NULL);
        _exit(127);
    }
    close(pfd[1]);

    unsigned char *acc = (unsigned char *)malloc(MAX_OUTPUT_CAPACITY + 1);
    if (!acc) {
        close(pfd[0]);
        kill(pid, SIGKILL);
        waitpid(pid, NULL, 0);
        return str_dup("ERROR: out of memory");
    }
    size_t acc_len = 0;
    int timed_out = 0;
    int child_done = 0;
    int status = 0;
    struct timespec start;
    clock_gettime(CLOCK_MONOTONIC, &start);

    for (;;) {
        struct timespec now;
        clock_gettime(CLOCK_MONOTONIC, &now);
        long long elapsed_ms = (now.tv_sec - start.tv_sec) * 1000LL + (now.tv_nsec - start.tv_nsec) / 1000000LL;
        if (elapsed_ms > 25000) {
            timed_out = 1;
            kill(pid, SIGKILL);
            break;
        }
        struct pollfd pf = { pfd[0], POLLIN, 0 };
        int pr = poll(&pf, 1, 100);
        if (pr > 0 && (pf.revents & (POLLIN | POLLHUP))) {
            for (;;) {
                unsigned char tmp[4096];
                ssize_t n = read(pfd[0], tmp, sizeof(tmp));
                if (n <= 0) break;
                size_t room = MAX_OUTPUT_CAPACITY - acc_len;
                if ((size_t)n <= room) {
                    memcpy(acc + acc_len, tmp, (size_t)n);
                    acc_len += (size_t)n;
                } else if (room > 0) {
                    memcpy(acc + acc_len, tmp, room);
                    acc_len += room;
                }
            }
        } else if (pr < 0 && errno != EINTR) {
            break;
        }
        pid_t wr = waitpid(pid, &status, WNOHANG);
        if (wr == pid) {
            child_done = 1;
            /* drain whatever is left */
            for (;;) {
                unsigned char tmp[4096];
                ssize_t n = read(pfd[0], tmp, sizeof(tmp));
                if (n <= 0) break;
                size_t room = MAX_OUTPUT_CAPACITY - acc_len;
                if ((size_t)n <= room) {
                    memcpy(acc + acc_len, tmp, (size_t)n);
                    acc_len += (size_t)n;
                } else if (room > 0) {
                    memcpy(acc + acc_len, tmp, room);
                    acc_len += room;
                }
            }
            break;
        }
    }
    if (!child_done) {
        kill(pid, SIGKILL);
        waitpid(pid, &status, 0);
    }
    close(pfd[0]);
    acc[acc_len] = '\0';

    size_t out_cap = acc_len + 512;
    char *out = (char *)malloc(out_cap);
    size_t pos = 0;
    if (timed_out) {
        pos += snprintf(out + pos, out_cap - pos, "TIMEOUT after 25s.\nPartial output:\n");
    } else {
        int code = (child_done && WIFEXITED(status)) ? WEXITSTATUS(status) : -1;
        pos += snprintf(out + pos, out_cap - pos, "Exit code: %d\n", code);
    }
    if (acc_len > 12000) {
        memcpy(out + pos, acc, 6000);
        pos += 6000;
        pos += snprintf(out + pos, out_cap - pos, "\n... (middle truncated) ...\n");
        memcpy(out + pos, acc + acc_len - 5000, 5000);
        pos += 5000;
    } else {
        memcpy(out + pos, acc, acc_len);
        pos += acc_len;
    }
    out[pos] = '\0';
    free(acc);
    return out;
}
