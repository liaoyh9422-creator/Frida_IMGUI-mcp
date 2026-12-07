#include "LogFmt.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <unordered_set>
#include <vector>

#include "imgui.h"
#include "MiniJson.h"

namespace LogFmt {

namespace {

// 展开状态：key = logSeq
// 默认折叠，用户点了「展开」才记录下来
std::unordered_set<int> g_expanded;

// 折叠阈值：顶层项数超过这个才折叠
constexpr int kFoldThreshold = 4;

// 单行最大显示字符（超过就折叠）
constexpr size_t kMaxInlineChars = 400;

/** 尝试把 body 解析成 JSON（对象或数组） */
bool TryParseJson(const std::string& body, std::string& pretty, int& count, bool& isArr) {
    // 快速排除：必须以 { 或 [ 开头
    size_t s = 0;
    while (s < body.size() && (body[s] == ' ' || body[s] == '\n' || body[s] == '\t')) ++s;
    if (s >= body.size()) return false;
    char c = body[s];

    // 常见包装：VALUE="..." / RESULT={...} / R={...}
    std::string payload = body;

    if (c != '{' && c != '[') {
        // 找第一个 { 或 [
        size_t ob = body.find('{');
        size_t br = body.find('[');
        size_t start = std::string::npos;
        if (ob != std::string::npos && br != std::string::npos) start = (ob < br) ? ob : br;
        else if (ob != std::string::npos) start = ob;
        else if (br != std::string::npos) start = br;
        if (start == std::string::npos) return false;

        // 找对应的结尾
        char open = body[start];
        char close = (open == '{') ? '}' : ']';
        int depth = 0;
        size_t end = std::string::npos;
        bool inStr = false;
        for (size_t i = start; i < body.size(); ++i) {
            char ch = body[i];
            if (inStr) {
                if (ch == '\\') { ++i; continue; }
                if (ch == '"') inStr = false;
                continue;
            }
            if (ch == '"') { inStr = true; continue; }
            if (ch == open) ++depth;
            else if (ch == close) {
                if (--depth == 0) { end = i; break; }
            }
        }
        if (end == std::string::npos) return false;
        payload = body.substr(start, end - start + 1);
    }

    std::string err;
    auto v = mjson::parse(payload, &err);
    if (!v || !err.empty()) return false;
    if (v->type != mjson::T::OBJ && v->type != mjson::T::ARR) return false;

    isArr = (v->type == mjson::T::ARR);
    count = isArr ? (int) v->arr.size() : (int) v->obj.size();

    pretty = v->dump(2);   // 2 空格缩进
    return true;
}

/** 从 body 里剥掉 VALUE= / RESULT= / R= 之类前缀 */
std::string StripKeyPrefix(const std::string& body) {
    static const char* keys[] = {"VALUE=", "RESULT=", "R=", "SDK=", "TRACE=", "OUT="};
    for (const char* k : keys) {
        size_t n = strlen(k);
        if (body.compare(0, n, k) == 0) {
            return body.substr(n);
        }
    }
    return body;
}

} // namespace

void Reset() { g_expanded.clear(); }

void WrapText(const std::string& text, float maxWidth, std::vector<std::string>& out) {
    out.clear();
    if (text.empty() || maxWidth <= 20.0f) { out.push_back(text); return; }

    size_t i = 0;
    const size_t n = text.size();

    while (i < n) {
        // 跳过换行符开头的空行
        if (text[i] == '\n') {
            out.push_back("");
            ++i;
            continue;
        }

        size_t start = i;
        float w = 0.0f;
        size_t lastSpace = std::string::npos;

        while (i < n && text[i] != '\n') {
            unsigned char c = (unsigned char) text[i];
            size_t len = 1;
            if ((c & 0x80) == 0)         len = 1;
            else if ((c & 0xE0) == 0xC0) len = 2;
            else if ((c & 0xF0) == 0xE0) len = 3;
            else if ((c & 0xF8) == 0xF0) len = 4;
            if (i + len > n) len = n - i;

            std::string ch = text.substr(i, len);
            float cw = ImGui::CalcTextSize(ch.c_str()).x;

            if (w + cw > maxWidth && i > start) break;

            w += cw;
            if (ch == " ") lastSpace = i;
            i += len;
        }

        if (i < n && text[i] != '\n' && lastSpace != std::string::npos && lastSpace > start) {
            out.push_back(text.substr(start, lastSpace - start));
            i = lastSpace + 1;
        } else {
            out.push_back(text.substr(start, i - start));
            if (i < n && text[i] == '\n') ++i;
        }

        if (out.size() > 200) {   // 防御：单行最多切 200 段
            out.push_back("...（内容过长，已截断）");
            break;
        }
    }

    if (out.empty()) out.push_back(text);
}

Line Parse(const std::string& raw) {
    Line ln;
    ln.body = raw;

    // 1) 拆前缀 [XXX]
    if (!raw.empty() && raw[0] == '[') {
        size_t e = raw.find(']');
        if (e != std::string::npos && e < 16) {
            ln.level = raw.substr(1, e - 1);
            ln.body = raw.substr(e + 1);
            // 去掉前导空格
            while (!ln.body.empty() && ln.body[0] == ' ') ln.body.erase(0, 1);
        }
    }

    // 2) 尝试 JSON
    std::string stripped = StripKeyPrefix(ln.body);
    std::string pretty;
    int count = 0;
    bool isArr = false;

    if (TryParseJson(stripped, pretty, count, isArr)) {
        ln.isJson = true;
        ln.pretty = pretty;
        ln.itemCount = count;
    }

    return ln;
}

void Render(const Line& ln, int logSeq, float maxWidth) {
    // ---- 级别配色 ----
    ImVec4 lvlCol(0.62f, 0.66f, 0.72f, 1.0f);
    const std::string& L = ln.level;
    if (L == "ERROR" || L == "ERR")     lvlCol = ImVec4(1.00f, 0.42f, 0.42f, 1.0f);
    else if (L == "WARN")                lvlCol = ImVec4(1.00f, 0.78f, 0.32f, 1.0f);
    else if (L == "OK")                  lvlCol = ImVec4(0.42f, 0.92f, 0.58f, 1.0f);
    else if (L == "LOG")                 lvlCol = ImVec4(0.70f, 0.84f, 0.96f, 1.0f);
    else if (L == "INFO")                lvlCol = ImVec4(0.72f, 0.76f, 0.82f, 1.0f);

    ImVec4 bodyCol(0.86f, 0.89f, 0.92f, 1.0f);

    ImGui::PushID(logSeq);

    // ---- 前缀标签 ----
    if (!L.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, lvlCol);
        ImGui::TextUnformatted("[");
        ImGui::SameLine(0, 0);
        ImGui::TextUnformatted(L.c_str());
        ImGui::SameLine(0, 0);
        ImGui::TextUnformatted("]");
        ImGui::PopStyleColor();
        ImGui::SameLine(0, 8);
    }

