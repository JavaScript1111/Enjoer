/* Ruby is a private roster entry. Keep its upgrade pair separate from the
 * legacy fixed-width progress record, and use optional profile fields so old
 * clients and deployed Firebase rules remain compatible. */
#define RUBY_PROGRESS_FILE "ruby_progress.txt"

static int ruby_progress_owner(const char *nick) {
    const char *owner = "dimasi4ek229";
    if (!nick) return 0;
    while (*nick && *owner) {
        char c = *nick++;
        if (c >= 'A' && c <= 'Z') c = (char)(c + ('a' - 'A'));
        if (c != *owner++) return 0;
    }
    return *nick == 0 && *owner == 0;
}

static void ruby_progress_read(int *level, int *unlocked) {
    char path[320];
    FILE *f;
    *level = *unlocked = 0;
    data_file_path(path, sizeof(path), RUBY_PROGRESS_FILE);
    f = fopen(path, "r");
    if (f) {
        (void)fscanf(f, "%d %d", level, unlocked);
        fclose(f);
    }
    normalize_level_pair(level, unlocked);
}

static void ruby_progress_write(int level, int unlocked) {
    char path[320], text[64];
    normalize_level_pair(&level, &unlocked);
    data_file_path(path, sizeof(path), RUBY_PROGRESS_FILE);
    snprintf(text, sizeof(text), "%d %d\n", level, unlocked);
    file_write_atomic(path, text);
}

double net_load_ruby_level(void) {
    int level, unlocked;
    ruby_progress_read(&level, &unlocked);
    return level;
}

double net_load_ruby_levels_unlocked(void) {
    int level, unlocked;
    ruby_progress_read(&level, &unlocked);
    return unlocked;
}

void net_save_ruby_levels(double level, double unlocked) {
    int lv = (int)level, un = (int)unlocked, old_lv, old_un;
    ruby_progress_read(&old_lv, &old_un);
    normalize_level_pair(&lv, &un);
    if (un < old_un) un = old_un;
    ruby_progress_write(lv, un);
    /* The caller's normal full progress patch carries these fields. A
     * separate queued PATCH could replace the currency/progress update. */
}

static void ruby_progress_merge_cloud(const char *json) {
    char nick[LOGIN_NICK_MAX + 2] = "";
    strv(json, "nick", nick, sizeof(nick));
    if (!ruby_progress_owner(nick)) return;
    int cloud_un = num_int(json, "ruby_levels", -1);
    int cloud_lv = num_int(json, "ruby_level", 0);
    int local_lv, local_un;
    if (cloud_un < 0) return;
    normalize_level_pair(&cloud_lv, &cloud_un);
    ruby_progress_read(&local_lv, &local_un);
    if (cloud_un >= local_un) ruby_progress_write(cloud_lv, cloud_un);
}

static int ruby_progress_needs_cloud(const char *json) {
    int level, unlocked;
    ruby_progress_read(&level, &unlocked);
    return unlocked > num_int(json, "ruby_levels", 0);
}
