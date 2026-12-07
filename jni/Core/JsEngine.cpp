#include "JsEngine.h"
#include "Il2CppBridge.h"
#include "Log.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <pthread.h>
#include <cstdint>
#include <vector>

extern "C" {
#include "frida-gumjs.h"
}

namespace JsEngine {

namespace {

// ============================================================
// 日志队列
// ============================================================
const size_t kMaxLogs = 4000;

struct LogEntry {
    int seq;
    std::string line;
};

std::mutex           g_logMtx;
std::deque<LogEntry> g_logs;
int                  g_logSeq = 0;

// ============================================================
// 引擎状态
// ============================================================
std::atomic<bool> g_ready{false};
GumScriptBackend* g_backend = nullptr;
GMainContext*     g_context = nullptr;
GMainLoop*        g_loop    = nullptr;

// ============================================================
// 一次执行的上下文
// 关键：所有 GumJS 调用（create / load / unload）都必须发生在
// JS 线程（即 GMainContext 的 owner 线程）上，否则会出现
// "main loop is not running" 或直接崩溃。
// ============================================================
struct Waiter {
    std::mutex               mtx;
    std::condition_variable  cv;
    bool                     done = false;      // 脚本加载调用已返回
    bool                     hadError = false;
    std::string              error;
    std::string              collected;         // 本次执行输出
    std::string              result;            // 结构化返回值
    std::chrono::steady_clock::time_point lastOutput;
};

std::mutex g_waiterMtx;
Waiter*    g_currentWaiter = nullptr;

// 常驻脚本
struct ActiveScript {
    int         id;
    std::string name;
    GumScript*  script;
};
std::mutex                g_scriptsMtx;
std::vector<ActiveScript> g_activeScripts;
int                       g_scriptIdCounter = 0;

// ============================================================
// 日志
// ============================================================
void PushLogInternal(int seq, const std::string& line) {
    std::lock_guard<std::mutex> lk(g_logMtx);
    g_logs.push_back({seq, line});
    while (g_logs.size() > kMaxLogs) g_logs.pop_front();
}

int NextSeq() {
    std::lock_guard<std::mutex> lk(g_logMtx);
    return ++g_logSeq;
}

// ============================================================
// 防死循环
// ============================================================
bool StaticReject(const std::string& code, std::string& why) {
    std::string s;
    s.reserve(code.size());
    bool inStr = false, inTpl = false, inLine = false, inBlock = false;
    char quote = 0;
    for (size_t i = 0; i < code.size(); ++i) {
        const char c = code[i];
        const char n = (i + 1 < code.size()) ? code[i + 1] : 0;
        if (inLine)  { if (c == '\n') inLine = false; continue; }
        if (inBlock) { if (c == '*' && n == '/') { inBlock = false; ++i; } continue; }
        if (inStr || inTpl) {
            if (c == '\\') { ++i; continue; }
            if (inStr && c == quote) inStr = false;
            if (inTpl && c == quote) inTpl = false;
            s.push_back(' ');
            continue;
        }
        if (c == '/' && n == '/') { inLine = true; ++i; continue; }
        if (c == '/' && n == '*') { inBlock = true; ++i; continue; }
        if (c == '"' || c == '\'' || c == '`') { inStr = true; quote = c; s.push_back(' '); continue; }
        s.push_back(c);
    }

    std::string t;
    t.reserve(s.size());
    for (char ch : s) if (ch != ' ' && ch != '\t' && ch != '\r' && ch != '\n') t.push_back(ch);

    auto has = [&t](const char* pat) { return t.find(pat) != std::string::npos; };

    if (has("while(true)") || has("while(1)") || has("while(!0)") || has("for(;;)") ||
        (has("do{") && (has("}while(true)") || has("}while(1)")))) {
        why = "脚本里有同步死循环（while(true) / for(;;)）。请改成 "
              "setInterval(function(){ ... }, 16)，否则会把 JS 线程独占，只能重启进程才能恢复。";
        return true;
    }
    if (code.size() > 512 * 1024) {
        why = "脚本超过 512KB，执行期间会长时间独占 JS 线程，请拆分后再提交。";
        return true;
    }
    return false;
}

// ============================================================
// 消息回调（在 JS 线程上被调用）
// ============================================================
// GumJS 的 message 是 JSON：{"type":"send","payload":"..."}
// 只取 payload 文本，其余类型原样记录
std::string ExtractPayload(const std::string& raw) {
    if (raw.empty() || raw[0] != '{') return raw;

    // 找 "payload" 字段
    const std::string key = "\"payload\":";
    size_t k = raw.find(key);
    if (k == std::string::npos) return raw;

    size_t i = k + key.size();
    while (i < raw.size() && (raw[i] == ' ' || raw[i] == '\t')) ++i;
    if (i >= raw.size()) return raw;

    if (raw[i] == '"') {
        // 字符串：反转义
        ++i;
        std::string out;
        out.reserve(raw.size() - i);
        while (i < raw.size()) {
            char c = raw[i];
            if (c == '\\' && i + 1 < raw.size()) {
                char n = raw[i + 1];
                switch (n) {
                    case 'n':  out += '\n'; break;
                    case 't':  out += '\t'; break;
                    case 'r':  out += '\r'; break;
                    case '"':  out += '"';  break;
                    case '\\': out += '\\'; break;
                    case '/':  out += '/';  break;
                    case 'u': {
                        if (i + 5 < raw.size()) {
                            char hex[5] = {raw[i+2], raw[i+3], raw[i+4], raw[i+5], 0};
                            unsigned cp = (unsigned) strtoul(hex, nullptr, 16);
                            // 只处理 ASCII 范围，中文等交给后续 UTF-8 直接传输
                            if (cp < 0x80) out += (char) cp;
                            else if (cp < 0x800) {
                                out += (char)(0xC0 | (cp >> 6));
                                out += (char)(0x80 | (cp & 0x3F));
                            } else {
                                out += (char)(0xE0 | (cp >> 12));
                                out += (char)(0x80 | ((cp >> 6) & 0x3F));
                                out += (char)(0x80 | (cp & 0x3F));
                            }
                            i += 5;
                        }
                        break;
                    }
                    default: out += n;
                }
                i += 2;
                continue;
            }
            if (c == '"') break;
            out += c;
            ++i;
        }
        return out;
    }

    // 非字符串（对象/数组/数字）：截到匹配的结尾
    size_t start = i;
    int depth = 0;
    bool inStr = false;
    while (i < raw.size()) {
        char c = raw[i];
        if (inStr) {
            if (c == '\\') { i += 2; continue; }
            if (c == '"') inStr = false;
        } else {
            if (c == '"') inStr = true;
            else if (c == '{' || c == '[') ++depth;
            else if (c == '}' || c == ']') {
                if (depth == 0) break;
                --depth;
            } else if (c == ',' && depth == 0) break;
        }
        ++i;
    }
    return raw.substr(start, i - start);
}

void OnMessage(const gchar* message, GBytes* data, gpointer user_data) {
    (void) data; (void) user_data;
    if (!message) return;

    // 结构化返回值通道：send('@@RESULT@@', json)
    {
        std::string raw(message);
        size_t k = raw.find("@@RESULT@@");
        if (k != std::string::npos) {
            std::string payload = ExtractPayload(raw);
            // 去掉前缀标记
            size_t m = payload.find("@@RESULT@@");
            if (m != std::string::npos) {
                payload = payload.substr(m + 10);
                if (!payload.empty() && payload[0] == '|') payload.erase(0, 1);
            }
            // 去首尾空白
            while (!payload.empty() && (payload[0] == ' ' || payload[0] == '\n')) payload.erase(0, 1);
            while (!payload.empty() && (payload.back() == ' ' || payload.back() == '\n')) payload.pop_back();

            std::lock_guard<std::mutex> lk(g_waiterMtx);
            if (g_currentWaiter) {
                std::lock_guard<std::mutex> wl(g_currentWaiter->mtx);
                g_currentWaiter->result = payload;
                g_currentWaiter->lastOutput = std::chrono::steady_clock::now();
            }
            return;   // 不进日志
        }
    }

    // 若带二进制数据（send(payload, bytes)），标注一下
    std::string text = ExtractPayload(std::string(message));
    if (data && g_bytes_get_size(data) > 0) {
        char buf[64];
        snprintf(buf, sizeof(buf), " <binary %zu bytes>", g_bytes_get_size(data));
        text += buf;
    }

    PushLogInternal(NextSeq(), text);

    std::lock_guard<std::mutex> lk(g_waiterMtx);
    if (g_currentWaiter) {
        std::lock_guard<std::mutex> wl(g_currentWaiter->mtx);
        g_currentWaiter->collected += text;
        if (g_currentWaiter->collected.empty() || g_currentWaiter->collected.back() != '\n')
            g_currentWaiter->collected += '\n';
        g_currentWaiter->lastOutput = std::chrono::steady_clock::now();
    }
}

// console.log 包装
const char* kConsoleWrapper = R"JS(
(function () {
  function emit(prefix) {
    return function () {
      var parts = [];
      for (var i = 0; i < arguments.length; i++) {
        var a = arguments[i];
        try {
          if (typeof a === 'string') parts.push(a);
          else if (a instanceof Error) parts.push(a.stack || String(a));
          else if (typeof a === 'object' && a !== null) {
            try { parts.push(JSON.stringify(a)); } catch (e) { parts.push(String(a)); }
          } else parts.push(String(a));
        } catch (e) { parts.push('<unprintable>'); }
      }
      send(prefix + parts.join(' '));
    };
  }
  if (typeof console === 'undefined') { globalThis.console = {}; }
  console.log = emit('[LOG] ');
  console.warn = emit('[WARN] ');
  console.error = emit('[ERROR] ');
  console.info = emit('[INFO] ');
})();
)JS";

// ============================================================
// JS 线程上的任务
// ============================================================
struct ExecTask {
    std::string code;
    std::string name;
    bool        keepLoaded = true;
    Waiter*     waiter = nullptr;
};

// 在 JS 线程执行：创建 → 挂 handler → load
gboolean ExecIdle(gpointer user_data) {
    ExecTask* t = (ExecTask*) user_data;

    auto finish = [t](const std::string& err) {
        if (t->waiter) {
            std::lock_guard<std::mutex> lk(t->waiter->mtx);
            t->waiter->done = true;
            t->waiter->hadError = !err.empty();
            t->waiter->error = err;
            t->waiter->cv.notify_all();
        }
    };

    if (!g_backend) { finish("JS 引擎未就绪"); delete t; return G_SOURCE_REMOVE; }

    GError* error = nullptr;
    GumScript* script = gum_script_backend_create_sync(
            g_backend, t->name.c_str(), t->code.c_str(), nullptr, nullptr, &error);

    if (!script) {
        std::string err = "脚本编译失败";
        if (error) { err = error->message; g_error_free(error); }
        PushLogInternal(NextSeq(), "[error] " + err);
        finish(err);
        delete t;
        return G_SOURCE_REMOVE;
    }

    // 必须用 GumJS 自带的 message handler，
    // g_signal_connect 在 gum_init_embedded 环境下会因 GType 未注册而崩溃
    gum_script_set_message_handler(script, OnMessage, nullptr, nullptr);

    // 同步加载：脚本顶层代码在这里执行完（或者开始跑定时器）
    gum_script_load_sync(script, nullptr);

    // 登记常驻脚本
    int assignedId = 0;
    if (t->keepLoaded) {
        std::lock_guard<std::mutex> lk(g_scriptsMtx);
        assignedId = ++g_scriptIdCounter;
        g_activeScripts.push_back({assignedId, t->name, script});
    }

    finish("");

    // 一次性脚本：延迟卸载，留出消息投递时间
    if (!t->keepLoaded) {
        struct UnloadOnce {
            GumScript* s;
        };
        GSource* src = g_timeout_source_new(100);
        g_source_set_callback(src, [](gpointer p) -> gboolean {
            UnloadOnce* u = (UnloadOnce*) p;
            if (u->s) {
                gum_script_unload_sync(u->s, nullptr);
                g_object_unref(u->s);
            }
            delete u;
            return G_SOURCE_REMOVE;
        }, new UnloadOnce{script}, nullptr);
        g_source_attach(src, g_context);
        g_source_unref(src);
    }

    delete t;
    return G_SOURCE_REMOVE;
}

struct StopTask {
    GumScript* script = nullptr;
};

gboolean StopIdle(gpointer user_data) {
    StopTask* t = (StopTask*) user_data;
    if (t->script) {
        gum_script_unload_sync(t->script, nullptr);
        g_object_unref(t->script);
    }
    delete t;
    return G_SOURCE_REMOVE;
}

void PostToJsThread(GSourceFunc fn, gpointer data) {
    GSource* src = g_idle_source_new();
    g_source_set_callback(src, fn, data, nullptr);
    g_source_attach(src, g_context);
    g_source_unref(src);
}

// ============================================================
// JS 线程入口
// ============================================================
void JsThreadEntry() {
    pthread_setname_np(pthread_self(), "worker");

    gum_init_embedded();

    g_context = g_main_context_new();
    g_main_context_push_thread_default(g_context);

    g_backend = gum_script_backend_obtain_v8();
    if (!g_backend) {
        PushLogInternal(NextSeq(), "[error] V8 backend 获取失败");
        return;
    }

    g_loop = g_main_loop_new(g_context, FALSE);
    g_ready.store(true);
    PushLogInternal(NextSeq(), "[info] JsEngine 已就绪 (V8)");

    g_main_loop_run(g_loop);

    g_main_context_pop_thread_default(g_context);
}

} // namespace

