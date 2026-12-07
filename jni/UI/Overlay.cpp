#include "Overlay.h"

#include <GLES3/gl3.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <mutex>

#include "imgui.h"
#include "imgui_internal.h"
#include "imgui_impl_opengl3.h"
#include "font.h"
#include "AppIcon.h"
#include "UiTask.h"
#include "LogFmt.h"
#include "JsEngine.h"

// 来自 main.cpp
std::string GetClipboardText();
bool SetClipboardText(const std::string& text);

#include "Log.h"

#ifndef FMCP_BUILD_STAMP
#define FMCP_BUILD_STAMP "dev"
#endif

namespace Ovl {

namespace {

bool  g_ready   = false;
int   g_w = 1080, g_h = 2360;
bool  g_show    = false;
bool  g_visible = true;

// 悬浮球
float g_ballX = 36.0f, g_ballY = 400.0f;
bool  g_dragging = false;
bool  g_moved    = false;
float g_dragOffX = 0, g_dragOffY = 0;
const float kBallSize = 145.0f;

// 面板是否已定位过（关闭再打开时保留用户拖动后的位置）
bool g_panelPlaced = false;

// 脚本编辑器缓冲
char g_scriptBuf[8192] =
        "// 在这里写 Frida JS\n"
        "console.log('pid=' + Process.id);\n"
        "console.log('arch=' + Process.arch);\n";
bool g_autoScrollLog = true;
std::string g_resultTip;        // 操作提示（粘贴/清空）
int  g_logCursor = 0;        // 已显示到的日志序号

// 目标信息（由 C++ 侧状态推断当前"目标"）
enum TargetKind {
    TARGET_NONE = 0,
    TARGET_UNITY,      // li2cpp 已探测到
    TARGET_NATIVE,     // 只有 so / 原生进程
};

std::mutex g_targetMtx;
TargetKind g_target = TARGET_NONE;
std::string g_targetName = "未连接";

void SetTarget(TargetKind k, const std::string& name) {
    std::lock_guard<std::mutex> lk(g_targetMtx);
    g_target = k;
    g_targetName = name;
}

TargetKind GetTarget() {
    std::lock_guard<std::mutex> lk(g_targetMtx);
    return g_target;
}

std::string GetTargetName() {
    std::lock_guard<std::mutex> lk(g_targetMtx);
    return g_targetName;
}

// 日志
std::mutex g_logMtx;
std::vector<std::string> g_logs;

void PushUiLog(const std::string& s) {
    std::lock_guard<std::mutex> lk(g_logMtx);
    g_logs.push_back(s);
    if (g_logs.size() > 200) g_logs.erase(g_logs.begin());
}

// ============================================================
// 样式
// ============================================================
void ApplyStyle() {
    ImGuiStyle& st = ImGui::GetStyle();
    st.FramePadding      = ImVec2(15, 12);
    st.ItemSpacing       = ImVec2(15, 12);
    st.WindowPadding     = ImVec2(21, 18);
    st.WindowRounding    = 24.0f;
    st.ChildRounding     = 17.0f;
    st.FrameRounding     = 14.0f;
    st.PopupRounding     = 12.0f;
    st.ScrollbarRounding = 17.0f;
    st.GrabRounding      = 14.0f;
    st.TabRounding       = 14.0f;
    st.WindowBorderSize  = 0.0f;

    ImVec4* c = st.Colors;
    c[ImGuiCol_WindowBg]      = ImVec4(0.09f, 0.10f, 0.12f, 0.96f);
    c[ImGuiCol_TitleBg]       = ImVec4(0.13f, 0.15f, 0.19f, 1.00f);
    c[ImGuiCol_TitleBgActive] = ImVec4(0.17f, 0.21f, 0.27f, 1.00f);
    c[ImGuiCol_Button]        = ImVec4(0.21f, 0.46f, 0.74f, 0.90f);
    c[ImGuiCol_ButtonHovered] = ImVec4(0.27f, 0.56f, 0.86f, 1.00f);
    c[ImGuiCol_ButtonActive]  = ImVec4(0.17f, 0.39f, 0.63f, 1.00f);
    c[ImGuiCol_FrameBg]       = ImVec4(0.15f, 0.17f, 0.21f, 1.00f);
    c[ImGuiCol_FrameBgHovered]= ImVec4(0.19f, 0.22f, 0.28f, 1.00f);
    c[ImGuiCol_Text]          = ImVec4(0.92f, 0.94f, 0.96f, 1.00f);
    c[ImGuiCol_TextDisabled]  = ImVec4(0.50f, 0.53f, 0.58f, 1.00f);
}

// ============================================================
// 悬浮球：按目标画图标
// ============================================================

void DrawBall(ImDrawList* dl) {
    const ImVec2 c(g_ballX + kBallSize * 0.5f, g_ballY + kBallSize * 0.5f);
    const float r = kBallSize * 0.5f;

    const TargetKind t = GetTarget();

    // 状态色（角标用）
    ImU32 accent;
    switch (t) {
        case TARGET_UNITY:  accent = IM_COL32(90, 200, 255, 255); break;
        case TARGET_NATIVE: accent = IM_COL32(255, 190, 90, 255); break;
        default:            accent = IM_COL32(150, 155, 165, 255); break;
    }

    // 外阴影
    dl->AddCircleFilled(c, r + 5.0f, IM_COL32(0, 0, 0, 80));

    // 尝试画 App 图标
    const unsigned int tex = AppIcon::GetTexture();
    if (tex != 0) {
        // 圆形裁剪的图标
        dl->AddImageRounded((ImTextureID)(uintptr_t) tex,
                            ImVec2(c.x - r, c.y - r),
                            ImVec2(c.x + r, c.y + r),
                            ImVec2(0, 0), ImVec2(1, 1),
                            IM_COL32(255, 255, 255, 255),
                            r);
        // 白色描边
        dl->AddCircle(c, r, IM_COL32(255, 255, 255, 200), 64, 2.6f);
    } else {
        // 兜底：底色圆 + 文字
        dl->AddCircleFilled(c, r, IM_COL32(52, 56, 64, 235), 64);
        dl->AddCircle(c, r, IM_COL32(160, 165, 180, 220), 64, 2.4f);

        ImFont* font = ImGui::GetFont();
        const char* label = "菜单";
        ImVec2 ts = font->CalcTextSizeA(font->FontSize * 0.52f, FLT_MAX, 0, label);
        dl->AddText(font, font->FontSize * 0.52f,
                    ImVec2(c.x - ts.x * 0.5f, c.y - ts.y * 0.5f),
                    IM_COL32(235, 240, 250, 255), label);
    }

    // 右上角状态点
    const ImVec2 dot(c.x + r * 0.66f, c.y - r * 0.66f);
    dl->AddCircleFilled(dot, 13.0f, IM_COL32(20, 22, 26, 220), 32);
    dl->AddCircleFilled(dot, 9.0f, accent, 32);
}

// ============================================================
// 主面板（精简）
// ============================================================

void DrawPanel() {
    float pw = g_w * 0.96f;
    if (pw > 1100.0f) pw = 1100.0f;
    float ph = g_h * 0.82f;
    if (ph > 1600.0f) ph = 1600.0f;

    if (!g_panelPlaced) {
        ImGui::SetNextWindowSize(ImVec2(pw, ph), ImGuiCond_Always);
        ImGui::SetNextWindowPos(ImVec2((g_w - pw) * 0.5f, g_h * 0.28f), ImGuiCond_Always);
        g_panelPlaced = true;
    }

    if (!ImGui::Begin("FMCP", &g_visible,
                      ImGuiWindowFlags_NoCollapse |
                      ImGuiWindowFlags_NoSavedSettings |
                      ImGuiWindowFlags_NoResize)) {
        ImGui::End();
        return;
    }

    // ============ 顶部状态条 ============
    {
        const TargetKind t = GetTarget();
        const char* kindText = (t == TARGET_UNITY)  ? "Unity IL2CPP" :
                               (t == TARGET_NATIVE) ? "Native"        : "未连接";
        ImVec4 kindCol = (t == TARGET_UNITY)  ? ImVec4(0.42f, 0.80f, 1.00f, 1.0f) :
                         (t == TARGET_NATIVE) ? ImVec4(1.00f, 0.76f, 0.36f, 1.0f) :
                                                ImVec4(0.55f, 0.58f, 0.62f, 1.0f);
        ImGui::TextColored(kindCol, "%s", kindText);
        ImGui::SameLine();
        ImGui::TextDisabled("|");
        ImGui::SameLine();
        ImGui::TextDisabled("%s", GetTargetName().c_str());
        ImGui::SameLine();
        ImGui::TextDisabled("|");
        ImGui::SameLine();
        ImGui::TextDisabled("MCP :8892");

        // 任务状态
        auto st = UiTask::GetState();
        if (st == UiTask::State::Running) {
            ImGui::SameLine();
            ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.3f, 1.0f), "| %s",
                               UiTask::GetStatusText().c_str());
        }
    }

