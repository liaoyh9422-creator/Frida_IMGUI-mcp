#pragma once
/**
 * 统一日志
 *
 * 格式：[时:分:秒][#步骤][级别][标签] 内容
 *
 * 特性：
 *   - 级别过滤（默认 INFO 以上，DBG 只在开调试时输出）
 *   - 同内容去重（连续重复折叠成 "xN"）
 *   - 超长内容折行缩进，避免一行上万字符
 *   - 可选 JSON 行模式（便于机器解析）
 */
#include <string>

namespace Log {

    enum Level {
        LVL_DBG = 0,
        LVL_INFO,
        LVL_OK,
        LVL_WARN,
        LVL_ERR,
    };

    /** 初始化日志文件 */
    void Init(const char* fileName);

    /** 设置最低输出级别（默认 LVL_INFO） */
    void SetMinLevel(Level lv);
    Level GetMinLevel();

    /** 带步骤号写一行 */
    void Write(Level lvl, const char* tag, const char* fmt, ...)
            __attribute__((format(printf, 3, 4)));

    /** 当前步骤号 */
    int LastSeq();

    /** 日志文件路径 */
    const std::string& FilePath();

    /** 写一条分隔线（便于阅读） */
    void Section(const char* title);

} // namespace Log

// 基础宏
#define LOGD(tag, fmt, ...)  ::Log::Write(::Log::LVL_DBG,  tag, fmt, ##__VA_ARGS__)
#define LOGI_T(tag, fmt, ...) ::Log::Write(::Log::LVL_INFO, tag, fmt, ##__VA_ARGS__)
#define LOGOK_T(tag, fmt, ...) ::Log::Write(::Log::LVL_OK,  tag, fmt, ##__VA_ARGS__)
#define LOGW_T(tag, fmt, ...) ::Log::Write(::Log::LVL_WARN, tag, fmt, ##__VA_ARGS__)
#define LOGE_T(tag, fmt, ...) ::Log::Write(::Log::LVL_ERR,  tag, fmt, ##__VA_ARGS__)

// 兼容旧调用
#define LOGI(fmt, ...)  ::Log::Write(::Log::LVL_INFO, "core", fmt, ##__VA_ARGS__)
#define LOGOK(fmt, ...) ::Log::Write(::Log::LVL_OK,   "core", fmt, ##__VA_ARGS__)
#define LOGW(fmt, ...)  ::Log::Write(::Log::LVL_WARN, "core", fmt, ##__VA_ARGS__)
#define LOGE(fmt, ...)  ::Log::Write(::Log::LVL_ERR,  "core", fmt, ##__VA_ARGS__)
