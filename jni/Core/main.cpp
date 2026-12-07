/**
 * Frida_IMGUI-mcp —— 第二层：附着 + GumJS + MCP
 *
 * 流程：
 *   1. JNI_OnLoad 立刻起线程
 *   2. 启动 GumJS 引擎（V8 线程）
 *   3. 启动 MCP 服务（0.0.0.0:8892）
 *   4. 拿 Context → 写 dex → DexClassLoader → 取 Bridge 类 → RegisterNatives
 *   5. 反射 getActivity → createAndAttach
 *   6. GL 回调计数
 *
 * 日志：logcat (FridaMCP) + /sdcard/Download/FridaMCP/layer2.log
 * 步骤号全局连续。
 */

#include <jni.h>
#include <unistd.h>
#include <dlfcn.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <stdint.h>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <atomic>
#include <pthread.h>
#include <GLES3/gl3.h>
#include <thread>
#include <chrono>

#include "Log.h"
#include "JsEngine.h"
#include "McpServer.h"
#include "Stealth.h"
#include "Overlay.h"
#include "AppIcon.h"

// ============================================================
// 配置
// ============================================================
// ============================================================
// 版本标记
// ============================================================
#ifndef FMCP_BUILD_STAMP
#define FMCP_BUILD_STAMP "dev"
#endif
#define FMCP_VERSION     "3.1-ai"
#define FMCP_FEATURES    "sdk/template/dryrun/trace/lazy-path"

namespace Cfg {
    static std::string bridge_class = "com.vo.overlay.OverlayBridge";
    static int         mcp_port     = 8892;
}

// ============================================================
// 状态
// ============================================================
static JavaVM* g_vm = nullptr;

static std::atomic<bool> g_attached{false};
static std::atomic<bool> g_gl_created{false};
static std::atomic<long> g_frame{0};
static std::atomic<int>  g_frameLogged{0};

static int s_surfaceW = 0, s_surfaceH = 0;

extern "C" const uint8_t dex_data_start[];
extern "C" const uint8_t dex_data_end[];

// ============================================================
// JNI 工具
// ============================================================
static void CheckAndLogExc(JNIEnv* env, const char* where) {
    if (!env->ExceptionCheck()) return;
    jthrowable exc = env->ExceptionOccurred();
    env->ExceptionClear();

    jclass c = env->GetObjectClass(exc);
    jmethodID mid = env->GetMethodID(c, "toString", "()Ljava/lang/String;");
    jstring js = (jstring) env->CallObjectMethod(exc, mid);
    if (js) {
        const char* s = env->GetStringUTFChars(js, nullptr);
        LOGE("%s -> JNI exception: %s", where, s ? s : "(null)");
        env->ReleaseStringUTFChars(js, s);
        env->DeleteLocalRef(js);
    } else {
        LOGE("%s -> JNI exception (no detail)", where);
    }
    env->DeleteLocalRef(c);
    env->DeleteLocalRef(exc);
}

static jobject GetAppContext(JNIEnv* env) {
    jclass atCls = env->FindClass("android/app/ActivityThread");
    if (!atCls) { CheckAndLogExc(env, "FindClass ActivityThread"); return nullptr; }

    jmethodID mid = env->GetStaticMethodID(atCls, "currentApplication", "()Landroid/app/Application;");
    if (!mid) { CheckAndLogExc(env, "GetStaticMethodID currentApplication"); return nullptr; }

    jobject app = env->CallStaticObjectMethod(atCls, mid);
    CheckAndLogExc(env, "currentApplication()");
    env->DeleteLocalRef(atCls);
    return app;
}

static std::string GetDirPath(JNIEnv* env, jobject context, const char* getter, const char* sig) {
    std::string result;
    jclass c = env->GetObjectClass(context);
    jmethodID mid = env->GetMethodID(c, getter, sig);
    if (!mid) {
        env->ExceptionClear();
        env->DeleteLocalRef(c);
        return result;
    }
    jobject fileObj = (sig[0] == '(')
            ? env->CallObjectMethod(context, mid, (jstring) nullptr)
            : env->CallObjectMethod(context, mid);
    if (sig[0] != '(') {
        // 上面那个分支写错了，正常不会走到
    }
    env->DeleteLocalRef(c);
    if (env->ExceptionCheck()) { CheckAndLogExc(env, getter); return result; }
    if (!fileObj) return result;

    jclass fileCls = env->GetObjectClass(fileObj);
    jmethodID absMid = env->GetMethodID(fileCls, "getAbsolutePath", "()Ljava/lang/String;");
    jstring pathStr = (jstring) env->CallObjectMethod(fileObj, absMid);
    if (pathStr) {
        const char* p = env->GetStringUTFChars(pathStr, nullptr);
        if (p) { result = p; env->ReleaseStringUTFChars(pathStr, p); }
        env->DeleteLocalRef(pathStr);
    }
    env->DeleteLocalRef(fileCls);
    env->DeleteLocalRef(fileObj);
    return result;
}


