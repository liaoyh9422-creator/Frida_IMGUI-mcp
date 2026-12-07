#pragma once
/**
 * 日志格式化
 *
 * 把一行原始日志拆成「前缀 + 内容」，并按类型渲染：
 *   - 纯文本     : 原样 + 按宽度折行
 *   - JSON 对象  : 缩进美化，长内容可折叠
 *   - JSON 数组  : 缩进美化，超过 N 项折叠
 *
 * 折叠状态按「日志序号 + 内容哈希」持久化，滚动时不会跳。
 */
#include <string>
#include <vector>
#include <unordered_map>

struct ImVec4;

namespace LogFmt {

    /** 拆分结果 */
    struct Line {
        std::string level;   // LOG / WARN / ERROR / INFO / OK / ""（无前缀）
        std::string body;    // 去掉前缀后的内容
        bool        isJson = false;
        std::string pretty;  // 美化后的文本（isJson=true 时有效）
        int         itemCount = 0;   // JSON 顶层项数
    };

    /** 解析一行日志 */
    Line Parse(const std::string& raw);

    /**
     * 渲染一行
     * @param line     解析结果
     * @param logSeq   日志序号（用于折叠状态）
     * @param maxWidth 可用宽度
     * @return true 表示这行被折叠（调用方不需要再画）
     */
    void Render(const Line& line, int logSeq, float maxWidth);

    /** 清空折叠状态（清屏时调用） */
    void Reset();

    /** 按宽度切段（UTF-8 安全） */
    void WrapText(const std::string& text, float maxWidth,
                  std::vector<std::string>& out);

} // namespace LogFmt