    ImGui::Separator();

    // ============ Tab 区 ============
    if (ImGui::BeginTabBar("##fmcp_tabs", ImGuiTabBarFlags_None)) {

        // ---------- Tab 1: 脚本 ----------
        if (ImGui::BeginTabItem("脚本")) {
            ImGui::TextDisabled("在下面写 Frida JS，点运行。输出见「日志」页。");

            float avail = ImGui::GetContentRegionAvail().y;
            float editorH = avail * 0.58f;

            ImGui::InputTextMultiline("##script", g_scriptBuf, sizeof(g_scriptBuf),
                                      ImVec2(-1, editorH));

            const bool running = (UiTask::GetState() == UiTask::State::Running);
            const auto scripts = JsEngine::ListScripts();
            const int liveCount = (int) scripts.size();

            // ---- 运行状态条 ----
            {
                if (running) {
                    ImGui::TextColored(ImVec4(1.00f, 0.75f, 0.30f, 1.00f), "执行中");
                    ImGui::SameLine();
                    ImGui::TextDisabled("%s", UiTask::GetStatusText().c_str());
                } else if (liveCount > 0) {
                    ImGui::TextColored(ImVec4(0.35f, 0.90f, 0.55f, 1.00f),
                                       "运行中：%d 个脚本", liveCount);
                } else {
                    ImGui::TextDisabled("空闲：无脚本运行");
                }
            }

            ImGui::Spacing();

            // ---- 第一行按钮：运行 / 停止 ----
            if (running) ImGui::BeginDisabled();
            if (ImGui::Button("运行（常驻）", ImVec2(225, 69))) {
                UiTask::SubmitScript(std::string(g_scriptBuf), true);
            }
            if (running) ImGui::EndDisabled();

            ImGui::SameLine();

            // 停止：停掉所有常驻脚本
            {
                const bool canStop = (liveCount > 0) && !running;
                if (!canStop) ImGui::BeginDisabled();
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.60f, 0.16f, 0.16f, 0.92f));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.78f, 0.22f, 0.22f, 1.0f));
                ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.48f, 0.12f, 0.12f, 1.0f));
                if (ImGui::Button("停止", ImVec2(120, 69))) {
                    JsEngine::StopScript(0, true);
                    g_resultTip = "已停止全部脚本";
                }
                ImGui::PopStyleColor(3);
                if (!canStop) ImGui::EndDisabled();
            }

            ImGui::SameLine();
            if (running) ImGui::BeginDisabled();
            if (ImGui::Button("运行一次性", ImVec2(210, 69))) {
                UiTask::SubmitScript(std::string(g_scriptBuf), false);
            }
            if (running) ImGui::EndDisabled();

            ImGui::Spacing();

            // ---- 第二行：编辑操作 ----
            if (ImGui::Button("清空", ImVec2(135, 54))) {
                g_scriptBuf[0] = '\0';
                g_resultTip = "已清空编辑器";
            }

            ImGui::SameLine();
            if (ImGui::Button("粘贴", ImVec2(135, 54))) {
                std::string clip = GetClipboardText();
                if (clip.empty()) {
                    g_resultTip = "剪贴板为空，或 App 不在前台（Android 10+ 限制）";
                } else if (clip.size() >= sizeof(g_scriptBuf)) {
                    g_resultTip = "剪贴板内容过大（" + std::to_string(clip.size()) +
                                  " 字节），已截断";
                    strncpy(g_scriptBuf, clip.c_str(), sizeof(g_scriptBuf) - 1);
                    g_scriptBuf[sizeof(g_scriptBuf) - 1] = '\0';
                } else {
                    strncpy(g_scriptBuf, clip.c_str(), sizeof(g_scriptBuf) - 1);
                    g_scriptBuf[sizeof(g_scriptBuf) - 1] = '\0';
                    g_resultTip = "已粘贴 " + std::to_string(clip.size()) + " 字节";
                }
            }

            ImGui::SameLine();
            ImGui::Checkbox("跟随日志", &g_autoScrollLog);

            // ---- 常驻脚本列表 ----
            if (liveCount > 0) {
                ImGui::Separator();
                ImGui::TextDisabled("常驻脚本");
                for (auto& sp : scripts) {
                    ImGui::PushID(sp.first);
                    ImGui::Text("  #%d  %s", sp.first, sp.second.c_str());
                    ImGui::SameLine(ImGui::GetContentRegionAvail().x - 30);
                    if (ImGui::SmallButton("X")) {
                        JsEngine::StopScript(sp.first, false);
                        g_resultTip = "已停止脚本 #" + std::to_string(sp.first);
                    }
                    ImGui::PopID();
                }
            }

            ImGui::Separator();
            if (!g_resultTip.empty()) {
                ImGui::TextColored(ImVec4(0.55f, 0.80f, 1.0f, 1.0f), "%s",
                                   g_resultTip.c_str());
            }

            std::string r = UiTask::GetResult();
            if (!r.empty()) {
                ImGui::TextWrapped("%s", r.c_str());
            } else if (g_resultTip.empty()) {
                ImGui::TextDisabled("（尚未执行）");
            }

            ImGui::EndTabItem();
        }

        // ---------- Tab 2: 日志 ----------
        if (ImGui::BeginTabItem("日志")) {
            int maxSeq = JsEngine::MaxLogSeq();
            auto lines = JsEngine::ReadLogs(g_logCursor, 400, "");

            // ---- 常驻脚本管理 ----
            {
                auto scripts = JsEngine::ListScripts();
                if (!scripts.empty()) {
                    ImGui::TextColored(ImVec4(0.45f, 0.85f, 1.0f, 1.0f),
                                       "常驻脚本 %d 个", (int) scripts.size());
                    ImGui::SameLine();
                    if (ImGui::SmallButton("全部停止")) {
                        JsEngine::StopScript(0, true);
                        scripts.clear();
                    }
                    for (auto& sp : scripts) {
                        ImGui::PushID(sp.first);
                        ImGui::Text("  #%d  %s", sp.first, sp.second.c_str());
                        ImGui::SameLine(ImGui::GetContentRegionAvail().x - 70);
                        if (ImGui::SmallButton("停止")) {
                            JsEngine::StopScript(sp.first, false);
                        }
                        ImGui::PopID();
                    }
                    ImGui::Separator();
                }
            }

            // 统计
            {
                int total = 0, errs = 0, warns = 0;
                JsEngine::LogStats(total, errs, warns);
                ImGui::TextDisabled("共 %d 条", total);
                ImGui::SameLine();
                ImGui::TextColored(ImVec4(1.0f, 0.50f, 0.50f, 1.0f), "错误 %d", errs);
                ImGui::SameLine();
                ImGui::TextColored(ImVec4(1.0f, 0.80f, 0.35f, 1.0f), "警告 %d", warns);
                ImGui::SameLine();
                ImGui::TextDisabled("最新 #%d", maxSeq);
            }

            ImGui::Spacing();
            {
                // 复制（带序号）
                if (ImGui::Button("复制全部", ImVec2(180, 60))) {
                    std::string txt = JsEngine::ExportLogs(0, false);
                    if (txt.empty()) g_resultTip = "日志为空";
                    else if (SetClipboardText(txt))
                        g_resultTip = "已复制 " + std::to_string(txt.size()) + " 字节到剪贴板";
                    else
                        g_resultTip = "复制失败（剪贴板不可用）";
                }
                ImGui::SameLine();

                // 复制（纯内容，方便贴到别处）
                if (ImGui::Button("复制纯文本", ImVec2(225, 60))) {
                    std::string txt = JsEngine::ExportLogs(0, true);
                    if (txt.empty()) g_resultTip = "日志为空";
                    else if (SetClipboardText(txt))
                        g_resultTip = "已复制纯文本 " + std::to_string(txt.size()) + " 字节";
                    else
                        g_resultTip = "复制失败";
                }
                ImGui::SameLine();

                if (ImGui::Button("清屏", ImVec2(135, 60))) {
                    g_logCursor = maxSeq;
                    LogFmt::Reset();
                    g_resultTip = "已清空显示（缓冲保留）";
                }
                ImGui::SameLine();
                if (ImGui::Button("清空缓冲", ImVec2(180, 60))) {
                    JsEngine::ClearLogs();
                    g_logCursor = 0;
                    LogFmt::Reset();
                    g_resultTip = "已清空全部日志缓冲";
                }
                ImGui::SameLine();
                ImGui::Checkbox("跟随", &g_autoScrollLog);
            }

            if (!g_resultTip.empty()) {
                ImGui::TextColored(ImVec4(0.55f, 0.80f, 1.0f, 1.0f), "%s", g_resultTip.c_str());
            }

            ImGui::Separator();

            // 结构化渲染：前缀分离 + JSON 美化 + 长内容折叠
            ImGui::BeginChild("##logscroll", ImVec2(0, 0), ImGuiChildFlags_None,
                              ImGuiWindowFlags_None);

            const float availW = ImGui::GetContentRegionAvail().x - 12.0f;

            int seq = g_logCursor;
            for (auto& l : lines) {
                ++seq;
                auto ln = LogFmt::Parse(l);
                LogFmt::Render(ln, seq, availW);
            }

            if (g_autoScrollLog && !lines.empty()) {
                if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 60) {
                    ImGui::SetScrollHereY(1.0f);
                }
            }
            ImGui::EndChild();

            ImGui::EndTabItem();
        }

        // ---------- Tab 3: Dump ----------
        if (ImGui::BeginTabItem("Dump")) {
            ImGui::TextDisabled("调用原生引擎直接解析 il2cpp，输出可喂 IDA / Ghidra");
            ImGui::Separator();

            bool running = (UiTask::GetState() == UiTask::State::Running);

            if (running) ImGui::BeginDisabled();

            if (ImGui::Button("导出全部 assembly", ImVec2(-1, 90))) {
                UiTask::SubmitDump(false);
            }
            ImGui::TextDisabled("慢，体积大。包含 mscorlib / UnityEngine / 全部业务 DLL");

            ImGui::Spacing();

            if (ImGui::Button("仅导出游戏核心", ImVec2(-1, 90))) {
                UiTask::SubmitDump(true);
            }
            ImGui::TextDisabled("快。只导 Assembly-CSharp，通常够用");

            if (running) ImGui::EndDisabled();

            ImGui::Spacing();
            ImGui::Separator();

            if (running) {
                ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.3f, 1.0f), "%s",
                                   UiTask::GetStatusText().c_str());
            }

            std::string r = UiTask::GetResult();
            if (!r.empty()) {
                ImGui::BeginChild("##dumpres", ImVec2(0, 0), ImGuiChildFlags_None,
                                  ImGuiWindowFlags_HorizontalScrollbar);
                ImGui::TextWrapped("%s", r.c_str());
                ImGui::EndChild();
            } else {
                ImGui::TextDisabled("输出目录：/sdcard/Download/{包名}/dump.cs");
            }

            ImGui::EndTabItem();
        }

        // ---------- Tab 4: 关于 ----------
        if (ImGui::BeginTabItem("关于")) {
            ImGui::TextDisabled("MCP 地址");
            ImGui::Text("  http://127.0.0.1:8892/mcp");

            ImGui::Spacing();
            ImGui::TextDisabled("MCP 工具（3 个）");
            ImGui::Text("  script  : run / list / stop / logs");
            ImGui::Text("  il2cpp : probe / find / fields / methods");
            ImGui::Text("            read / write / call / hook / dump");
            ImGui::Text("  memory  : scan / refine / poke / hits");

            ImGui::Spacing();
            ImGui::TextDisabled("日志文件");
            ImGui::Text("  /sdcard/Download/FridaMCP/layer2.log");

            ImGui::Spacing();
            ImGui::TextDisabled("Dump 输出");
            ImGui::Text("  /sdcard/Download/{包名}/dump.cs");

            ImGui::Spacing();
            ImGui::Separator();
            if (ImGui::Button("收起面板", ImVec2(-1, 75))) {
                g_show = false;
            }

            ImGui::EndTabItem();
        }

        ImGui::EndTabBar();
    }

    ImGui::End();
}

} // namespace

