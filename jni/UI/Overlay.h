#pragma once
/**
 * 悬浮窗 UI
 *
 * 悬浮球按「当前目标」显示不同图标：
 *   Unity IL2CPP  → 立方体（蓝色）
 *   Native (so)   → 芯片（橙色）
 *   未连接        → 感叹号（灰色）
 *
 * 主面板只保留必要信息，具体能力由 AI 走 MCP 调用。
 */

namespace Ovl {

    void Init();
    void OnResize(int w, int h);
    void OnFrame();
    bool OnTouch(int action, float x, float y);
    bool WantsKeyboard();
    void OnImeText(const char* text);
    bool Ready();

    /** 目标状态：决定悬浮球图标 */
    void SetTargetUnity(const char* name);
    void SetTargetNative(const char* name);
    void SetTargetNone(const char* name);

    /** 往面板推一条日志 */
    void PushLog(const char* line);
}