#include "Log.h"

#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <mutex>
#include <string>
#include <unistd.h>
#include <sys/stat.h>
#include <android/log.h>

namespace Log {

namespace {

std::atomic<int>  g_seq{0};
std::atomic<int>  g_minLevel{LVL_INFO};
std::mutex        g_mtx;
std::string       g_path;
bool              g_inited = false;

// 去重：记住上一行，连续相同时折叠
std::string       g_lastLine;
int               g_repeat = 0;

const char* LevelName(Level lv) {
    switch (lv) {
        case LVL_DBG:  return "DBG";
        case LVL_INFO: return "INFO";
        case LVL_OK:   return "OK";
        case LVL_WARN: return "WARN";
        case LVL_ERR:  return "ERR";
    }
    return "?";
}

int AndroidLevel(Level lv) {
    switch (lv) {
        case LVL_DBG:  return ANDROID_LOG_DEBUG;
        case LVL_INFO: return ANDROID_LOG_INFO;
        case LVL_OK:   return ANDROID_LOG_INFO;
        case LVL_WARN: return ANDROID_LOG_WARN;
        case LVL_ERR:  return ANDROID_LOG_ERROR;
    }
    return ANDROID_LOG_INFO;
}

void WriteRaw(const std::string& line) {
    __android_log_write(ANDROID_LOG_INFO, "FridaMCP", line.c_str());
    if (g_path.empty()) return;
    FILE* fp = fopen(g_path.c_str(), "a");
    if (fp) {
        fputs(line.c_str(), fp);
        fputc('\n', fp);
        fclose(fp);
    }
}

/** 把超长内容折行：每 120 字符断一次，后续行缩进 */
void AppendWrapped(std::string& out, const char* body) {
    const size_t kWidth = 120;
    size_t len = strlen(body);
    if (len == 0) return;

    size_t pos = 0;
    while (pos < len) {
        if (pos > 0) out += "\n              ";   // 缩进对齐
        size_t take = (len - pos > kWidth) ? kWidth : (len - pos);
        out.append(body + pos, take);
        pos += take;
    }
}

} // namespace

void Init(const char* fileName) {
    std::lock_guard<std::mutex> lk(g_mtx);
    if (g_inited) return;
    g_inited = true;

    const char* dir = "/sdcard/Download/FridaMCP";
    mkdir("/sdcard", 0777);
    mkdir("/sdcard/Download", 0777);
    mkdir(dir, 0777);

    g_path = std::string(dir) + "/" + (fileName ? fileName : "fmcp.log");

    FILE* fp = fopen(g_path.c_str(), "w");
    if (fp) {
        fprintf(fp, "==== Frida_IMGUI-mcp ====\n");
        fclose(fp);
    } else {
        g_path.clear();
    }
}

void SetMinLevel(Level lv) { g_minLevel.store((int) lv); }
Level GetMinLevel() { return (Level) g_minLevel.load(); }

void Write(Level lvl, const char* tag, const char* fmt, ...) {
    if ((int) lvl < g_minLevel.load()) return;

    char body[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(body, sizeof(body), fmt, ap);
    va_end(ap);

    // 时间
    char stamp[16];
    time_t now = time(nullptr);
    struct tm tmv;
    localtime_r(&now, &tmv);
    strftime(stamp, sizeof(stamp), "%H:%M:%S", &tmv);

    const int seq = g_seq.fetch_add(1) + 1;

    std::string line;
    line.reserve(256);
    char head[96];
    snprintf(head, sizeof(head), "[%s][#%03d][%-4s][%s] ",
             stamp, seq, LevelName(lvl), tag ? tag : "-");
    line += head;
    AppendWrapped(line, body);

    // logcat
    __android_log_write(AndroidLevel(lvl), "FridaMCP", line.c_str());

    std::lock_guard<std::mutex> lk(g_mtx);

    // 去重：与上一行完全相同 → 累加计数，不写盘
    if (line == g_lastLine) {
        ++g_repeat;
        return;
    }

    // 之前有重复 → 先补一行计数
    if (g_repeat > 0) {
        char rep[96];
        snprintf(rep, sizeof(rep), "              ^^^ 上一行重复 %d 次", g_repeat);
        WriteRaw(rep);
        g_repeat = 0;
    }

    if (!g_path.empty()) {
        FILE* fp = fopen(g_path.c_str(), "a");
        if (fp) {
            fputs(line.c_str(), fp);
            fputc('\n', fp);
            fclose(fp);
        }
    }
    g_lastLine = line;
}

int LastSeq() { return g_seq.load(); }

const std::string& FilePath() { return g_path; }

void Section(const char* title) {
    char buf[160];
    snprintf(buf, sizeof(buf), "───────── %s ─────────", title ? title : "");
    Write(LVL_INFO, "-", "%s", buf);
}

} // namespace Log
