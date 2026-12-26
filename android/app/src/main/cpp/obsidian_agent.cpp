/*
 * obsidian_agent.cpp — native agent loop for Obsidian AI (on-device).
 *
 * The whole ReAct-style cycle runs in C++: prompt build (the caller passes the
 * base system+history array), llama.cpp generation, tool-call parsing, tool
 * execution (local tools via obsidian_tools.c), and progress events back into
 * the JVM over JNI (voice/notification/chat mirror). GitHub API operations are
 * delegated back to the JVM through the AgentCore.Bridge interface.
 *
 * No agent-framework Java code runs inside the loop.
 */
#include <jni.h>
#include <android/log.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <utility>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "ObsidianAgent", __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "ObsidianAgent", __VA_ARGS__)

namespace obsidian {
std::string Generate(JNIEnv *env, const std::vector<std::string> &roles,
                     const std::vector<std::string> &contents,
                     int maxTokens, float temp, int coolDelayMs, jobject jCallback);
void ResetAbort();
bool AbortRequested();
}

std::string takeString(char *raw) {
    std::string out = raw ? raw : "";
    /* free() accepts buffers allocated by the C translation unit — same allocator for C/C++ */
    free(raw);
    return out;
}

extern "C" char *obsidian_run_bash(const char *workdir, const char *command);
extern "C" char *obsidian_read_file_range(const char *root, const char *rel, int start_line, int end_line);
extern "C" char *obsidian_list_dir(const char *root, const char *sub, int max_depth);
extern "C" char *obsidian_grep(const char *root, const char *query, const char *sub);
extern "C" char *obsidian_write_file(const char *root, const char *rel, const char *content);
extern "C" char *obsidian_edit_file(const char *root, const char *rel, const char *old_text, const char *new_text);

namespace {

std::string jstrToString(JNIEnv *env, jstring js) {
    if (!js) return {};
    const char *chars = env->GetStringUTFChars(js, nullptr);
    if (!chars) return {};
    std::string out(chars);
    env->ReleaseStringUTFChars(js, chars);
    return out;
}

/* ----------------------------------------------------------- tiny JSON */
struct JsonValue {
    enum T { Null, Bool, Num, Str, Arr, Obj } t = Null;
    bool b = false;
    double num = 0.0;
    std::string str;
    std::vector<JsonValue> arr;
    std::vector<std::pair<std::string, JsonValue>> obj;

    const JsonValue *find(const char *key) const {
        if (t != Obj) return nullptr;
        for (auto &kv : obj) if (kv.first == key) return &kv.second;
        return nullptr;
    }
    std::string asString(const char *def = "") const { return t == Str ? str : std::string(def); }
    long asLong(long def = 0) const { return t == Num ? (long)num : def; }

    std::string dump() const {
        std::string out;
        dumpInto(out);
        return out;
    }
    void dumpInto(std::string &out) const {
        switch (t) {
            case Null: out += "null"; break;
            case Bool: out += b ? "true" : "false"; break;
            case Num: {
                double integ = (double)(long long)num;
                if (num == integ && std::abs(num) < 1e15) {
                    char buf[32];
                    snprintf(buf, sizeof(buf), "%lld", (long long)num);
                    out += buf;
                } else {
                    char buf[32];
                    snprintf(buf, sizeof(buf), "%g", num);
                    out += buf;
                }
                break;
            }
            case Str: {
                out += '"';
                for (char c : str) {
                    switch (c) {
                        case '"': out += "\\\""; break;
                        case '\\': out += "\\\\"; break;
                        case '\n': out += "\\n"; break;
                        case '\r': out += "\\r"; break;
                        case '\t': out += "\\t"; break;
                        default:
                            if ((unsigned char)c < 0x20) {
                                char buf[8];
                                snprintf(buf, sizeof(buf), "\\u%04x", c);
                                out += buf;
                            } else out += c;
                    }
                }
                out += '"';
                break;
            }
            case Arr:
                out += '[';
                for (size_t i = 0; i < arr.size(); i++) {
                    if (i) out += ',';
                    arr[i].dumpInto(out);
                }
                out += ']';
                break;
            case Obj: {
                out += '{';
                bool first = true;
                for (auto &kv : obj) {
                    if (!first) out += ',';
                    first = false;
                    JsonValue k;
                    k.t = Str;
                    k.str = kv.first;
                    k.dumpInto(out);
                    out += ':';
                    kv.second.dumpInto(out);
                }
                out += '}';
                break;
            }
        }
    }
};

struct JsonParser {
    const char *cur;
    const char *end;
    int depth = 0;