// ============================================================
// 对外
// ============================================================
void Init() {
    if (g_ready) return;

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;

    ImFont* f = io.Fonts->AddFontFromMemoryTTF(
            (void*) font_v, font_v_size, 45.0f, nullptr,
            io.Fonts->GetGlyphRangesChineseFull());
    if (f) {
        LOGOK("UI: 字体已注册 %.0fpx（atlas 延迟构建）", f->FontSize);
    } else {
        LOGE("UI: 字体注册失败（font_v=%p size=%d）",
             (const void*) font_v, (int) font_v_size);
    }

    ApplyStyle();
    ImGui_ImplOpenGL3_Init("#version 300 es");

    if (!ImGui_ImplOpenGL3_CreateDeviceObjects()) {
        LOGE("UI: OpenGL3 设备对象创建失败");
    }

    g_ready = true;
    LOGOK("UI: ImGui 初始化完成");
}

void OnResize(int w, int h) {
    g_w = w > 0 ? w : g_w;
    g_h = h > 0 ? h : g_h;

    static bool placed = false;
    if (!placed) {
        g_ballX = 36.0f;
        g_ballY = g_h * 0.22f;
        placed = true;
    }
}

void SetTargetUnity(const char* name) {
    SetTarget(TARGET_UNITY, name && *name ? name : "Unity");
}

