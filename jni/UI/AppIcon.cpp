#include "AppIcon.h"

#include <jni.h>
#include <android/bitmap.h>
#include <GLES3/gl3.h>

#include "Log.h"

namespace AppIcon {

namespace {

JavaVM* g_vm = nullptr;
unsigned int g_tex = 0;
bool g_tried = false;

struct EnvScope {
    JNIEnv* env = nullptr;
    bool attached = false;

    EnvScope() {
        if (!g_vm) return;
        jint r = g_vm->GetEnv((void**) &env, JNI_VERSION_1_6);
        if (r == JNI_EDETACHED) {
            JavaVMAttachArgs args;
            args.version = JNI_VERSION_1_6;
            args.name = (char*) "icon-loader";
            args.group = nullptr;
            if (g_vm->AttachCurrentThreadAsDaemon(&env, &args) == JNI_OK) {
                attached = true;
            } else {
                env = nullptr;
            }
        }
    }

    ~EnvScope() {
        if (attached && g_vm) g_vm->DetachCurrentThread();
    }

    bool ok() const { return env != nullptr; }
};

jobject GetAppContext(JNIEnv* env) {
    jclass atCls = env->FindClass("android/app/ActivityThread");
    if (!atCls) { env->ExceptionClear(); return nullptr; }

    jmethodID mid = env->GetStaticMethodID(atCls, "currentApplication",
                                           "()Landroid/app/Application;");
    if (!mid) { env->ExceptionClear(); env->DeleteLocalRef(atCls); return nullptr; }

    jobject app = env->CallStaticObjectMethod(atCls, mid);
    if (env->ExceptionCheck()) { env->ExceptionClear(); app = nullptr; }

    env->DeleteLocalRef(atCls);
    return app;
}

unsigned int BuildTexture(JNIEnv* env) {
    jobject ctx = GetAppContext(env);
    if (!ctx) { LOGW("AppIcon: 拿不到 Application"); return 0; }

    jclass ctxCls = env->GetObjectClass(ctx);
    jmethodID getPkgName = env->GetMethodID(ctxCls, "getPackageName", "()Ljava/lang/String;");
    jmethodID getPkgMgr  = env->GetMethodID(ctxCls, "getPackageManager",
                                           "()Landroid/content/pm/PackageManager;");
    if (!getPkgName || !getPkgMgr) {
        env->ExceptionClear();
        env->DeleteLocalRef(ctxCls);
        env->DeleteLocalRef(ctx);
        return 0;
    }

    jstring pkgName = (jstring) env->CallObjectMethod(ctx, getPkgName);
    jobject pm = env->CallObjectMethod(ctx, getPkgMgr);
    env->DeleteLocalRef(ctxCls);

    if (env->ExceptionCheck() || !pkgName || !pm) {
        env->ExceptionClear();
        if (pkgName) env->DeleteLocalRef(pkgName);
        if (pm) env->DeleteLocalRef(pm);
        env->DeleteLocalRef(ctx);
        return 0;
    }

    jclass pmCls = env->FindClass("android/content/pm/PackageManager");
    if (!pmCls) {
        env->ExceptionClear();
        env->DeleteLocalRef(pkgName);
        env->DeleteLocalRef(pm);
        env->DeleteLocalRef(ctx);
        return 0;
    }

    jmethodID getIcon = env->GetMethodID(pmCls, "getApplicationIcon",
            "(Ljava/lang/String;)Landroid/graphics/drawable/Drawable;");
    if (!getIcon) {
        env->ExceptionClear();
        env->DeleteLocalRef(pmCls);
        env->DeleteLocalRef(pkgName);
        env->DeleteLocalRef(pm);
        env->DeleteLocalRef(ctx);
        return 0;
    }

    jobject drawable = env->CallObjectMethod(pm, getIcon, pkgName);
    const char* pkgChars = env->GetStringUTFChars(pkgName, nullptr);
    LOGI("AppIcon: package = %s", pkgChars ? pkgChars : "?");
    if (pkgChars) env->ReleaseStringUTFChars(pkgName, pkgChars);

    env->DeleteLocalRef(pmCls);
    env->DeleteLocalRef(pkgName);
    env->DeleteLocalRef(pm);
    env->DeleteLocalRef(ctx);

    if (env->ExceptionCheck() || !drawable) {
        env->ExceptionClear();
        if (drawable) env->DeleteLocalRef(drawable);
        LOGW("AppIcon: getApplicationIcon 失败");
        return 0;
    }

    jclass drwCls = env->FindClass("android/graphics/drawable/Drawable");
    if (!drwCls) {
        env->ExceptionClear();
        env->DeleteLocalRef(drawable);
        return 0;
    }

    // 尺寸
    jint iconW = 160, iconH = 160;
    jmethodID gIW = env->GetMethodID(drwCls, "getIntrinsicWidth", "()I");
    jmethodID gIH = env->GetMethodID(drwCls, "getIntrinsicHeight", "()I");
    if (gIW && gIH) {
        jint w = env->CallIntMethod(drawable, gIW);
        jint h = env->CallIntMethod(drawable, gIH);
        if (w > 0 && h > 0) { iconW = w; iconH = h; }
    }
    if (iconW > 256) iconW = 256;
    if (iconH > 256) iconH = 256;
    if (iconW <= 0) iconW = 160;
    if (iconH <= 0) iconH = 160;

    // Bitmap
    jclass cfgCls = env->FindClass("android/graphics/Bitmap$Config");
    jfieldID argb = env->GetStaticFieldID(cfgCls, "ARGB_8888",
                                          "Landroid/graphics/Bitmap$Config;");
    jobject cfg = env->GetStaticObjectField(cfgCls, argb);
    env->DeleteLocalRef(cfgCls);

    jclass bmpCls = env->FindClass("android/graphics/Bitmap");
    jmethodID createBmp = env->GetStaticMethodID(bmpCls, "createBitmap",
            "(IILandroid/graphics/Bitmap$Config;)Landroid/graphics/Bitmap;");
    jobject bmp = env->CallStaticObjectMethod(bmpCls, createBmp, iconW, iconH, cfg);
    env->DeleteLocalRef(cfg);

    if (env->ExceptionCheck() || !bmp) {
        env->ExceptionClear();
        env->DeleteLocalRef(drwCls);
        env->DeleteLocalRef(drawable);
        env->DeleteLocalRef(bmpCls);
        if (bmp) env->DeleteLocalRef(bmp);
        LOGW("AppIcon: createBitmap 失败");
        return 0;
    }

    // Canvas 绘制
    jclass cvsCls = env->FindClass("android/graphics/Canvas");
    jmethodID ctor = env->GetMethodID(cvsCls, "<init>", "(Landroid/graphics/Bitmap;)V");
    jobject cvs = env->NewObject(cvsCls, ctor, bmp);
    env->DeleteLocalRef(cvsCls);

    if (env->ExceptionCheck() || !cvs) {
        env->ExceptionClear();
        env->DeleteLocalRef(bmpCls);
        env->DeleteLocalRef(bmp);
        env->DeleteLocalRef(drwCls);
        env->DeleteLocalRef(drawable);
        LOGW("AppIcon: Canvas 创建失败");
        return 0;
    }

    jmethodID setBounds = env->GetMethodID(drwCls, "setBounds", "(IIII)V");
    jmethodID drawM = env->GetMethodID(drwCls, "draw", "(Landroid/graphics/Canvas;)V");
    if (setBounds && drawM) {
        env->CallVoidMethod(drawable, setBounds, (jint) 0, (jint) 0, iconW, iconH);
        env->CallVoidMethod(drawable, drawM, cvs);
    }
    env->DeleteLocalRef(cvs);
    env->DeleteLocalRef(drwCls);
    env->DeleteLocalRef(drawable);

    if (env->ExceptionCheck()) {
        env->ExceptionClear();
        env->DeleteLocalRef(bmpCls);
        env->DeleteLocalRef(bmp);
        LOGW("AppIcon: draw 失败");
        return 0;
    }

    // → GL 纹理
    unsigned int tex = 0;
    AndroidBitmapInfo info;
    if (AndroidBitmap_getInfo(env, bmp, &info) >= 0) {
        void* pixels = nullptr;
        if (AndroidBitmap_lockPixels(env, bmp, &pixels) >= 0 && pixels) {
            glGenTextures(1, &tex);
            glBindTexture(GL_TEXTURE_2D, tex);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA,
                         (GLsizei) info.width, (GLsizei) info.height,
                         0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
            glBindTexture(GL_TEXTURE_2D, 0);

            AndroidBitmap_unlockPixels(env, bmp);

            LOGOK("AppIcon: 纹理已创建 %ux%u (id=%u)",
                  info.width, info.height, tex);
        }
    }

    env->DeleteLocalRef(bmpCls);
    env->DeleteLocalRef(bmp);
    env->ExceptionClear();

    return tex;
}

} // namespace

void SetJavaVM(void* vm) { g_vm = (JavaVM*) vm; }

unsigned int GetTexture() {
    if (g_tex != 0) return g_tex;
    if (g_tried) return 0;      // 失败过一次就不再重试，避免每帧卡顿
    g_tried = true;

    if (!g_vm) { LOGW("AppIcon: JavaVM 未设置"); return 0; }

    EnvScope scope;
    if (!scope.ok()) { LOGW("AppIcon: 无法获取 JNIEnv"); return 0; }

    g_tex = BuildTexture(scope.env);
    return g_tex;
}

void Release() {
    if (g_tex != 0) {
        GLuint t = (GLuint) g_tex;
        glDeleteTextures(1, &t);
        g_tex = 0;
    }
}

} // namespace AppIcon