    static bool parse(const std::string &s, JsonValue *out) {
        JsonParser p{s.c_str(), s.c_str() + s.size(), 0};
        JsonValue v;
        if (!p.parseValue(v)) return false;
        p.skipWs();
        if (p.cur != p.end) return false;
        *out = std::move(v);
        return true;
    }
    void skipWs() {
        while (cur < end && std::isspace((unsigned char)*cur)) cur++;
    }
    bool parseValue(JsonValue &v) {
        if (++depth > 64) return false;
        skipWs();
        if (cur >= end) return false;
        char c = *cur;
        bool ok = false;
        if (c == '{') ok = parseObj(v);
        else if (c == '[') ok = parseArr(v);
        else if (c == '"') { v.t = JsonValue::Str; ok = parseString(v.str); }
        else if (c == 't') { ok = expect("true"); if (ok) { v.t = JsonValue::Bool; v.b = true; } }
        else if (c == 'f') { ok = expect("false"); if (ok) { v.t = JsonValue::Bool; v.b = false; } }
        else if (c == 'n') { ok = expect("null"); if (ok) v.t = JsonValue::Null; }
        else if (c == '-' || std::isdigit((unsigned char)c)) ok = parseNum(v);
        depth--;
        return ok;
    }
    bool expect(const char *lit) {
        while (*lit) {
            if (cur >= end || *cur != *lit) return false;
            cur++;
            lit++;
        }
        return true;
    }
    bool parseNum(JsonValue &v) {
        const char *start = cur;
        if (*cur == '-') cur++;
        while (cur < end && (std::isdigit((unsigned char)*cur) || *cur == '.' || *cur == 'e' ||
                             *cur == 'E' || *cur == '+' || *cur == '-')) cur++;
        std::string tok(start, cur);
        char *endp = nullptr;
        double d = std::strtod(tok.c_str(), &endp);
        if (endp == tok.c_str()) return false;
        v.t = JsonValue::Num;
        v.num = d;
        return true;
    }
    bool parseString(std::string &out) {
        cur++; /* opening quote */
        out.clear();
        while (cur < end) {
            char c = *cur++;
            if (c == '"') return true;
            if (c == '\\') {
                if (cur >= end) return false;
                char esc = *cur++;
                switch (esc) {
                    case '"': out += '"'; break;
                    case '\\': out += '\\'; break;
                    case '/': out += '/'; break;
                    case 'b': out += '\b'; break;
                    case 'f': out += '\f'; break;
                    case 'n': out += '\n'; break;
                    case 'r': out += '\r'; break;
                    case 't': out += '\t'; break;
                    case 'u': {
                        unsigned cp = 0;
                        if (!parseHex4(&cp)) return false;
                        if (cp >= 0xD800 && cp <= 0xDBFF) {
                            /* surrogate pair */
                            if (cur + 1 < end && cur[0] == '\\' && cur[1] == 'u') {
                                cur += 2;
                                unsigned lo = 0;
                                if (!parseHex4(&lo)) return false;
                                cp = 0x10000 + (((cp - 0xD800) << 10) | (lo - 0xDC00));
                            }
                        }
                        appendUtf8(out, cp);
                        break;
                    }
                    default: return false;
                }
            } else {
                out += c;
            }
        }
        return false;
    }
    bool parseHex4(unsigned *out) {
        unsigned v = 0;
        for (int i = 0; i < 4; i++) {
            if (cur >= end) return false;
            char c = *cur++;
            v <<= 4;
            if (c >= '0' && c <= '9') v |= (unsigned)(c - '0');
            else if (c >= 'a' && c <= 'f') v |= (unsigned)(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') v |= (unsigned)(c - 'A' + 10);
            else return false;
        }
        *out = v;
        return true;
    }
    static void appendUtf8(std::string &out, unsigned cp) {
        if (cp < 0x80) out += (char)cp;
        else if (cp < 0x800) { out += (char)(0xC0 | (cp >> 6)); out += (char)(0x80 | (cp & 0x3F)); }
        else if (cp < 0x10000) { out += (char)(0xE0 | (cp >> 12)); out += (char)(0x80 | ((cp >> 6) & 0x3F)); out += (char)(0x80 | (cp & 0x3F)); }
        else { out += (char)(0xF0 | (cp >> 18)); out += (char)(0x80 | ((cp >> 12) & 0x3F)); out += (char)(0x80 | ((cp >> 6) & 0x3F)); out += (char)(0x80 | (cp & 0x3F)); }
    }
    bool parseArr(JsonValue &v) {
        cur++; /* [ */
        v.t = JsonValue::Arr;
        skipWs();
        if (cur < end && *cur == ']') { cur++; return true; }
        for (;;) {
            JsonValue el;
            if (!parseValue(el)) return false;
            v.arr.push_back(std::move(el));
            skipWs();
            if (cur >= end) return false;
            if (*cur == ',') { cur++; continue; }
            if (*cur == ']') { cur++; return true; }
            return false;
        }
    }
    bool parseObj(JsonValue &v) {
        cur++; /* { */
        v.t = JsonValue::Obj;
        skipWs();
        if (cur < end && *cur == '}') { cur++; return true; }
        for (;;) {
            skipWs();
            if (cur >= end || *cur != '"') return false;
            std::string key;
            if (!parseString(key)) return false;
            skipWs();
            if (cur >= end || *cur != ':') return false;
            cur++;
            JsonValue el;
            if (!parseValue(el)) return false;
            v.obj.emplace_back(std::move(key), std::move(el));
            skipWs();
            if (cur >= end) return false;
            if (*cur == ',') { cur++; continue; }
            if (*cur == '}') { cur++; return true; }
            return false;
        }
    }
};

/* ---------------------------------------------------- think / tool tags */
static std::string lowerCopy(const std::string &s) {
    std::string out = s;
    for (auto &c : out) c = (char)std::tolower((unsigned char)c);
    return out;
}

static std::string stripThinkBlocks(const std::string &in) {
    std::string out = in;
    for (;;) {
        std::string lower = lowerCopy(out);
        size_t open = lower.find("<think>");
        if (open == std::string::npos) break;
        size_t close = lower.find("</think>", open);
        if (close == std::string::npos) {
            out.erase(open);
            break;
        }
        out.erase(open, close + 8 - open);
    }
    return out;
}

/* Extract a tool call JSON object from raw model output. Returns true if found. */
static bool extractToolCallJson(const std::string &raw, std::string *outJson) {
    std::string lower = lowerCopy(raw);
    size_t open = lower.find("<tool_call>");
    size_t close = std::string::npos;
    if (open != std::string::npos) {
        close = lower.find("</tool_call>", open);
        if (close == std::string::npos) close = raw.size();
        std::string inner = raw.substr(open + 11, close - (open + 11));
        size_t b = inner.find('{');
        size_t e = inner.rfind('}');
        if (b == std::string::npos || e == std::string::npos || e <= b) return false;
        *outJson = inner.substr(b, e - b + 1);
        return true;
    }
    /* fenced ```json ... ``` fallback containing "name" */
    size_t fence = lower.find("```");
    while (fence != std::string::npos) {
        size_t nextFence = lower.find("```", fence + 3);
        if (nextFence == std::string::npos) break;
        std::string block = raw.substr(fence + 3, nextFence - fence - 3);
        std::string blockLower = lowerCopy(block);
        if (blockLower.find("\"name\"") != std::string::npos || blockLower.find("\"tool\"") != std::string::npos) {
            size_t b = block.find('{');
            size_t e = block.rfind('}');
            if (b != std::string::npos && e > b) {
                *outJson = block.substr(b, e - b + 1);
                return true;
            }
        }
        fence = lower.find("```", nextFence + 3);
    }
    return false;
}

static std::string trimString(const std::string &s) {
    size_t b = 0, e = s.size();
    while (b < e && std::isspace((unsigned char)s[b])) b++;
    while (e > b && std::isspace((unsigned char)s[e - 1])) e--;
    return s.substr(b, e - b);
}

static bool startsWith(const std::string &s, const char *prefix) {
    return s.compare(0, std::strlen(prefix), prefix) == 0;
}

static std::string guessLang(const std::string &path) {
    size_t dot = path.find_last_of('.');
    if (dot == std::string::npos || dot == path.size() - 1) return "code";
    std::string ext = lowerCopy(path.substr(dot + 1));
    if (ext == "py") return "py";
    if (ext == "java") return "java";
    if (ext == "kt" || ext == "kts") return "kotlin";
    if (ext == "js" || ext == "jsx" || ext == "mjs") return "js";
    if (ext == "ts" || ext == "tsx") return "ts";
    if (ext == "c" || ext == "h") return "c";
    if (ext == "cpp" || ext == "cc" || ext == "cxx" || ext == "hpp") return "cpp";
    if (ext == "json") return "json";
    if (ext == "xml") return "xml";
    if (ext == "yml" || ext == "yaml") return "yaml";
    if (ext == "md") return "markdown";
    if (ext == "sh" || ext == "bash") return "bash";
    if (ext == "gradle") return "gradle";
    if (ext == "html" || ext == "htm") return "html";
    if (ext == "css") return "css";
    if (ext == "sql") return "sql";
    if (ext == "go") return "go";
    if (ext == "rs") return "rust";
    return ext;
}

/* ------------------------------------------------------- bridge wrapper */
struct Bridge {
    JNIEnv *env;
    jobject obj;
    jclass cls;
    jmethodID onStatus, onStreamToken, onCodeMessage, onBlocked, onAssistantMessage,
              onError, onRepoChanged, onHistoryMessage, executeTool, autoPush;
    jmethodID prefillProgress;

