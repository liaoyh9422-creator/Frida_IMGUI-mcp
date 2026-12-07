#pragma once
/**
 * 极简 JSON：只够 MCP 用。
 * 不引第三方（json.hpp 900KB），自己写 300 行够用。
 *
 * 支持：null / bool / number / string / array / object
 * 输出用 dump()，解析用 parse()。
 */
#include <string>
#include <vector>
#include <map>
#include <memory>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <sstream>

namespace mjson {

enum class T { NUL, BOOL, NUM, STR, ARR, OBJ };

class Value;
using ValuePtr = std::shared_ptr<Value>;

class Value {
public:
    T type = T::NUL;
    bool b = false;
    double n = 0;
    std::string s;
    std::vector<ValuePtr> arr;
    std::vector<std::pair<std::string, ValuePtr>> obj; // 保序

    // ---- 构造 ----
    static ValuePtr Null() { auto v = std::make_shared<Value>(); v->type = T::NUL; return v; }
    static ValuePtr Bool(bool x) { auto v = std::make_shared<Value>(); v->type = T::BOOL; v->b = x; return v; }
    static ValuePtr Num(double x) { auto v = std::make_shared<Value>(); v->type = T::NUM; v->n = x; return v; }
    static ValuePtr Str(const std::string& x) { auto v = std::make_shared<Value>(); v->type = T::STR; v->s = x; return v; }
    static ValuePtr Arr() { auto v = std::make_shared<Value>(); v->type = T::ARR; return v; }
    static ValuePtr Obj() { auto v = std::make_shared<Value>(); v->type = T::OBJ; return v; }

    // ---- 对象辅助 ----
    void set(const std::string& k, ValuePtr v) {
        for (auto& p : obj) if (p.first == k) { p.second = v; return; }
        obj.emplace_back(k, v);
    }
    void set(const std::string& k, const std::string& v) { set(k, Str(v)); }
    void set(const std::string& k, const char* v) { set(k, Str(v ? v : "")); }
    void set(const std::string& k, bool v) { set(k, Bool(v)); }
    void set(const std::string& k, double v) { set(k, Num(v)); }
    void set(const std::string& k, int v) { set(k, Num((double) v)); }
    void set(const std::string& k, long v) { set(k, Num((double) v)); }

    ValuePtr get(const std::string& k) const {
        for (auto& p : obj) if (p.first == k) return p.second;
        return nullptr;
    }
    bool has(const std::string& k) const { return get(k) != nullptr; }

    void push(ValuePtr v) { arr.push_back(v); }

    // ---- 取值 ----
    std::string asStr(const std::string& dflt = "") const { return type == T::STR ? s : dflt; }
    double asNum(double dflt = 0) const { return type == T::NUM ? n : dflt; }
    bool asBool(bool dflt = false) const { return type == T::BOOL ? b : dflt; }

    std::string strOf(const std::string& k, const std::string& dflt = "") const {
        auto v = get(k); return v ? v->asStr(dflt) : dflt;
    }
    double numOf(const std::string& k, double dflt = 0) const {
        auto v = get(k); return v ? v->asNum(dflt) : dflt;
    }
    bool boolOf(const std::string& k, bool dflt = false) const {
        auto v = get(k); return v ? v->asBool(dflt) : dflt;
    }

    // ---- 序列化 ----
    std::string dump(int indent = -1) const {
        std::string out;
        dumpTo(out, indent, 0);
        return out;
    }

private:
    static void escape(std::string& out, const std::string& s) {
        out += '"';
        for (unsigned char c : s) {
            switch (c) {
                case '"':  out += "\\\""; break;
                case '\\': out += "\\\\"; break;
                case '\b': out += "\\b";  break;
                case '\f': out += "\\f";  break;
                case '\n': out += "\\n";  break;
                case '\r': out += "\\r";  break;
                case '\t': out += "\\t";  break;
                default:
                    if (c < 0x20) {
                        char buf[8];
                        snprintf(buf, sizeof(buf), "\\u%04x", c);
                        out += buf;
                    } else {
                        out += (char) c;
                    }
            }
        }
        out += '"';
    }

    void dumpTo(std::string& out, int indent, int depth) const {
        auto nl = [&](int d) {
            if (indent >= 0) { out += '\n'; out.append((size_t)(indent * d), ' '); }
        };
        switch (type) {
            case T::NUL:  out += "null"; break;
            case T::BOOL: out += b ? "true" : "false"; break;
            case T::NUM: {
                double v = n;
                if (v == (double)(long long) v && fabs(v) < 1e15) {
                    char buf[32]; snprintf(buf, sizeof(buf), "%lld", (long long) v); out += buf;
                } else {
                    char buf[40]; snprintf(buf, sizeof(buf), "%.17g", v); out += buf;
                }
                break;
            }
            case T::STR: escape(out, s); break;
            case T::ARR: {
                out += '[';
                for (size_t i = 0; i < arr.size(); ++i) {
                    if (i) out += ',';
                    nl(depth + 1);
                    arr[i]->dumpTo(out, indent, depth + 1);
                }
                if (!arr.empty()) nl(depth);
                out += ']';
                break;
            }
            case T::OBJ: {
                out += '{';
                for (size_t i = 0; i < obj.size(); ++i) {
                    if (i) out += ',';
                    nl(depth + 1);
                    escape(out, obj[i].first);
                    out += ':';
                    if (indent >= 0) out += ' ';
                    obj[i].second->dumpTo(out, indent, depth + 1);
                }
                if (!obj.empty()) nl(depth);
                out += '}';
                break;
            }
        }
    }
};

// ---------------- 解析 ----------------
class Parser {
public:
    explicit Parser(const std::string& src) : p(src.c_str()), end(src.c_str() + src.size()) {}