void SetTargetNative(const char* name) {
    SetTarget(TARGET_NATIVE, name && *name ? name : "libil2cpp");
}

void SetTargetNone(const char* name) {
    SetTarget(TARGET_NONE, name ? name : "未连接");
}

void OnFrame() {
    if (!g_ready) { Init(); return; }

    ImGui_ImplOpenGL3_NewFrame();

    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = ImVec2((float) g_w, (float) g_h);
    io.DisplayFramebufferScale = ImVec2(1.0f, 1.0f);

    ImGui::NewFrame();

    ImDrawList* fg = ImGui::GetForegroundDrawList();
    DrawBall(fg);

    if (g_show) DrawPanel();

    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

bool OnTouch(int action, float x, float y) {
    if (!g_ready) return false;

    ImGuiIO& io = ImGui::GetIO();

    const bool inBall = (x >= g_ballX && x <= g_ballX + kBallSize &&
                         y >= g_ballY && y <= g_ballY + kBallSize);

    switch (action) {
        case 0:  // DOWN
            if (inBall) {
                g_dragging = true;
                g_moved = false;
                g_dragOffX = x - g_ballX;
                g_dragOffY = y - g_ballY;
                return true;
            }
            io.AddMousePosEvent(x, y);
            io.AddMouseButtonEvent(0, true);
            break;

        case 2:  // MOVE
            // 先把位置告诉 ImGui —— 拖动窗口依赖 MouseDelta，
            // 如果只在 WantCaptureMouse 时才更新，窗口拖动会失效
            io.AddMousePosEvent(x, y);

            if (g_dragging) {
                if (fabsf(x - (g_ballX + g_dragOffX)) > 10 ||
                    fabsf(y - (g_ballY + g_dragOffY)) > 10) {
                    g_moved = true;
                }
                g_ballX = x - g_dragOffX;
                g_ballY = y - g_dragOffY;
                if (g_ballX < 0) g_ballX = 0;
                if (g_ballY < 0) g_ballY = 0;
                if (g_ballX > g_w - kBallSize) g_ballX = g_w - kBallSize;
                if (g_ballY > g_h - kBallSize) g_ballY = g_h - kBallSize;
                return true;
            }
            break;

        case 1:  // UP
            if (g_dragging) {
                g_dragging = false;
                if (!g_moved) g_show = !g_show;   // 没拖动 = 点击
                return true;
            }
            io.AddMousePosEvent(x, y);
            io.AddMouseButtonEvent(0, false);
            break;

        case 3:  // CANCEL
            io.AddMouseButtonEvent(0, false);
            g_dragging = false;
            break;

        default:
            break;
    }

    return io.WantCaptureMouse;
}

bool WantsKeyboard() { return g_ready && ImGui::GetIO().WantTextInput; }

void OnImeText(const char* text) {
    if (!text || !g_ready) return;
    ImGui::GetIO().AddInputCharactersUTF8(text);
}

bool Ready() { return g_ready; }

void PushLog(const char* line) {
    if (line) PushUiLog(line);
}

} // namespace Ovl