// ============================================================
// 键盘：调用 Java 层 Bridge.showKeyboard / hideKeyboard
// ============================================================
static jclass   g_bridgeCls = nullptr;

static void RequestKeyboard(bool show) {
    if (!g_vm || !g_bridgeCls) return;

    JNIEnv* env = nullptr;
    JavaVMAttachArgs args;
    args.version = JNI_VERSION_1_6;
    args.name = (char*) "kb";
    args.group = nullptr;
    if (g_vm->GetEnv((void**) &env, JNI_VERSION_1_6) == JNI_EDETACHED) {
        if (g_vm->AttachCurrentThreadAsDaemon(&env, &args) != JNI_OK) return;
    }
    if (!env) return;

    const char* name = show ? "showKeyboard" : "hideKeyboard";
    const char* sig  = show ? "(Ljava/lang/String;)V" : "()V";

    jmethodID m = env->GetStaticMethodID(g_bridgeCls, name, sig);
    if (!m) { env->ExceptionClear(); return; }

    if (show) {
        jstring empty = env->NewStringUTF("");
        env->CallStaticVoidMethod(g_bridgeCls, m, empty);
        env->DeleteLocalRef(empty);
    } else {
        env->CallStaticVoidMethod(g_bridgeCls, m);
    }
    if (env->ExceptionCheck()) env->ExceptionClear();
}


// ============================================================
// 剪贴板：读系统剪贴板文本
// 注意：Android 10+ 只允许前台应用读取，App 不在前台时返回空
// ============================================================
std::string GetClipboardText() {
    std::string result;
    if (!g_vm) return result;

    JNIEnv* env = nullptr;
    bool attached = false;
    if (g_vm->GetEnv((void**) &env, JNI_VERSION_1_6) == JNI_EDETACHED) {
        if (g_vm->AttachCurrentThreadAsDaemon(&env, nullptr) != JNI_OK) return result;
        attached = true;
    }
    if (!env) return result;

    if (env->PushLocalFrame(48) != 0) {
        if (attached) g_vm->DetachCurrentThread();
        return result;
    }

    do {
        jclass atCls = env->FindClass("android/app/ActivityThread");
        if (!atCls) break;

        jmethodID curApp = env->GetStaticMethodID(atCls, "currentApplication",
                                                  "()Landroid/app/Application;");
        if (!curApp) break;

        jobject app = env->CallStaticObjectMethod(atCls, curApp);
        if (!app) break;

        jclass ctxCls = env->GetObjectClass(app);
        jmethodID getSvc = env->GetMethodID(ctxCls, "getSystemService",
                                            "(Ljava/lang/String;)Ljava/lang/Object;");
        if (!getSvc) break;

        jstring svcName = env->NewStringUTF("clipboard");
        jobject cm = env->CallObjectMethod(app, getSvc, svcName);
        if (!cm) break;

        jclass cmCls = env->GetObjectClass(cm);
        jmethodID getClip = env->GetMethodID(cmCls, "getPrimaryClip",
                                             "()Landroid/content/ClipData;");
        if (!getClip) break;

        jobject clip = env->CallObjectMethod(cm, getClip);
        if (!clip) break;

        jclass clipCls = env->GetObjectClass(clip);
        jmethodID getCount = env->GetMethodID(clipCls, "getItemCount", "()I");
        jmethodID getItem  = env->GetMethodID(clipCls, "getItemAt",
                                              "(I)Landroid/content/ClipData$Item;");
        if (!getCount || !getItem) break;

        if (env->CallIntMethod(clip, getCount) <= 0) break;

        jobject item = env->CallObjectMethod(clip, getItem, 0);
        if (!item) break;

        jclass itemCls = env->GetObjectClass(item);
        jmethodID getText = env->GetMethodID(itemCls, "getText", "()Ljava/lang/CharSequence;");
        if (!getText) break;

        jobject cs = env->CallObjectMethod(item, getText);
        if (!cs) break;

        jclass csCls = env->GetObjectClass(cs);
        jmethodID toStr = env->GetMethodID(csCls, "toString", "()Ljava/lang/String;");
        if (!toStr) break;

        jstring text = (jstring) env->CallObjectMethod(cs, toStr);
        if (!text) break;

        const char* utf = env->GetStringUTFChars(text, nullptr);
        if (utf) {
            result = utf;
            env->ReleaseStringUTFChars(text, utf);
        }
    } while (false);

    if (env->ExceptionCheck()) {
        LOGW("剪贴板读取异常（App 不在前台时常见）");
        env->ExceptionClear();
    }
    env->PopLocalFrame(nullptr);
    if (attached) g_vm->DetachCurrentThread();
    return result;
}



