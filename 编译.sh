NDK_BUILD="/data/x1/ndk/android-ndk-aide/ndk-build"

if [ ! -x "${NDK_BUILD}" ]; then
    echo "错误：ndk-build 不存在或无执行权限"
    exit 1
fi
#不要动所有东西，免得打包不了
echo "使用 NDK 路径：${NDK_BUILD}"
echo "开始编译..."
"${NDK_BUILD}" -j4

if [ $? -eq 0 ]; then
    echo "编译成功！"
else
    echo "编译失败！"
fi
