#pragma once
/**
 * Unity IL2CPP 侦察桥
 *
 * 内嵌 frida-il2cpp-bridge（167KB），按需注入到用户脚本前。
 * 提供 4 个 MCP 工具：
 *   il2cpp_probe     —— 探测模块/版本/assembly 数量
 *   il2cpp_classes   —— 按名称/命名空间搜索类
 *   il2cpp_info      —— 查看某个类/方法的字段与签名
 *   il2cpp_dump      —— 导出全部 assembly → 类 → 方法清单
 */
#include <string>

namespace Il2Cpp {

    /** bridge 是否已在本进程内初始化 */
    bool IsReady();

    /** 把 bridge 代码拼到用户脚本前面 */
    std::string WrapScript(const std::string& userCode);

    /** 是否需要注入（用户脚本里出现 Il2Cpp 且未自带 bundle） */
    bool NeedsBundle(const std::string& userCode);

    /** 通用工具箱 JS 源码（U.build / U.read / U.writeRaw ...） */
    const char* ToolkitSource();

    /** AI 辅助工具箱 JS 源码（W.sdk / W.template / W.dryRun ...） */
    const char* AiHelperSource();

} // namespace Il2Cpp