// ============================================================
// 对外接口
// ============================================================

void Init() {
    if (g_ready.load()) return;
    std::thread(JsThreadEntry).detach();
}

bool IsReady() { return g_ready.load(); }

void PushLog(const std::string& line) { PushLogInternal(NextSeq(), line); }

void ClearLogs() {
    std::lock_guard<std::mutex> lk(g_logMtx);
    g_logs.clear();
}

std::string ExportLogs(int since, bool plain) {
    std::string out;
    std::lock_guard<std::mutex> lk(g_logMtx);
    out.reserve(g_logs.size() * 64);
    for (auto& e : g_logs) {
        if (e.seq <= since) continue;
        if (!plain) {
            char head[32];
            snprintf(head, sizeof(head), "[#%03d] ", e.seq);
            out += head;
        }
        out += e.line;
        out += '\n';
    }
    return out;
}

void LogStats(int& total, int& errors, int& warns) {
    total = errors = warns = 0;
    std::lock_guard<std::mutex> lk(g_logMtx);
    total = (int) g_logs.size();
    for (auto& e : g_logs) {
        if (e.line.find("[ERROR]") != std::string::npos ||
            e.line.find("[error]") != std::string::npos) ++errors;
        else if (e.line.find("[WARN]") != std::string::npos ||
                 e.line.find("[warn]") != std::string::npos) ++warns;
    }
}