// ============================================================
// 剪贴板：写入文本
// ============================================================
bool SetClipboardText(const std::string& text) {
    if (!g_vm) return false;

    JNIEnv* env = nullptr;
    bool attached = false;
    if (g_vm->GetEnv((void**) &env, JNI_VERSION_1_6) == JNI_EDETACHED) {
        if (g_vm->AttachCurrentThreadAsDaemon(&env, nullptr) != JNI_OK) return false;
        attached = true;
    }
    if (!env) return false;

    bool ok = false;
    if (env->PushLocalFrame(32) == 0) {
        do {
            jclass atCls = env->FindClass("android/app/ActivityThread");
            if (!atCls) break;
            jmethodID curApp = env->GetStaticMethodID(atCls, "currentApplication",
                                                      "()Landroid/app/Application;");
            if (!curApp) break;
            jobject app = env->CallStaticObjectMethod(atCls, curApp);
            if (!app) break;

            jclass ctxCls = env->GetObjectClass(app);
            jmethodID getSvc = env->GetMethodID(ctxCls, "getSystemService",
                                                "(Ljava/lang/String;)Ljava/lang/Object;");
            if (!getSvc) break;
            jstring svcName = env->NewStringUTF("clipboard");
            jobject cm = env->CallObjectMethod(app, getSvc, svcName);
            if (!cm) break;

            jclass cmCls = env->GetObjectClass(cm);
            jmethodID setClip = env->GetMethodID(cmCls, "setPrimaryClip",
                                                 "(Landroid/content/ClipData;)V");
            if (!setClip) break;

            jclass clipCls = env->FindClass("android/content/ClipData");
            jmethodID newPlain = env->GetStaticMethodID(clipCls, "newPlainText",
                    "(Ljava/lang/CharSequence;Ljava/lang/CharSequence;)Landroid/content/ClipData;");
            if (!newPlain) break;

            jstring label = env->NewStringUTF("FridaMCP");
            jstring content = env->NewStringUTF(text.c_str());
            jobject clip = env->CallStaticObjectMethod(clipCls, newPlain, label, content);
            if (clip) {
                env->CallVoidMethod(cm, setClip, clip);
                ok = !env->ExceptionCheck();
            }
        } while (false);

        if (env->ExceptionCheck()) { env->ExceptionClear(); ok = false; }
        env->PopLocalFrame(nullptr);
    }

    if (attached) g_vm->DetachCurrentThread();
    LOGI("剪贴板写入: %s (%zu 字节)", ok ? "成功" : "失败", text.size());
    return ok;
}

