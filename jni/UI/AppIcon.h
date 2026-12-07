#pragma once
/**
 * App 图标纹理
 *
 * 通过 JNI 从 PackageManager 取当前 App 的图标，转成 GL 纹理。
 * 悬浮球用它做球体图案 —— 目标是哪个 App，球就是哪个 App 的图标。
 */

namespace AppIcon {

    /** 设置 JNI 环境（InitThread 里调用一次） */
    void SetJavaVM(void* vm);

    /** 取图标纹理。首次调用时创建，之后复用。返回 0 表示失败。 */
    unsigned int GetTexture();

    /** 释放纹理 */
    void Release();

}