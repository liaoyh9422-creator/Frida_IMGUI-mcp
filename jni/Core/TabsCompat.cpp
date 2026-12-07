/**
 * 原项目 Il2CppDumperEngine 依赖 Tabs::PushLog 把日志推到 ImGui 窗口。
 * 我们这里没有 ImGui 日志页，改为转发到统一日志 + UI 面板。
 */
#include <string>

#include "Log.h"
#include "Overlay.h"

namespace Tabs {
    void PushLog(const std::string& log) {
        LOGI("[Dumper] %s", log.c_str());
        Ovl::PushLog(log.c_str());
    }
}
