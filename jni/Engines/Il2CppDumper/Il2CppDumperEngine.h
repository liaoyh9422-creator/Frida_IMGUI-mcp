#pragma once

#include <string>
#include <vector>
#include <functional>
#include <cstdint>

namespace Il2CppDumperEngine {

    enum class DumpMode {
        Full = 0,        // All assemblies (mscorlib, UnityEngine, Assembly-CSharp...)
        GameOnly = 1     // Assembly-CSharp only
    };

    struct DumpResult {
        bool success = false;
        std::string dump_cs_path;
        std::string script_json_path;
        size_t total_assemblies = 0;
        size_t dumped_classes = 0;
        size_t dumped_methods = 0;
        double elapsed_ms = 0.0;
        size_t dump_file_size = 0;
        std::string error_message;
    };

    // Callback type: (int current_class, int total_classes, const char* status_text)
    using ProgressCallback = std::function<void(int current, int total, const char* status)>;

    // Initialize dumper engine using xdl symbol loader
    bool Initialize(void* handle = nullptr);

    // Check if il2cpp is loaded and domain is ready
    bool IsReady();

    // Get detected base address of libil2cpp.so
    uintptr_t GetBaseAddress();

    // Synchronous dump
    DumpResult Dump(const std::string& target_path, DumpMode mode = DumpMode::Full, ProgressCallback progress = nullptr);

    // Asynchronous dump in background thread
    void DumpAsync(const std::string& target_path, DumpMode mode,
                   std::function<void(const DumpResult&)> on_complete,
                   ProgressCallback progress = nullptr);

    // Status queries
    bool IsDumping();
    std::string GetCurrentStatus();
    DumpResult GetLastResult();

    // Default suggested dump directory (including package-named subfolder)
    std::string GetDefaultDumpDir();
    std::string GetCurrentPackageName();
}
