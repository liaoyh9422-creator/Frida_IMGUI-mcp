#pragma once
/**
 * 反检测：抹除注入痕迹
 *
 * 三项：
 *   1. HideMapsModule  —— memfd_create + MAP_FIXED 重映射 PT_LOAD 段，
 *                        让 /proc/self/maps 里看不到我们的 .so 路径
 *   2. HideELFHeader   —— 把自身 ELF 头抹成 0，防止内存扫描识别出 ELF
 *   3. ThreadCamouflage —— 持续把 gum-js-loop / pool-frida / fmcp-init
 *                        等线程名改成系统常见名
 *
 * 必须在目标 SO 已加载、且 dladdr 能拿到自身基址之后调用。
 */

namespace Stealth {

    /** 启动隐藏（幂等）。成功后返回 true */
    bool ApplyAll();

    /** 只抹 maps */
    bool HideMaps();

    /** 只抹 ELF 头 */
    bool HideElfHeader();

    /** 启动线程名伪装后台循环（detach） */
    void StartThreadCamouflage();

    /** 各项是否已生效（调试用） */
    bool MapsHidden();
    bool ElfHidden();
}