// ============================================================
// dex → ClassLoader
// ============================================================
static jobject LoadBridgeLoader(JNIEnv* env, const std::string& cacheDir) {
    const size_t dexSize = (size_t) (dex_data_end - dex_data_start);
    LOGI("embedded dex size = %zu bytes", dexSize);
    if (dexSize < 100) {
        LOGE("dex size too small，检查 classes.dex 是否打进 .incbin");
        return nullptr;
    }
    if (memcmp(dex_data_start, "dex\n", 4) != 0) {
        LOGE("dex magic mismatch，dex 内容损坏");
        return nullptr;
    }
    LOGOK("dex magic OK");

    std::string dexPath = cacheDir + "/fmcp_bridge.dex";
    std::string optDir  = cacheDir + "/fmcp_opt";
    unlink(dexPath.c_str());
    mkdir(optDir.c_str(), 0777);

    FILE* fp = fopen(dexPath.c_str(), "wb");
    if (!fp) { LOGE("open %s failed", dexPath.c_str()); return nullptr; }
    size_t w = fwrite(dex_data_start, 1, dexSize, fp);
    fclose(fp);
    if (w != dexSize) { LOGE("write dex failed (%zu/%zu)", w, dexSize); return nullptr; }
    chmod(dexPath.c_str(), 0444);
    LOGOK("dex written -> %s", dexPath.c_str());

    jobject parentLoader = nullptr;
    jobject ctx = GetAppContext(env);
    if (ctx) {
        jclass ctxCls = env->GetObjectClass(ctx);
        jmethodID getCl = env->GetMethodID(ctxCls, "getClassLoader", "()Ljava/lang/ClassLoader;");
        parentLoader = env->CallObjectMethod(ctx, getCl);
        CheckAndLogExc(env, "getClassLoader");
        env->DeleteLocalRef(ctxCls);
        env->DeleteLocalRef(ctx);
    }
    if (!parentLoader) {
        LOGW("app classloader unavailable, fallback to current thread");
        jclass thCls = env->FindClass("java/lang/Thread");
        jmethodID cur = env->GetStaticMethodID(thCls, "currentThread", "()Ljava/lang/Thread;");
        jobject th = env->CallStaticObjectMethod(thCls, cur);
        jmethodID gcl = env->GetMethodID(thCls, "getContextClassLoader", "()Ljava/lang/ClassLoader;");
        parentLoader = env->CallObjectMethod(th, gcl);
        env->DeleteLocalRef(th);
        env->DeleteLocalRef(thCls);
    }
    if (!parentLoader) { LOGE("no parent ClassLoader"); return nullptr; }
    LOGOK("parent ClassLoader acquired");

    jclass dclCls = env->FindClass("dalvik/system/DexClassLoader");
    if (!dclCls) { CheckAndLogExc(env, "FindClass DexClassLoader"); return nullptr; }

    jmethodID ctor = env->GetMethodID(dclCls, "<init>",
            "(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;Ljava/lang/ClassLoader;)V");
    if (!ctor) { CheckAndLogExc(env, "DexClassLoader ctor"); return nullptr; }

    jstring jDex = env->NewStringUTF(dexPath.c_str());
    jstring jOpt = env->NewStringUTF(optDir.c_str());
    jobject loader = env->NewObject(dclCls, ctor, jDex, jOpt, (jstring) nullptr, parentLoader);
    CheckAndLogExc(env, "new DexClassLoader");

    env->DeleteLocalRef(jDex);
    env->DeleteLocalRef(jOpt);
    env->DeleteLocalRef(dclCls);

    if (!loader) { LOGE("DexClassLoader is null"); return nullptr; }
    LOGOK("DexClassLoader created");
    return loader;
}

static jclass LoadBridgeClass(JNIEnv* env, jobject loader, const std::string& className) {
    jclass loaderCls = env->GetObjectClass(loader);
    jmethodID loadClass = env->GetMethodID(loaderCls, "loadClass", "(Ljava/lang/String;)Ljava/lang/Class;");
    jstring jName = env->NewStringUTF(className.c_str());
    jclass cls = (jclass) env->CallObjectMethod(loader, loadClass, jName);
    env->DeleteLocalRef(jName);
    env->DeleteLocalRef(loaderCls);

    if (env->ExceptionCheck()) { CheckAndLogExc(env, "loadClass"); return nullptr; }
    if (!cls) { LOGE("class %s not found", className.c_str()); return nullptr; }
    LOGOK("bridge class loaded: %s", className.c_str());
    return cls;
}