int MaxLogSeq() {
    std::lock_guard<std::mutex> lk(g_logMtx);
    return g_logSeq;
}

Result Execute(const std::string& code, const std::string& name,
               int waitMs, bool keepLoaded) {
    Result r;

    if (!g_ready.load() || !g_context) {
        r.error = "JS 引擎未就绪";
        return r;
    }

    if (waitMs <= 0) waitMs = 800;
    if (waitMs > 5000) waitMs = 5000;

    // 防死循环
    {
        std::string why;
        if (StaticReject(code, why)) {
            r.error = why;
            r.rejected = true;
            PushLog("[warn] 脚本被拒: " + why);
            return r;
        }
    }

    // ============================================================
    // 组装顺序（关键）：
    //   wrapper → toolkit → aihelper → bridge → 用户代码
    //
    // 工具箱必须放在用户代码前面，否则用户脚本执行时 U/W 还不存在。
    // bridge 之所以放中间，是因为它体量大（167KB），
    // 放在最前面会拖慢 Wrapper 的 console 重定向，但顺序上无所谓。
    // ============================================================

    std::string fullCode;

    // 1) console 重定向
    fullCode += kConsoleWrapper;
    fullCode += "\n";

    // 2) 通用工具箱（U.*）
    const bool needsKit =
            code.find("U.") != std::string::npos ||
            code.find("IL2CPP_U") != std::string::npos ||
            code.find("Il2Cpp.perform") != std::string::npos ||
            code.find("W.") != std::string::npos;      // W 依赖 toolkit 的索引
    const bool needsAiHelper =
            code.find("W.") != std::string::npos ||
            code.find("W(") != std::string::npos ||
            code.find("__AIHELPER") != std::string::npos;

    if (needsKit && code.find("__U.built") == std::string::npos) {
        fullCode += Il2Cpp::ToolkitSource();
        fullCode += "\n";
    }

    // 3) AI 辅助工具箱（W.*）—— 依赖 toolkit，必须在其后
    if (needsAiHelper && code.find("globalThis.W =") == std::string::npos) {
        const char* ah = Il2Cpp::AiHelperSource();
        size_t ahLen = ah ? strlen(ah) : 0;
        LOGD("inject", "kit=%d ai=%zu user=%zu", (int) needsKit, ahLen, code.size());
        if (ahLen == 0) LOGE_T("inject", "AiHelperSource 为空");
        fullCode += ah;
        fullCode += "\n";
    }

    // 4) il2cpp bridge + 用户代码（WrapScript 内部就是 bridge + code）
    fullCode += Il2Cpp::WrapScript(code);
    fullCode += "\n";

    LOGD("inject", "组装 kit=%d ai=%d user=%zu total=%zu",
         (int) needsKit, (int) needsAiHelper, code.size(), fullCode.size());

    Waiter waiter;
    waiter.lastOutput = std::chrono::steady_clock::now();

    {
        std::lock_guard<std::mutex> lk(g_waiterMtx);
        g_currentWaiter = &waiter;
    }

    ExecTask* task = new ExecTask();
    task->code = fullCode;
    task->name = name.empty() ? "MCP_Script" : name;
    task->keepLoaded = keepLoaded;
    task->waiter = &waiter;

    PostToJsThread(ExecIdle, task);

    // 等脚本加载完成（create + load 同步返回）或超时
    {
        std::unique_lock<std::mutex> lk(waiter.mtx);
        if (!waiter.cv.wait_for(lk, std::chrono::milliseconds(waitMs),
                                [&waiter] { return waiter.done; })) {
            // 超时：可能脚本正在跑长任务，或 load 卡住
        }

        // 再等一小段收尾输出
        const auto deadline = std::chrono::steady_clock::now()
                              + std::chrono::milliseconds(200);
        while (std::chrono::steady_clock::now() < deadline) {
            const auto now = std::chrono::steady_clock::now();
            if (!waiter.collected.empty()) {
                auto idle = std::chrono::duration_cast<std::chrono::milliseconds>(
                        now - waiter.lastOutput).count();
                if (idle >= 120) break;
            }
            waiter.cv.wait_for(lk, std::chrono::milliseconds(20));
        }
    }

    {
        std::lock_guard<std::mutex> lk(g_waiterMtx);
        g_currentWaiter = nullptr;
    }

    {
        std::lock_guard<std::mutex> wl(waiter.mtx);
        r.output = waiter.collected;
        r.result = waiter.result;
        if (waiter.hadError) { r.error = waiter.error; return r; }
        if (!waiter.done) {
            r.ok = true;   // 超时但脚本可能仍在跑，输出已收集
            r.error = "";
        } else {
            r.ok = true;
        }
    }

    // 查一下刚登记的脚本 ID（按名字找最新的）
    if (keepLoaded) {
        std::lock_guard<std::mutex> lk(g_scriptsMtx);
        for (auto it = g_activeScripts.rbegin(); it != g_activeScripts.rend(); ++it) {
            if (it->name == task->name) { r.scriptId = it->id; break; }
        }
    }

    return r;
}

