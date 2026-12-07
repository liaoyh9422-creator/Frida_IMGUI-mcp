#include "UiTask.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <mutex>
#include <string>
#include <thread>

#include <sys/stat.h>
#include <unistd.h>

#include "Log.h"
#include "JsEngine.h"
#include "Il2CppDumperEngine.h"

namespace UiTask {

namespace {

struct Job {
    Kind kind = Kind::None;
    std::string code;
    bool keepLoaded = false;
};

std::mutex              g_mtx;
std::condition_variable g_cv;
Job                     g_job;
bool                    g_hasJob = false;
bool                    g_started = false;

std::atomic<State>      g_state{State::Idle};
std::mutex              g_textMtx;
std::string             g_statusText = "就绪";
std::string             g_result;

void SetStatus(const std::string& s) {
    std::lock_guard<std::mutex> lk(g_textMtx);
    g_statusText = s;
}

void SetResult(const std::string& s) {
    std::lock_guard<std::mutex> lk(g_textMtx);
    g_result = s;
}

// ============================================================
// 执行 dump
// ============================================================
void RunDump(bool gameOnly, std::string& out) {
    if (!Il2CppDumperEngine::IsReady()) {
        SetStatus("初始化 il2cpp...");
        if (!Il2CppDumperEngine::Initialize(nullptr)) {
            g_state.store(State::Failed);
            out = "il2cpp 初始化失败（非 Unity 进程或符号被剥离）";
            SetStatus("失败");
            return;
        }
    }

    // 与原始项目一致：/sdcard/Download/{包名}/dump.cs
    std::string pkg = Il2CppDumperEngine::GetCurrentPackageName();
    std::string base = "/sdcard/Download";
    if (access("/sdcard/Download", W_OK) != 0 && access("/sdcard", W_OK) == 0) {
        base = "/sdcard";
    }
    std::string dir = base + "/" + pkg;
    mkdir("/sdcard/Download", 0777);
    mkdir(dir.c_str(), 0777);

    SetStatus(gameOnly ? "正在导出游戏核心..." : "正在导出全部 assembly...");
    LOGI("[UiTask] dump start gameOnly=%d", (int) gameOnly);

    auto mode = gameOnly ? Il2CppDumperEngine::DumpMode::GameOnly
                         : Il2CppDumperEngine::DumpMode::Full;

    auto res = Il2CppDumperEngine::Dump(dir, mode, nullptr);

    char buf[1024];
    if (res.success) {
        snprintf(buf, sizeof(buf),
                 "导出完成\n"
                 "assembly: %zu\n"
                 "类: %zu\n"
                 "方法: %zu\n"
                 "大小: %.0f KB\n"
                 "耗时: %.0f ms\n"
                 "\n"
                 "dump.cs:\n%s\n"
                 "script.json:\n%s",
                 res.total_assemblies, res.dumped_classes, res.dumped_methods,
                 res.dump_file_size / 1024.0, res.elapsed_ms,
                 res.dump_cs_path.c_str(), res.script_json_path.c_str());
        g_state.store(State::Done);
        SetStatus("导出完成");
        LOGOK("[UiTask] dump done %zu classes", res.dumped_classes);
    } else {
        snprintf(buf, sizeof(buf), "导出失败\n%s", res.error_message.c_str());
        g_state.store(State::Failed);
        SetStatus("导出失败");
        LOGE("[UiTask] dump failed: %s", res.error_message.c_str());
    }
    out = buf;
}

// ============================================================
// 执行脚本
// ============================================================
void RunScriptJob(const std::string& code, bool keepLoaded, std::string& out) {
    SetStatus(keepLoaded ? "执行脚本（常驻）..." : "执行脚本（跑完卸载）...");
    LOGI("[UiTask] script run len=%zu keep=%d", code.size(), (int) keepLoaded);

    auto r = JsEngine::Execute(code, "UI_Script", 3000, keepLoaded);

    if (!r.ok) {
        g_state.store(State::Failed);
        SetStatus("脚本失败");
        out = "失败: " + r.error;
        return;
    }

    g_state.store(State::Done);

    if (keepLoaded) {
        SetStatus("脚本常驻中");
        char head[128];
        snprintf(head, sizeof(head), "已常驻（ID %d）\n\n", r.scriptId);
        out = head;
        out += r.output;
    } else {
        SetStatus("执行完成");
        out = r.output;
    }

    if (r.output.empty()) {
        out += keepLoaded
             ? "（无输出）\n脚本已保持运行，console.log 输出可用「日志」页查看"
             : "（无输出）\n提示：用 console.log(...) 打印结果";
    }
}

// ============================================================
// 工作线程
// ============================================================
void Worker() {
    while (true) {
        Job job;
        {
            std::unique_lock<std::mutex> lk(g_mtx);
            g_cv.wait(lk, [] { return g_hasJob; });
            job = g_job;
            g_hasJob = false;
        }

        g_state.store(State::Running);

        std::string result;
        try {
            switch (job.kind) {
                case Kind::DumpAll:   RunDump(false, result); break;
                case Kind::DumpGame:  RunDump(true, result);  break;
                case Kind::RunScript: RunScriptJob(job.code, job.keepLoaded, result); break;
                default: break;
            }
        } catch (const std::exception& e) {
            g_state.store(State::Failed);
            SetStatus("异常");
            result = std::string("异常: ") + e.what();
        } catch (...) {
            g_state.store(State::Failed);
            SetStatus("异常");
            result = "未知异常";
        }

        SetResult(result);

        // Done/Failed 已经设置过；若没设置说明任务被跳过
        if (g_state.load() == State::Running) g_state.store(State::Done);

        // 给 UI 一点时间读取结果，再回 Idle
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        g_state.store(State::Idle);
    }
}

void Submit(Job j) {
    Start();
    {
        std::lock_guard<std::mutex> lk(g_mtx);
        g_job = std::move(j);
        g_hasJob = true;
    }
    g_cv.notify_one();
}

} // namespace

// ============================================================
// 对外
// ============================================================
void Start() {
    {
        std::lock_guard<std::mutex> lk(g_mtx);
        if (g_started) return;
        g_started = true;
    }
    std::thread(Worker).detach();
    LOGI("[UiTask] worker started");
}

void SubmitDump(bool gameOnly) {
    Job j;
    j.kind = gameOnly ? Kind::DumpGame : Kind::DumpAll;
    Submit(j);
}

void SubmitScript(const std::string& code, bool keepLoaded) {
    Job j;
    j.kind = Kind::RunScript;
    j.code = code;
    j.keepLoaded = keepLoaded;
    Submit(j);
}

State GetState() { return g_state.load(); }

std::string GetStatusText() {
    std::lock_guard<std::mutex> lk(g_textMtx);
    return g_statusText;
}

std::string GetResult() {
    std::lock_guard<std::mutex> lk(g_textMtx);
    return g_result;
}

void ClearResult() {
    std::lock_guard<std::mutex> lk(g_textMtx);
    g_result.clear();
}

} // namespace UiTask