// ============================================================
// 目标探测：决定悬浮球图标
// 找 libil2cpp.so / libUE4.so 判断类型
// ============================================================
static void ProbeTarget() {
    // Unity 的 libil2cpp.so 常常被 anti-tamper 改成匿名映射，
    // /proc/self/maps 里看不到文件名，所以不能只靠 maps 判断。
    //
    // 三级判断：
    //   1. dlopen + dlsym 找 il2cpp 导出符号（最可靠）
    //   2. maps 里找库名（普通 Unity / UE）
    //   3. 找 global-metadata.dat（Unity 特征文件）

    // ---- 1) il2cpp 导出符号 ----
    {
        void* h = dlopen("libil2cpp.so", RTLD_NOW | RTLD_NOLOAD);
        if (!h) h = dlopen("libil2cpp.so", RTLD_NOW);
        if (h) {
            void* sym = dlsym(h, "il2cpp_domain_get");
            if (!sym) sym = dlsym(h, "il2cpp_init");
            if (!sym) sym = dlsym(h, "il2cpp_class_from_name");
            if (sym) {
                Dl_info di;
                const char* path = "libil2cpp.so";
                if (dladdr(sym, &di) && di.dli_fname) path = di.dli_fname;
                Ovl::SetTargetUnity(path);
                LOGOK("目标识别: Unity IL2CPP（符号 %p）", sym);
                return;
            }
        }
    }

    // ---- 2) maps 扫描 ----
    {
        FILE* fp = fopen("/proc/self/maps", "r");
        if (fp) {
            bool hasIl2Cpp = false, hasUE = false, hasMono = false;
            bool hasMetadata = false;
            char line[512];
            while (fgets(line, sizeof(line), fp)) {
                if (!hasIl2Cpp && strstr(line, "libil2cpp.so")) hasIl2Cpp = true;
                else if (!hasUE && (strstr(line, "libUE4.so") || strstr(line, "libUnreal.so"))) hasUE = true;
                else if (!hasMono && (strstr(line, "libmonobdwgc-2.0.so") || strstr(line, "libmonosgen"))) hasMono = true;
                if (!hasMetadata && strstr(line, "global-metadata.dat")) hasMetadata = true;
            }
            fclose(fp);

            if (hasIl2Cpp) { Ovl::SetTargetUnity("libil2cpp.so"); LOGOK("目标识别: Unity IL2CPP（maps）"); return; }
            if (hasUE)     { Ovl::SetTargetNative("libUE4.so");    LOGOK("目标识别: Unreal Engine"); return; }
            if (hasMono)   { Ovl::SetTargetNative("libmono");       LOGOK("目标识别: Unity Mono"); return; }

            // ---- 3) 元数据文件特征 ----
            if (hasMetadata) {
                // 有 global-metadata.dat 但没找到 so —— 大概率是 Unity 匿名映射
                Ovl::SetTargetUnity("il2cpp (匿名映射)");
                LOGOK("目标识别: Unity IL2CPP（metadata 特征）");
                return;
            }
        }
    }

    Ovl::SetTargetNative("native app");
    LOGI("目标识别: 原生 App");
}

// ============================================================
// native 实现
// ============================================================
static void native_on_surface_created(JNIEnv*, jclass) {
    g_gl_created = true;
    LOGOK("GL onSurfaceCreated —— GL 线程已启动");
    Ovl::Init();
    LOGOK("UI 已初始化");
}

static void native_on_surface_changed(JNIEnv*, jclass, jint w, jint h) {
    s_surfaceW = w; s_surfaceH = h;
    LOGOK("GL onSurfaceChanged  %dx%d", w, h);
    Ovl::OnResize(w, h);
    glViewport(0, 0, w, h);
}

static void native_on_draw_frame(JNIEnv*, jclass) {
    long f = g_frame.fetch_add(1) + 1;

    static const long kMarks[] = {1, 10, 60, 300, 600, 1800, 3600};
    const int nMark = (int) (sizeof(kMarks) / sizeof(kMarks[0]));
    int done = g_frameLogged.load();
    if (done < nMark && f == kMarks[done]) {
        g_frameLogged.store(done + 1);
        if (f == 1) {
            LOGOK("========== 首帧已渲染 ==========");
            LOGOK("dex 加载 / JNI 注册 / Activity 挂载 / GL 回调 全部打通");
        } else {
            LOGI("帧里程碑 %ld 帧", f);
        }
    }

    // 清屏（透明）
    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    Ovl::OnFrame();
}

static void RequestKeyboard(bool show);   // 前置声明

static jboolean native_on_touch(JNIEnv*, jclass, jint action, jfloat x, jfloat y) {
    bool eaten = Ovl::OnTouch(action, x, y);

    // 输入框获得焦点时自动弹键盘，失焦时收起
    static bool s_kbShown = false;
    if (action == 1 || action == 3) {   // UP / CANCEL
        bool want = Ovl::WantsKeyboard();
        if (want != s_kbShown) {
            s_kbShown = want;
            RequestKeyboard(want);
        }
    }
    return eaten ? JNI_TRUE : JNI_FALSE;
}


