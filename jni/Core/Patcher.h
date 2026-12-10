#pragma once
/**
 * ARM64 指令编码器 + 方法补丁器
 *
 * 不依赖 asmjit（省 1MB），只实现「让函数直接返回某个值」所需的最小指令集：
 *   MOV X0, #imm        → movz / movz+movk
 *   MOV W0, #imm32      → movz+movk
 *   FMOV S0/W0          → 浮点返回值
 *   RET                 → 0xD65F03C0
 *
 * 用法：
 *   Patch::Method m = Patch::Locate("SkillBehaviour.get_isReady");
 *   Patch::ApplyReturn(m, Patch::Value::Bool(true));
 */
#include <cstdint>
#include <string>
#include <vector>

namespace Patch {

    /** 目标方法定位结果 */
    struct Target {
        bool     found = false;
        uintptr_t addr = 0;         // 可写地址（已解跳板）
        uintptr_t trampoline = 0;   // 原始 il2cpp 地址
        bool     wasTrampoline = false;
        size_t   span = 16;         // 已确认的可覆盖字节数
        std::string error;
    };

    /** 返回值类型 */
    struct Value {
        enum KindT { VOID, BOOL, INT32, INT64, FLOAT, DOUBLE, UINT32, UINT64 } kind = VOID;
        int64_t  i = 0;
        double   d = 0;

        static Value Void()               { Value v; v.kind = VOID;   return v; }
        static Value Bool(bool x)         { Value v; v.kind = BOOL;   v.i = x ? 1 : 0; return v; }
        static Value Int32(int32_t x)     { Value v; v.kind = INT32;  v.i = x; return v; }
        static Value UInt32(uint32_t x)   { Value v; v.kind = UINT32; v.i = (int64_t)(uint64_t) x; return v; }
        static Value Int64(int64_t x)     { Value v; v.kind = INT64;  v.i = x; return v; }
        static Value UInt64(uint64_t x)   { Value v; v.kind = UINT64; v.i = (int64_t) x; return v; }
        static Value Float(float x)       { Value v; v.kind = FLOAT;  v.d = x; return v; }
        static Value Double(double x)     { Value v; v.kind = DOUBLE; v.d = x; return v; }
    };

    /** 执行结果 */
    struct Result {
        bool ok = false;
        uintptr_t addr = 0;
        size_t    bytes = 0;
        std::string code;        // 生成的机器码 hex
        std::string original;    // 原始字节 hex（用于还原）
        std::string error;
    };

    // ============================================================
    // 指令编码（ARM64）
    // ============================================================

    /** MOV X0, #imm (16 位以内) → movz x0, #imm */
    uint32_t EncodeMovzX0(uint16_t imm16);

    /** MOV X0, #imm (64 位任意值) → movz + 若干 movk */
    void EncodeMovImm64(uint64_t imm, bool is64Bit, uint32_t out[4], int& count);

    /** RET */
    constexpr uint32_t kRet = 0xD65F03C0;

    // ============================================================
    // 主流程
    // ============================================================

    /** 按类名+方法名定位方法（内部调桥接拿地址） */
    Target Locate(const std::string& classDotMethod);

    /** 按绝对地址构造 Target */
    Target LocateByAddr(uintptr_t addr);

    /** 生成「直接返回某值」的补丁并写入 */
    Result ApplyReturn(const Target& t, const Value& v);

    /** 写入原始机器码 */
    Result WriteCode(uintptr_t addr, const uint8_t* code, size_t len);

    /** 恢复原始字节 */
    bool Restore(uintptr_t addr, const std::string& hexBytes);

    /** 十六进制 <-> 字节 */
    std::string ToHex(const uint8_t* data, size_t len);
    bool FromHex(const std::string& hex, std::vector<uint8_t>& out);

} // namespace Patch