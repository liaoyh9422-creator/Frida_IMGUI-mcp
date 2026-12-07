#include "Il2CppDumperEngine.h"
#include "il2cpp_dump.h"
#include "log.h"
#include <thread>
#include <mutex>
#include <atomic>
#include <chrono>
#include <sys/stat.h>
#include <unistd.h>

namespace Tabs {
    void PushLog(const std::string& log);
}

namespace Il2CppDumperEngine {

    static std::atomic<bool> s_is_dumping{false};
    static std::mutex s_status_mutex;
    static std::string s_current_status = "就绪";
    static DumpResult s_last_result;

    static void LogMessage(const std::string& msg) {
        LOGI("%s", msg.c_str());
        // Also push to ImGui log window if available
        Tabs::PushLog(msg);
    }

    bool Initialize(void* handle) {
        return il2cpp_api_init_safe(handle);
    }

    bool IsReady() {
        return il2cpp_is_ready();
    }

    uintptr_t GetBaseAddress() {
        return static_cast<uintptr_t>(il2cpp_get_base_address());
    }

    bool IsDumping() {
        return s_is_dumping.load();
    }

    std::string GetCurrentStatus() {
        std::lock_guard<std::mutex> lock(s_status_mutex);
        return s_current_status;
    }

    DumpResult GetLastResult() {
        std::lock_guard<std::mutex> lock(s_status_mutex);
        return s_last_result;
    }

    std::string GetCurrentPackageName() {
        FILE* fp = fopen("/proc/self/cmdline", "r");
        if (!fp) return "unknown_game";
        char buf[256] = {0};
        size_t n = fread(buf, 1, sizeof(buf) - 1, fp);
        fclose(fp);
        if (n > 0) {
            std::string pkg(buf);
            size_t colon = pkg.find(':');
            if (colon != std::string::npos) pkg = pkg.substr(0, colon);
            while (!pkg.empty() && (pkg.back() == '\0' || pkg.back() == '\r' || pkg.back() == '\n' || pkg.back() == ' ')) {
                pkg.pop_back();
            }
            if (!pkg.empty()) return pkg;
        }
        return "unknown_game";
    }

    std::string GetDefaultDumpDir() {
        std::string pkg = GetCurrentPackageName();
        std::string base = "/sdcard/Download";
        if (access("/sdcard/Download", W_OK) != 0 && access("/sdcard", W_OK) == 0) {
            base = "/sdcard";
        }
        return base + "/" + pkg + "/dump.cs";
    }

    DumpResult Dump(const std::string& target_path, DumpMode mode, ProgressCallback progress) {
        DumpResult result;
        if (s_is_dumping.exchange(true)) {
            result.success = false;
            result.error_message = "另一个 Dump 任务正在执行中";
            return result;
        }

        {
            std::lock_guard<std::mutex> lock(s_status_mutex);
            s_current_status = "正在初始化 Dump 引擎...";
        }
        LogMessage("[Il2CppDumper] 开始原生高保真 Dump (Zygisk-Il2CppDumper 引擎)...");

        auto t_start = std::chrono::high_resolution_clock::now();

        auto internal_progress = [&progress](int current, int total, const char* status) {
            {
                std::lock_guard<std::mutex> lock(s_status_mutex);
                s_current_status = std::string("已解析: ") + std::to_string(current) + " 个类 (" + (status ? status : "") + ")";
            }
            if (progress) {
                progress(current, total, status);
            }
        };

        std::string err;
        bool ok = il2cpp_dump_to_file(target_path.c_str(),
                                      static_cast<int>(mode),
                                      &result.total_assemblies,
                                      &result.dumped_classes,
                                      &result.dumped_methods,
                                      &result.dump_cs_path,
                                      &result.script_json_path,
                                      &err,
                                      internal_progress);

        auto t_end = std::chrono::high_resolution_clock::now();
        result.elapsed_ms = std::chrono::duration<double, std::milli>(t_end - t_start).count();
        result.success = ok;
        result.error_message = err;

        if (ok) {
            struct stat st;
            if (stat(result.dump_cs_path.c_str(), &st) == 0) {
                result.dump_file_size = st.st_size;
            }

            char summary[256];
            snprintf(summary, sizeof(summary), 
                     "[Il2CppDumper] Dump 成功! 程序集: %zu, 类: %zu, 方法: %zu, 耗时: %.1fms, 大小: %.2fMB",
                     result.total_assemblies, result.dumped_classes, result.dumped_methods,
                     result.elapsed_ms, (double)result.dump_file_size / (1024.0 * 1024.0));
            LogMessage(summary);
            LogMessage("[Il2CppDumper] 导出路径: " + result.dump_cs_path);
            LogMessage("[Il2CppDumper] IDA脚本映射: " + result.script_json_path);

            {
                std::lock_guard<std::mutex> lock(s_status_mutex);
                s_current_status = std::string("完成: ") + std::to_string(result.dumped_classes) + " 个类, 耗时 " + std::to_string((int)result.elapsed_ms) + "ms";
                s_last_result = result;
            }
        } else {
            LogMessage("[Il2CppDumper] Dump 失败: " + err);
            {
                std::lock_guard<std::mutex> lock(s_status_mutex);
                s_current_status = "失败: " + err;
                s_last_result = result;
            }
        }

        s_is_dumping.store(false);
        return result;
    }

    void DumpAsync(const std::string& target_path, DumpMode mode,
                   std::function<void(const DumpResult&)> on_complete,
                   ProgressCallback progress) {
        std::thread([target_path, mode, on_complete, progress]() {
            DumpResult res = Dump(target_path, mode, progress);
            if (on_complete) {
                on_complete(res);
            }
        }).detach();
    }
}