    ValuePtr parse() {
        skipWs();
        ValuePtr v = parseValue();
        return v;
    }
    const std::string& error() const { return err; }
    bool ok() const { return err.empty(); }

private:
    const char* p;
    const char* end;
    std::string err;

    void skipWs() {
        while (p < end && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')) ++p;
    }

    bool fail(const char* msg) { if (err.empty()) err = msg; return false; }

    ValuePtr parseValue() {
        skipWs();
        if (p >= end) { fail("unexpected end"); return Value::Null(); }
        switch (*p) {
            case 'n': if (match("null")) return Value::Null(); break;
            case 't': if (match("true")) return Value::Bool(true); break;
            case 'f': if (match("false")) return Value::Bool(false); break;
            case '"': return parseString();
            case '[': return parseArray();
            case '{': return parseObject();
            default:
                if (*p == '-' || (*p >= '0' && *p <= '9')) return parseNumber();
        }
        fail("unexpected token");
        return Value::Null();
    }

    bool match(const char* lit) {
        size_t n = strlen(lit);
        if ((size_t)(end - p) < n || strncmp(p, lit, n) != 0) return false;
        p += n;
        return true;
    }

    ValuePtr parseNumber() {
        const char* start = p;
        if (p < end && *p == '-') ++p;
        while (p < end && *p >= '0' && *p <= '9') ++p;
        if (p < end && *p == '.') { ++p; while (p < end && *p >= '0' && *p <= '9') ++p; }
        if (p < end && (*p == 'e' || *p == 'E')) {
            ++p;
            if (p < end && (*p == '+' || *p == '-')) ++p;
            while (p < end && *p >= '0' && *p <= '9') ++p;
        }
        std::string num(start, p);
        return Value::Num(atof(num.c_str()));
    }

    ValuePtr parseString() {
        ++p; // skip "
        std::string out;
        while (p < end && *p != '"') {
            if (*p == '\\') {
                ++p;
                if (p >= end) break;
                switch (*p) {
                    case '"':  out += '"';  break;
                    case '\\': out += '\\'; break;
                    case '/':  out += '/';  break;
                    case 'b':  out += '\b'; break;
                    case 'f':  out += '\f'; break;
                    case 'n':  out += '\n'; break;
                    case 'r':  out += '\r'; break;
                    case 't':  out += '\t'; break;
                    case 'u': {
                        if (end - p < 5) { fail("bad \\u"); return Value::Str(""); }
                        char hex[5] = {p[1], p[2], p[3], p[4], 0};
                        unsigned cp = (unsigned) strtoul(hex, nullptr, 16);
                        p += 4;
                        // 处理代理对
                        if (cp >= 0xD800 && cp <= 0xDBFF && end - p >= 7 && p[1] == '\\' && p[2] == 'u') {
                            char hex2[5] = {p[3], p[4], p[5], p[6], 0};
                            unsigned lo = (unsigned) strtoul(hex2, nullptr, 16);
                            if (lo >= 0xDC00 && lo <= 0xDFFF) {
                                cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                                p += 6;
                            }
                        }
                        appendUtf8(out, cp);
                        break;
                    }
                    default: out += *p;
                }
                ++p;
            } else {
                out += *p++;
            }
        }
        if (p < end) ++p; // skip closing "
        return Value::Str(out);
    }

    static void appendUtf8(std::string& out, unsigned cp) {
        if (cp < 0x80) out += (char) cp;
        else if (cp < 0x800) {
            out += (char) (0xC0 | (cp >> 6));
            out += (char) (0x80 | (cp & 0x3F));
        } else if (cp < 0x10000) {
            out += (char) (0xE0 | (cp >> 12));
            out += (char) (0x80 | ((cp >> 6) & 0x3F));
            out += (char) (0x80 | (cp & 0x3F));
        } else {
            out += (char) (0xF0 | (cp >> 18));
            out += (char) (0x80 | ((cp >> 12) & 0x3F));
            out += (char) (0x80 | ((cp >> 6) & 0x3F));
            out += (char) (0x80 | (cp & 0x3F));
        }
    }

    ValuePtr parseArray() {
        ++p; // [
        auto v = Value::Arr();
        skipWs();
        if (p < end && *p == ']') { ++p; return v; }
        while (p < end) {
            v->push(parseValue());
            skipWs();
            if (p < end && *p == ',') { ++p; skipWs(); continue; }
            if (p < end && *p == ']') { ++p; break; }
            fail("bad array");
            break;
        }
        return v;
    }

    ValuePtr parseObject() {
        ++p; // {
        auto v = Value::Obj();
        skipWs();
        if (p < end && *p == '}') { ++p; return v; }
        while (p < end) {
            skipWs();
            if (p >= end || *p != '"') { fail("key must be string"); break; }
            ValuePtr k = parseString();
            skipWs();
            if (p >= end || *p != ':') { fail("expect :"); break; }
            ++p;
            ValuePtr val = parseValue();
            v->set(k->s, val);
            skipWs();
            if (p < end && *p == ',') { ++p; continue; }
            if (p < end && *p == '}') { ++p; break; }
            fail("bad object");
            break;
        }
        return v;
    }
};

inline ValuePtr parse(const std::string& src, std::string* errOut = nullptr) {
    Parser ps(src);
    ValuePtr v = ps.parse();
    if (errOut) *errOut = ps.error();
    return v;
}

} // namespace mjson