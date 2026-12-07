/**
 * MiniJson 是纯头文件实现（header-only）。
 * 这个 .cpp 只是让 Android.mk 的源文件列表有对应实体，
 * 并暴露一个版本串便于确认链接成功。
 */
#include "MiniJson.h"

namespace mjson {
const char* Version() { return "mini-json 1.0"; }
}