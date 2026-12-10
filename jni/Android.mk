LOCAL_PATH := $(call my-dir)

# ============================================================
# 预编译 Frida GumJS 静态库
# ============================================================
include $(CLEAR_VARS)
LOCAL_MODULE := frida-gumjs
LOCAL_SRC_FILES := third/Frida/$(TARGET_ARCH_ABI)/libfrida-gumjs.a
LOCAL_EXPORT_C_INCLUDES := $(LOCAL_PATH)/third/Frida/$(TARGET_ARCH_ABI)
include $(PREBUILT_STATIC_LIBRARY)

# ============================================================
# ImGui（第三方，独立静态库）
#
# 单独拆出来的原因：ImGui 是官方原样代码，里面有些无害的历史遗留
# （如 imgui_impl_android.cpp 的 g_LogTag 未使用）。
# 这里用 -w 压掉它们，同时自有代码保持 -Wall，警告照常暴露。
# ============================================================
include $(CLEAR_VARS)
LOCAL_MODULE        := imgui
LOCAL_CPP_EXTENSION := .cpp
LOCAL_CPPFLAGS      := -w -std=c++17 -fexceptions -fpermissive \
                       -ffunction-sections -fdata-sections -Oz
LOCAL_CFLAGS        := -w -Oz -ffunction-sections -fdata-sections -fvisibility=hidden
LOCAL_C_INCLUDES    := $(LOCAL_PATH)/third/ImGui \
                       $(LOCAL_PATH)/third/Frida/$(TARGET_ARCH_ABI)

# 排除 demo 与 android 后端（后者依赖 ANativeWindow，我们不用）
LOCAL_SRC_FILES := $(filter-out third/ImGui/imgui_demo.cpp third/ImGui/imgui_impl_android.cpp, \
    $(subst $(LOCAL_PATH)/,,$(wildcard $(LOCAL_PATH)/third/ImGui/*.cpp)))

include $(BUILD_STATIC_LIBRARY)

# ============================================================
# Frida_IMGUI-mcp —— 自有代码（附着 + GumJS + MCP + UI）
# ============================================================
include $(CLEAR_VARS)
LOCAL_MODULE    := Frida_IMGUI_mcp

LOCAL_CPP_EXTENSION := .cpp
LOCAL_CPPFLAGS  := -std=c++17 -fexceptions -fpermissive -Wall \
                   -ffunction-sections -fdata-sections -Oz \
                   -DFMCP_BUILD_STAMP=\"$(shell date +%Y%m%d-%H%M%S)\"
LOCAL_CFLAGS    := -Oz -ffunction-sections -fdata-sections -fvisibility=hidden
LOCAL_ASMFLAGS  := -I$(LOCAL_PATH)/assets

LOCAL_C_INCLUDES := \
    $(LOCAL_PATH) \
    $(LOCAL_PATH)/Core \
    $(LOCAL_PATH)/UI \
    $(LOCAL_PATH)/McpServer \
    $(LOCAL_PATH)/Engines/Il2CppDumper \
    $(LOCAL_PATH)/Engines/Il2CppDumper/xdl/include \
    $(LOCAL_PATH)/third/ImGui \
    $(LOCAL_PATH)/assets \
    $(LOCAL_PATH)/third/Frida/$(TARGET_ARCH_ABI)

LOCAL_SRC_FILES := \
    Core/main.cpp \
    Core/JsEngine.cpp \
    Core/Stealth.cpp \
    Core/Il2CppBridge.cpp \
    Core/TabsCompat.cpp \
    UI/Overlay.cpp \
    UI/AppIcon.cpp \
    UI/UiTask.cpp \
    UI/LogFmt.cpp \
    Core/Patcher.cpp \
    Engines/Il2CppDumper/Il2CppDumperEngine.cpp \
    Engines/Il2CppDumper/il2cpp_dump.cpp \
    Engines/Il2CppDumper/xdl/xdl.c \
    Engines/Il2CppDumper/xdl/xdl_iterate.c \
    Engines/Il2CppDumper/xdl/xdl_linker.c \
    Engines/Il2CppDumper/xdl/xdl_lzma.c \
    Engines/Il2CppDumper/xdl/xdl_util.c \
    McpServer/Log.cpp \
    McpServer/MiniJson.cpp \
    McpServer/McpHttp.cpp \
    McpServer/McpProto.cpp \
    McpServer/McpServer.cpp \
    assets/dex_data.S

LOCAL_STATIC_LIBRARIES := imgui frida-gumjs

LOCAL_LDLIBS := -llog -ldl -lGLESv3 -lEGL -landroid -ljnigraphics -lz -lm
LOCAL_LDFLAGS += -Wl,--gc-sections -Wl,--exclude-libs,ALL

include $(BUILD_SHARED_LIBRARY)