    void clearException() {
        if (env->ExceptionCheck()) {
            env->ExceptionDescribe();
            env->ExceptionClear();
        }
    }
    void status(const std::string &s) {
        jstring j = env->NewStringUTF(s.c_str());
        env->CallVoidMethod(obj, onStatus, j);
        env->DeleteLocalRef(j);
        clearException();
    }
    void codeMessage(const std::string &title, const std::string &lang, const std::string &code) {
        jstring jt = env->NewStringUTF(title.c_str());
        jstring jl = env->NewStringUTF(lang.c_str());
        jstring jc = env->NewStringUTF(code.c_str());  /* large payloads may exceed NewStringUTF limits; tools cap at ~24 KB */
        env->CallVoidMethod(obj, onCodeMessage, jt, jl, jc);
        env->DeleteLocalRef(jt);
        env->DeleteLocalRef(jl);
        env->DeleteLocalRef(jc);
        clearException();
    }
    void blocked(const std::string &tool, const std::string &reason) {
        jstring jt = env->NewStringUTF(tool.c_str());
        jstring jr = env->NewStringUTF(reason.c_str());
        env->CallVoidMethod(obj, onBlocked, jt, jr);
        env->DeleteLocalRef(jt);
        env->DeleteLocalRef(jr);
        clearException();
    }
    void repoChanged() {
        env->CallVoidMethod(obj, onRepoChanged);
        clearException();
    }
    void historyMessage(const std::string &role, const std::string &content) {
        jstring jr = env->NewStringUTF(role.c_str());
        jstring jc = env->NewStringUTF(content.c_str());
        env->CallVoidMethod(obj, onHistoryMessage, jr, jc);
        env->DeleteLocalRef(jr);
        env->DeleteLocalRef(jc);
        clearException();
    }
    void assistantMessage(const std::string &msg) {
        jstring jm = env->NewStringUTF(msg.c_str());
        env->CallVoidMethod(obj, onAssistantMessage, jm);
        env->DeleteLocalRef(jm);
        clearException();
    }
    void error(const std::string &msg) {
        jstring jm = env->NewStringUTF(msg.c_str());
        env->CallVoidMethod(obj, onError, jm);
        env->DeleteLocalRef(jm);
        clearException();
    }
    std::string callTool(const std::string &name, const std::string &argsJson) {
        jstring jn = env->NewStringUTF(name.c_str());
        jstring ja = env->NewStringUTF(argsJson.c_str());
        jstring res = (jstring)env->CallObjectMethod(obj, executeTool, jn, ja);
        env->DeleteLocalRef(jn);
        env->DeleteLocalRef(ja);
        if (env->ExceptionCheck()) {
            env->ExceptionClear();
            return "ERROR: Bridge exception while executing " + name;
        }
        std::string out = jstrToString(env, res);
        if (res) env->DeleteLocalRef(res);
        return out;
    }
    std::string performAutoPush(const std::string &shortMsg) {
        jstring jm = env->NewStringUTF(shortMsg.c_str());
        jstring res = (jstring)env->CallObjectMethod(obj, autoPush, jm);
        env->DeleteLocalRef(jm);
        if (env->ExceptionCheck()) {
            env->ExceptionClear();
            return "Auto-push failed.";
        }
        std::string out = jstrToString(env, res);
        if (res) env->DeleteLocalRef(res);
        return out;
    }
};

bool resolveBridge(JNIEnv *env, jobject obj, Bridge *br) {
    br->env = env;
    br->obj = obj;
    br->cls = env->GetObjectClass(obj);
    if (!br->cls) return false;
    br->onStatus = env->GetMethodID(br->cls, "onStatus", "(Ljava/lang/String;)V");
    br->onStreamToken = env->GetMethodID(br->cls, "onStreamToken", "(Ljava/lang/String;)V");
    br->onCodeMessage = env->GetMethodID(br->cls, "onCodeMessage", "(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;)V");
    br->onBlocked = env->GetMethodID(br->cls, "onBlocked", "(Ljava/lang/String;Ljava/lang/String;)V");
    br->onAssistantMessage = env->GetMethodID(br->cls, "onAssistantMessage", "(Ljava/lang/String;)V");
    br->onError = env->GetMethodID(br->cls, "onError", "(Ljava/lang/String;)V");
    br->onRepoChanged = env->GetMethodID(br->cls, "onRepoChanged", "()V");
    br->onHistoryMessage = env->GetMethodID(br->cls, "onHistoryMessage", "(Ljava/lang/String;Ljava/lang/String;)V");
    br->executeTool = env->GetMethodID(br->cls, "executeTool", "(Ljava/lang/String;Ljava/lang/String;)Ljava/lang/String;");
    br->autoPush = env->GetMethodID(br->cls, "autoPush", "(Ljava/lang/String;)Ljava/lang/String;");
    br->prefillProgress = nullptr; /* resolved lazily by the generator via the object's own class */
    return br->onStatus && br->onCodeMessage && br->onBlocked && br->onAssistantMessage &&
           br->onError && br->onRepoChanged && br->onHistoryMessage && br->executeTool && br->autoPush;
}

std::string toolStatus(const std::string &name, const JsonValue &args) {
    if (name == "read_file") {
        const JsonValue *p = args.find("path");
        return "Reading " + (p ? p->asString("file") : std::string("file")) + "...";
    }
    if (name == "list_files") {
        const JsonValue *p = args.find("dir");
        return "Listing " + (p ? p->asString(".") : std::string(".")) + "...";
    }
    if (name == "grep_search") {
        const JsonValue *p = args.find("query");
        return "Searching \"" + (p ? p->asString("") : std::string("")) + "\"...";
    }
    if (name == "github_run_action") {
        const JsonValue *p = args.find("workflow");
        return std::string("Starting GitHub Action ") + (p ? p->asString("") : std::string("")) + "...";
    }
    if (name == "github_push_commit") {
        return "Pushing to GitHub...";
    }
    return "";
}

std::string truncateObs(const std::string &obs) {
    if (obs.size() <= 2400) return obs;
    return obs.substr(0, 2250) + "\n... (truncated)";
}

bool isLocalTool(const std::string &name) {
    return name == "list_files" || name == "read_file" || name == "grep_search" ||
           name == "run_bash" || name == "edit_file" || name == "write_new_file";
}

} // namespace

extern "C" JNIEXPORT jint JNICALL
Java_com_obsidiancore_studio_AgentCore_nativePing(JNIEnv *, jclass) {
    return 42;
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_obsidiancore_studio_AgentCore_nativeRunAgent(
    JNIEnv *env, jclass, jobjectArray jRoles, jobjectArray jContents,
    jint maxSteps, jfloat temperature, jint coolDelayMs, jint maxTokens,
    jstring jWorkdir, jstring jUserMessage, jboolean hasToken, jobject jBridge) {

    obsidian::ResetAbort();

    Bridge br;
    if (!resolveBridge(env, jBridge, &br)) {
        LOGE("Bridge resolution failed");
        return env->NewStringUTF("ERROR: Agent bridge resolution failed");
    }

    std::string workdir = jstrToString(env, jWorkdir);
    std::string userMessage = jstrToString(env, jUserMessage);

    std::vector<std::string> roles, contents;
    jsize n = jRoles ? env->GetArrayLength(jRoles) : 0;
    roles.reserve((size_t)n + 64);
    contents.reserve((size_t)n + 64);
    for (jsize i = 0; i < n; i++) {
        jstring r = (jstring)env->GetObjectArrayElement(jRoles, i);
        jstring c = (jstring)env->GetObjectArrayElement(jContents, i);
        roles.push_back(jstrToString(env, r));
        contents.push_back(jstrToString(env, c));
        if (r) env->DeleteLocalRef(r);
        if (c) env->DeleteLocalRef(c);
    }

    const int steps = std::max(1, (int)maxSteps);
    bool filesMutated = false;
    bool explicitPush = false;

    for (int step = 0; step < steps; step++) {
        if (obsidian::AbortRequested()) {
            br.error("Stopped.");
            return env->NewStringUTF("STOPPED");
        }

        /* Generate — jBridge is passed as the token callback (it implements onToken/onPrefillProgress) */
        std::string raw = obsidian::Generate(env, roles, contents, (int)maxTokens,
                                             (float)temperature, (int)coolDelayMs, jBridge);
        if (raw.rfind("ERROR:", 0) == 0) {
            br.error(raw);
            return env->NewStringUTF(raw.c_str());
        }
        if (obsidian::AbortRequested()) {
            br.error("Stopped.");
            return env->NewStringUTF("STOPPED");
        }

        /* Parse the turn */
        std::string toolJson;
        bool hasTool = extractToolCallJson(raw, &toolJson);

        if (!hasTool) {
            /* Auto-push: if files changed and the agent never pushed explicitly */
            if (filesMutated && !explicitPush && hasToken == JNI_TRUE && !workdir.empty()) {
                std::string shortMsg = trimString(userMessage);
                if (shortMsg.size() > 60) shortMsg = shortMsg.substr(0, 60);
                br.status("Auto-pushing changes...");
                std::string pushOut = br.performAutoPush(shortMsg);
                br.status(pushOut);
                br.repoChanged();
            }
            std::string visible = trimString(stripThinkBlocks(raw));
            if (visible.empty()) visible = raw;
            roles.push_back("assistant");
            contents.push_back(visible);
            br.historyMessage("assistant", visible);
            br.assistantMessage(visible);
            return env->NewStringUTF("OK");
        }

        JsonValue parsed;
        if (!JsonParser::parse(toolJson, &parsed)) {
            /* Malformed tool call — treat as final visible text instead of looping forever */
            std::string visible = trimString(stripThinkBlocks(raw));
            if (visible.empty()) visible = raw;
            roles.push_back("assistant");
            contents.push_back(visible);
            br.historyMessage("assistant", visible);
            if (filesMutated && !explicitPush && hasToken == JNI_TRUE && !workdir.empty()) {
                std::string shortMsg = trimString(userMessage);
                if (shortMsg.size() > 60) shortMsg = shortMsg.substr(0, 60);
                br.status("Auto-pushing changes...");
                std::string pushOut = br.performAutoPush(shortMsg);
                br.status(pushOut);
                br.repoChanged();
            }
            br.assistantMessage(visible);
            return env->NewStringUTF("OK");
        }

        std::string toolName;
        {
            const JsonValue *nm = parsed.find("name");
            if (!nm) nm = parsed.find("tool");
            if (nm) toolName = nm->asString("");
        }
        JsonValue argsObj;
        const JsonValue *args = parsed.find("arguments");
        if (!args) args = parsed.find("args");
        if (args && args->t == JsonValue::Obj) argsObj = *args;

        if (toolName.empty()) {
            std::string visible = trimString(stripThinkBlocks(raw));
            if (visible.empty()) visible = raw;
            roles.push_back("assistant");
            contents.push_back(visible);
            br.historyMessage("assistant", visible);
            br.assistantMessage(visible);
            return env->NewStringUTF("OK");
        }

        /* Emit status, then run the tool */
        std::string st = toolStatus(toolName, argsObj);
        if (!st.empty()) br.status(st);

        roles.push_back("assistant");
        contents.push_back(raw);
        br.historyMessage("assistant", raw);

        std::string argsJson = argsObj.dump();
        std::string output;
        bool blocked = false;

        if (isLocalTool(toolName) && !workdir.empty()) {
            if (toolName == "list_files") {
                output = takeString(obsidian_list_dir(workdir.c_str(),
                    argsObj.find("dir") ? argsObj.find("dir")->asString(".").c_str() : ".",
                    (int)(argsObj.find("max_depth") ? argsObj.find("max_depth")->asLong(3) : 3)));
            } else if (toolName == "read_file") {
                output = takeString(obsidian_read_file_range(workdir.c_str(),
                    argsObj.find("path") ? argsObj.find("path")->asString("").c_str() : "",
                    (int)(argsObj.find("start_line") ? argsObj.find("start_line")->asLong(1) : 1),
                    (int)(argsObj.find("end_line") ? argsObj.find("end_line")->asLong(150) : 150)));
            } else if (toolName == "grep_search") {
                output = takeString(obsidian_grep(workdir.c_str(),
                    argsObj.find("query") ? argsObj.find("query")->asString("").c_str() : "",
                    argsObj.find("path") ? argsObj.find("path")->asString(".").c_str() : "."));
            } else if (toolName == "run_bash") {
                output = takeString(obsidian_run_bash(workdir.c_str(),
                    argsObj.find("command") ? argsObj.find("command")->asString("").c_str() : ""));
            } else if (toolName == "edit_file") {
                output = takeString(obsidian_edit_file(workdir.c_str(),
                    argsObj.find("path") ? argsObj.find("path")->asString("").c_str() : "",
                    argsObj.find("old_text") ? argsObj.find("old_text")->asString("").c_str() : "",
                    argsObj.find("new_text") ? argsObj.find("new_text")->asString("").c_str() : ""));
            } else if (toolName == "write_new_file") {
                output = takeString(obsidian_write_file(workdir.c_str(),
                    argsObj.find("path") ? argsObj.find("path")->asString("").c_str() : "",
                    argsObj.find("content") ? argsObj.find("content")->asString("").c_str() : ""));
            }
            blocked = startsWith(output, "BLOCKED_BY_SAFETY_GUARD");

            if (blocked) {
                br.blocked(toolName, output);
            } else if (toolName == "edit_file" && startsWith(output, "Edited ")) {
                std::string path = argsObj.find("path") ? argsObj.find("path")->asString("file") : "file";
                br.codeMessage(path, guessLang(path), output);
                filesMutated = true;
                br.repoChanged();
            } else if (toolName == "write_new_file" && startsWith(output, "Created ")) {
                std::string path = argsObj.find("path") ? argsObj.find("path")->asString("file") : "file";
                std::string content = argsObj.find("content") ? argsObj.find("content")->asString("") : "";
                br.codeMessage(path + " (new)", guessLang(path), content);
                filesMutated = true;
                br.repoChanged();
            } else if (toolName == "run_bash") {
                std::string cmd = argsObj.find("command") ? argsObj.find("command")->asString("") : "";
                br.codeMessage("$ " + cmd, "bash", output);
                filesMutated = true; /* mirrors legacy behavior: any bash run may mutate the repo */
                br.repoChanged();
            }
        } else {
            /* GitHub API + everything else goes through the JVM bridge */
            output = br.callTool(toolName, argsJson);
            blocked = startsWith(output, "BLOCKED_BY_SAFETY_GUARD");
            if (blocked) {
                br.blocked(toolName, output);
            } else if (toolName == "github_push_commit") {
                br.status(output);
                explicitPush = true;
                br.repoChanged();
            } else if (startsWith(toolName, "github_")) {
                br.status(output);
            }
        }

        std::string obs = truncateObs(output.empty() ? "(no output)" : output);
        std::string toolResult = "<tool_result name=\"" + toolName + "\">\n" + obs + "\n</tool_result>";
        roles.push_back("user");
        contents.push_back(toolResult);
        br.historyMessage("user", toolResult);
    }

    br.error("Reached max steps (" + std::to_string(steps) + ").");
    return env->NewStringUTF("MAX_STEPS");
}