std::vector<std::pair<int, std::string>> ListScripts() {
    std::lock_guard<std::mutex> lk(g_scriptsMtx);
    std::vector<std::pair<int, std::string>> out;
    out.reserve(g_activeScripts.size());
    for (auto& s : g_activeScripts) out.emplace_back(s.id, s.name);
    return out;
}

bool StopScript(int id, bool all) {
    std::vector<GumScript*> toStop;
    {
        std::lock_guard<std::mutex> lk(g_scriptsMtx);
        if (all) {
            for (auto& s : g_activeScripts) toStop.push_back(s.script);
            g_activeScripts.clear();
        } else {
            for (auto it = g_activeScripts.begin(); it != g_activeScripts.end(); ++it) {
                if (it->id == id) {
                    toStop.push_back(it->script);
                    g_activeScripts.erase(it);
                    break;
                }
            }
        }
    }
    if (toStop.empty()) return false;
    for (auto s : toStop) {
        StopTask* t = new StopTask();
        t->script = s;
        PostToJsThread(StopIdle, t);
    }
    return true;
}

std::vector<std::string> ReadLogs(int since, int limit, const std::string& filter) {
    std::vector<std::string> out;
    if (limit <= 0) limit = 200;

    std::lock_guard<std::mutex> lk(g_logMtx);
    for (auto& e : g_logs) {
        if (e.seq <= since) continue;
        if (!filter.empty() && e.line.find(filter) == std::string::npos) continue;
        out.push_back(e.line);
        if ((int) out.size() >= limit) break;
    }
    return out;
}

} // namespace JsEngine