    // ---- 内容 ----
    if (!ln.isJson) {
        // 纯文本：折行
        std::vector<std::string> segs;
        WrapText(ln.body, maxWidth, segs);
        for (size_t i = 0; i < segs.size(); ++i) {
            if (i == 0) {
                ImGui::PushStyleColor(ImGuiCol_Text, bodyCol);
                ImGui::TextUnformatted(segs[i].c_str());
                ImGui::PopStyleColor();
            } else {
                ImGui::PushStyleColor(ImGuiCol_Text,
                                      ImVec4(bodyCol.x, bodyCol.y, bodyCol.z, 0.72f));
                ImGui::TextWrapped("     %s", segs[i].c_str());
                ImGui::PopStyleColor();
            }
        }
        ImGui::PopID();
        return;
    }

    // ---- JSON 对象/数组 ----
    const bool needFold =
            (ln.itemCount > kFoldThreshold) || (ln.pretty.size() > kMaxInlineChars);
    // 默认折叠：只有用户主动展开过的才显示内容
    const bool expanded = g_expanded.count(logSeq) > 0;

    if (needFold) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.55f, 0.75f, 0.95f, 1.0f));
        char btn[80];
        snprintf(btn, sizeof(btn), "%s %d 项", expanded ? "折叠" : "展开", ln.itemCount);
        if (ImGui::SmallButton(btn)) {
            if (expanded) g_expanded.erase(logSeq);
            else          g_expanded.insert(logSeq);
        }
        ImGui::PopStyleColor();

        // 折叠时给个一行预览，便于识别是哪条
        if (!expanded) {
            ImGui::SameLine();
            std::string preview = ln.pretty;
            // 压成单行
            for (auto& ch : preview) if (ch == '\n' || ch == '\r') ch = ' ';
            while (!preview.empty() && preview.back() == ' ') preview.pop_back();
            // 去多余空格
            std::string squeezed;
            bool sp = false;
            for (char ch : preview) {
                if (ch == ' ') { if (!sp) squeezed += ' '; sp = true; }
                else { squeezed += ch; sp = false; }
            }
            if (squeezed.size() > 40) squeezed = squeezed.substr(0, 40) + "...";
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.60f, 0.66f, 0.72f, 1.0f));
            ImGui::TextUnformatted(squeezed.c_str());
            ImGui::PopStyleColor();
        }
    }

    // 短内容（不需要折叠）直接展开；否则看用户是否点了展开
    if (!needFold || expanded) {
        // 展开：逐行渲染美化后的 JSON（等宽字体不保证，用 TextUnformatted 保留缩进）
        std::vector<std::string> segs;
        WrapText(ln.pretty, maxWidth, segs);
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.78f, 0.86f, 0.94f, 1.0f));
        for (size_t i = 0; i < segs.size(); ++i) {
            if (i == 0) ImGui::TextUnformatted(segs[i].c_str());
            else        ImGui::TextUnformatted(segs[i].c_str());
        }
        ImGui::PopStyleColor();
    }

    ImGui::PopID();
}

} // namespace LogFmt