static void native_on_ime_text(JNIEnv* env, jclass, jstring text) {
    if (!text) return;
    const char* s = env->GetStringUTFChars(text, nullptr);
    if (s) {
        Ovl::OnImeText(s);
        env->ReleaseStringUTFChars(text, s);
    }
}

// ============================================================
// 注册
// ============================================================
static bool RegisterNatives(JNIEnv* env, jclass cls) {
    JNINativeMethod methods[] = {
            {"nativeSurfaceCreated", "()V",                    (void*) native_on_surface_created},
            {"nativeSurfaceChanged", "(II)V",                  (void*) native_on_surface_changed},
            {"nativeDrawFrame",      "()V",                    (void*) native_on_draw_frame},
            {"nativeTouch",          "(IFF)Z",                 (void*) native_on_touch},
            {"nativeImeText",        "(Ljava/lang/String;)V",  (void*) native_on_ime_text},
    };
    int rc = env->RegisterNatives(cls, methods, (jint) (sizeof(methods) / sizeof(methods[0])));
    CheckAndLogExc(env, "RegisterNatives");
    if (rc != JNI_OK) { LOGE("RegisterNatives rc=%d", rc); return false; }
    LOGOK("RegisterNatives: 5 methods bound");
    return true;
}

// ============================================================
// 主流程
// ============================================================
static void* InitThread(void*) {
    JNIEnv* env = nullptr;
    if (!g_vm) { LOGE("g_vm null"); return nullptr; }

    JavaVMAttachArgs args;
    args.version = JNI_VERSION_1_6;
    args.name = (char*) "fmcp-init";
    args.group = nullptr;
    if (g_vm->AttachCurrentThreadAsDaemon(&env, &args) != JNI_OK || !env) {
        LOGE("AttachCurrentThreadAsDaemon failed");
        return nullptr;
    }
    LOGI("init thread attached (tid=%d)", (int) gettid());

    // ---------- 反检测（必须在 GumJS 之前）----------
    LOGI("---- 应用反检测 ----");
    Stealth::ApplyAll();
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        LOGI("隐藏状态: maps=%d elf=%d",
             (int) Stealth::MapsHidden(), (int) Stealth::ElfHidden());
    }

    // ---------- GumJS ----------
    LOGI("---- 启动 GumJS 引擎 ----");
    JsEngine::Init();
    for (int i = 0; i < 50; ++i) {
        if (JsEngine::IsReady()) break;
        usleep(100 * 1000);
    }
    if (JsEngine::IsReady()) {
        LOGOK("GumJS 就绪");
    } else {
        LOGE("GumJS 5 秒内未就绪，脚本执行将不可用");
    }

    // 自检：跑一段脚本
    if (JsEngine::IsReady()) {
        JsEngine::Result self = JsEngine::Execute(
                "console.log('JsEngine self-test OK, frida=' + Frida.version);\n"
                "console.log('arch=' + Process.arch + ' ptr=' + Process.pointerSize);\n"
                "console.log('module=' + Process.getModuleByName('libc.so').base);\n",
                "self_test", 1500, false);
        if (self.ok && !self.output.empty()) {
            LOGOK("自检输出:\n%s", self.output.c_str());
        } else {
            LOGE("自检失败: %s", self.error.c_str());
        }
    }

    // ---------- MCP ----------
    LOGI("---- 启动 MCP ----");
    if (McpServer::Start(Cfg::mcp_port)) {
        LOGOK("MCP 就绪: http://127.0.0.1:%d/mcp", Cfg::mcp_port);
    } else {
        LOGE("MCP 启动失败（端口 %d 被占用？）", Cfg::mcp_port);
    }

    // ---------- Java 层 ----------
    LOGI("---- 挂载 Java 层 ----");
    jobject ctx = nullptr;
    for (int i = 0; i < 20; ++i) {
        ctx = GetAppContext(env);
        if (ctx) break;
        LOGI("waiting for Application context... (%d/20)", i + 1);
        sleep(1);
    }
    if (!ctx) {
        LOGE("拿不到 Application —— 注入太早或不是普通 App 进程");
        goto done;
    }
    LOGOK("Application context acquired");

    {
        std::string cacheDir = GetDirPath(env, ctx, "getCacheDir", "()Ljava/io/File;");
        if (cacheDir.empty()) {
            LOGE("getCacheDir 返回空");
            env->DeleteLocalRef(ctx);
            goto done;
        }
        LOGOK("cacheDir = %s", cacheDir.c_str());

        jobject loader = LoadBridgeLoader(env, cacheDir);
        if (!loader) {
            LOGE("ClassLoader 构建失败");
            env->DeleteLocalRef(ctx);
            goto done;
        }

        jclass bridgeCls = LoadBridgeClass(env, loader, Cfg::bridge_class);
        if (bridgeCls) g_bridgeCls = (jclass) env->NewGlobalRef(bridgeCls);
        if (!bridgeCls) {
            LOGE("Bridge 类加载失败 —— 检查 bridge_class 配置");
            env->DeleteLocalRef(loader);
            env->DeleteLocalRef(ctx);
            goto done;
        }

        if (!RegisterNatives(env, bridgeCls)) {
            LOGE("RegisterNatives 失败");
            env->DeleteLocalRef(bridgeCls);
            env->DeleteLocalRef(loader);
            env->DeleteLocalRef(ctx);
            goto done;
        }

        // 新接口：没有 getActivity / createAndAttach，
        // 只有 bootstrap() —— native 反复调用，Java 侧自行完成挂载
        jmethodID bootstrap = env->GetStaticMethodID(bridgeCls, "bootstrap", "()Z");
        if (!bootstrap) {
            CheckAndLogExc(env, "GetStaticMethodID bootstrap");
            LOGE("找不到 bootstrap()");
            env->DeleteLocalRef(bridgeCls);
            env->DeleteLocalRef(loader);
            env->DeleteLocalRef(ctx);
            goto done;
        }

        bool attached = false;
        for (int i = 0; i < 40; ++i) {
            jboolean ok = env->CallStaticBooleanMethod(bridgeCls, bootstrap);
            if (env->ExceptionCheck()) CheckAndLogExc(env, "bootstrap()");
            if (ok) { attached = true; break; }
            if (i % 10 == 0) LOGI("bootstrap 等待中 (%d/40)", i + 1);
            usleep(500 * 1000);
        }

        if (attached) {
            LOGOK("OverlayBridge 已挂载");
            g_attached = true;
        } else {
            LOGE("bootstrap 20 秒内未成功 —— Activity 可能还没就绪");
        }

        env->DeleteLocalRef(bridgeCls);
        env->DeleteLocalRef(loader);
        env->DeleteLocalRef(ctx);
    }

    for (int i = 0; i < 10; ++i) {
        if (g_gl_created.load()) break;
        sleep(1);
    }
    // 探测目标类型（决定悬浮球图标）
    ProbeTarget();

    if (g_gl_created.load()) {
        LOGOK("========== 全部就绪 ==========");
        LOGOK("MCP 已开在 127.0.0.1:%d/mcp，可以用 AI 连上来跑脚本了", Cfg::mcp_port);
    } else {
        LOGW("15 秒内没有 onSurfaceCreated —— GL 未起来，但 MCP 仍可用");
    }

done:
    g_vm->DetachCurrentThread();
    return nullptr;
}

// ============================================================
// 入口
// ============================================================
extern "C" JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM* vm, void*) {
    g_vm = vm;
    AppIcon::SetJavaVM(vm);
    Log::Init("layer2.log");
    LOGI("======== JNI_OnLoad ========");
    LOGOK("版本 %s  build=%s", FMCP_VERSION, FMCP_BUILD_STAMP);
    LOGI("功能: %s", FMCP_FEATURES);
    LOGI("pid=%d uid=%d", (int) getpid(), (int) getuid());
    LOGI("bridge_class=%s mcp_port=%d", Cfg::bridge_class.c_str(), Cfg::mcp_port);

    Dl_info di;
    if (dladdr((void*) JNI_OnLoad, &di) && di.dli_fname) {
        LOGI("self path = %s", di.dli_fname);
    }

    pthread_t tid;
    if (pthread_create(&tid, nullptr, InitThread, nullptr) != 0) {
        LOGE("pthread_create failed");
        return JNI_ERR;
    }
    LOGOK("init thread spawned");
    return JNI_VERSION_1_6;
}