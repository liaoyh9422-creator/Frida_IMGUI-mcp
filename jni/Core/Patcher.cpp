#include "Patcher.h"

#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <vector>

#include <sys/mman.h>
#include <unistd.h>

#include "Log.h"
#include "JsEngine.h"

extern "C" {
#include "frida-gumjs.h"
}

namespace Patch {

// ============================================================
// 指令编码
// ============================================================

// MOVZ Xd, #imm16, LSL #shift
// 编码: sf | 10 100101 | hw(2) | imm16 | Rd
// sf=1 (64位) / 0 (32位)
static uint32_t EncodeMovz(uint32_t rd, uint16_t imm16, int shift, bool is64) {
    uint32_t hw = (uint32_t)(shift / 16) & 0x3;
    return (is64 ? 0xD2800000u : 0x52800000u)
         | (hw << 21)
         | ((uint32_t) imm16 << 5)
         | (rd & 0x1F);
}

// MOVK Xd, #imm16, LSL #shift
static uint32_t EncodeMovk(uint32_t rd, uint16_t imm16, int shift, bool is64) {
    uint32_t hw = (uint32_t)(shift / 16) & 0x3;
    return (is64 ? 0xF2800000u : 0x72800000u)
         | (hw << 21)
         | ((uint32_t) imm16 << 5)
         | (rd & 0x1F);
}

uint32_t EncodeMovzX0(uint16_t imm16) {
    return EncodeMovz(0, imm16, 0, true);
}

void EncodeMovImm64(uint64_t imm, bool is64Bit, uint32_t out[4], int& count) {
    count = 0;
    const int chunks = is64Bit ? 4 : 2;

    bool first = true;
    for (int i = 0; i < chunks; ++i) {
        uint16_t part = (uint16_t)((imm >> (i * 16)) & 0xFFFF);
        if (first) {
            out[count++] = EncodeMovz(0, part, i * 16, is64Bit);
            first = false;
        } else if (part != 0) {
            out[count++] = EncodeMovk(0, part, i * 16, is64Bit);
        }
    }
    // 如果全部为 0，movz 已经在第一轮生成
}

// FMOV S0, W0  (把整数位模式搬到浮点寄存器)
// 编码: 0001 1110 0010 0111 0000 0000 0000 0000 | Rn | Rd
static uint32_t EncodeFmovS0W0() {
    // FMOV S0, W0
    // sf=0, type=00, rmode=00, opcode=111, Rn=0(W0), Rd=0(S0)
    return 0x1E270000u | (0 << 5) | 0;
}

// FMOV D0, X0
static uint32_t EncodeFmovD0X0() {
    return 0x9E670000u | (0 << 5) | 0;
}

// ============================================================
// 十六进制
// ============================================================

std::string ToHex(const uint8_t* data, size_t len) {
    static const char* kHex = "0123456789abcdef";
    std::string out;
    out.reserve(len * 2);
    for (size_t i = 0; i < len; ++i) {
        out += kHex[data[i] >> 4];
        out += kHex[data[i] & 0x0F];
    }
    return out;
}

bool FromHex(const std::string& hex, std::vector<uint8_t>& out) {
    out.clear();
    if (hex.size() % 2 != 0) return false;
    auto nib = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    for (size_t i = 0; i < hex.size(); i += 2) {
        int hi = nib(hex[i]), lo = nib(hex[i + 1]);
        if (hi < 0 || lo < 0) return false;
        out.push_back((uint8_t)((hi << 4) | lo));
    }
    return true;
}

// ============================================================
// 定位
// ============================================================

Target LocateByAddr(uintptr_t addr) {
    Target t;
    t.trampoline = addr;
    t.addr = addr;
    t.found = true;

    // 判断是否跳板：ldr x17, [pc,#8]; br x17
    // 0x58000051 = ldr x17, [pc,#8]
    const uint32_t first = *(const uint32_t*) addr;
    if (first == 0x58000051u) {
        const uintptr_t target = *(const uintptr_t*)(addr + 8);
        t.wasTrampoline = true;
        t.addr = target;
        LOGI("[patch] 跳板 0x%lx -> 0x%lx", (unsigned long) addr, (unsigned long) target);
    }
    return t;
}


Target Locate(const std::string& classDotMethod) {
    Target t;

    // 拆 Class.Method
    size_t dot = classDotMethod.rfind('.');
    if (dot == std::string::npos || dot == 0) {
        t.error = "路径必须是 Class.Method";
        return t;
    }
    std::string cls = classDotMethod.substr(0, dot);
    std::string mth = classDotMethod.substr(dot + 1);

    // 通过 JS 拿地址（自动处理命名空间与宽松匹配）
    std::string js;
    js.reserve(512);
    js += "Il2Cpp.perform(function(){ try { U.build(); ";
    js += "  var cls = null; ";
    js += "  var e = U.findClass(" + std::string("\"") + cls + "\");";
    js += "  if (!e) { send('@@RESULT@@|{\"error\":\"class not found\"}'); return; }";
    js += "  var c = e.cls; ";
    js += "  var ms = c.methods; ";
    js += "  var found = null; ";
    js += "  for (var i=0;i<ms.length;i++){ var n=''; try{n=ms[i].name;}catch(x){continue;} ";
    js += "    if (n === " + std::string("\"") + mth + "\") { found = ms[i]; break; } }";
    js += "  if (!found) { send('@@RESULT@@|{\"error\":\"method not found\"}'); return; }";
    js += "  var va = found.virtualAddress; ";
    js += "  var first = va.readU32(); ";
    js += "  var out = { addr: va.toString(), first: first };";
    js += "  if (first === 0x58000051) { out.trampoline = va.add(8).readPointer().toString(); }";
    js += "  send('@@RESULT@@|' + JSON.stringify(out));";
    js += "} catch(e) { send('@@RESULT@@|{\"error\":\"' + e.message + '\"}'); } });";

    auto r = JsEngine::Execute(js, "_patch_locate", 12000, false);
    if (!r.ok) {
        t.error = "JS 执行失败: " + r.error;
        return t;
    }
    if (r.result.empty()) {
        t.error = "未拿到地址（脚本无返回）";
        return t;
    }

    // 简单解析 JSON
    std::string j = r.result;
    if (j.find("\"error\"") != std::string::npos) {
        t.error = j;
        return t;
    }
    auto getStr = [&j](const char* key) -> std::string {
        std::string k = std::string("\"") + key + "\":\"";
        size_t p = j.find(k);
        if (p == std::string::npos) return "";
        p += k.size();
        size_t e = j.find('"', p);
        if (e == std::string::npos) return "";
        return j.substr(p, e - p);
    };

    std::string addrStr = getStr("addr");
    if (addrStr.empty()) { t.error = "地址解析失败"; return t; }

    uintptr_t va = (uintptr_t) strtoull(addrStr.c_str(), nullptr, 0);
    Target base = LocateByAddr(va);
    base.span = 32;   // il2cpp 方法头通常有足够空间
    return base;
}

// ============================================================
// 写入
// ============================================================

Result WriteCode(uintptr_t addr, const uint8_t* code, size_t len) {
    Result r;
    r.addr = addr;
    r.bytes = len;

    const long pageSize = sysconf(_SC_PAGESIZE);
    const uintptr_t pageStart = addr & ~((uintptr_t) pageSize - 1);
    const size_t span = (addr - pageStart) + len;
    const size_t aligned = (span + pageSize - 1) & ~((size_t) pageSize - 1);

    // 保存原始字节
    std::vector<uint8_t> orig((const uint8_t*) addr, (const uint8_t*) addr + len);
    r.original = ToHex(orig.data(), orig.size());

    if (mprotect((void*) pageStart, aligned, PROT_READ | PROT_WRITE | PROT_EXEC) != 0) {
        r.error = "mprotect RWX 失败";
        LOGE("[patch] mprotect 0x%lx 失败", (unsigned long) pageStart);
        return r;
    }

    memcpy((void*) addr, code, len);

    // 恢复为 RX
    mprotect((void*) pageStart, aligned, PROT_READ | PROT_EXEC);

    r.ok = true;
    r.code = ToHex(code, len);
    return r;
}

bool Restore(uintptr_t addr, const std::string& hexBytes) {
    std::vector<uint8_t> bytes;
    if (!FromHex(hexBytes, bytes) || bytes.empty()) return false;
    auto r = WriteCode(addr, bytes.data(), bytes.size());
    return r.ok;
}

// ============================================================
// 生成并应用补丁
// ============================================================

Result ApplyReturn(const Target& t, const Value& v) {
    Result r;
    if (!t.found) {
        r.error = t.error.empty() ? "target not found" : t.error;
        return r;
    }

    uint32_t insn[8];
    int n = 0;

    switch (v.kind) {
        case Value::VOID:
            insn[n++] = kRet;
            break;

        case Value::BOOL:
            insn[n++] = EncodeMovz(0, (uint16_t)(v.i ? 1 : 0), 0, true);  // MOV X0, #0/1
            insn[n++] = kRet;
            break;

        case Value::INT32:
        case Value::UINT32: {
            uint64_t imm = (uint64_t)(uint32_t) v.i;
            uint32_t tmp[4]; int cnt = 0;
            EncodeMovImm64(imm, false, tmp, cnt);   // 32 位：最多 2 条
            for (int i = 0; i < cnt; ++i) insn[n++] = tmp[i];
            insn[n++] = kRet;
            break;
        }

        case Value::INT64:
        case Value::UINT64: {
            uint32_t tmp[4]; int cnt = 0;
            EncodeMovImm64((uint64_t) v.i, true, tmp, cnt);  // 64 位：最多 4 条
            for (int i = 0; i < cnt; ++i) insn[n++] = tmp[i];
            insn[n++] = kRet;
            break;
        }

        case Value::FLOAT: {
            float f = (float) v.d;
            uint32_t bits;
            memcpy(&bits, &f, 4);
            uint32_t tmp[2]; int cnt = 0;
            EncodeMovImm64((uint64_t) bits, false, tmp, cnt);
            for (int i = 0; i < cnt; ++i) insn[n++] = tmp[i];
            insn[n++] = EncodeFmovS0W0();   // FMOV S0, W0
            insn[n++] = kRet;
            break;
        }

        case Value::DOUBLE: {
            uint64_t bits;
            memcpy(&bits, &v.d, 8);
            uint32_t tmp[4]; int cnt = 0;
            EncodeMovImm64(bits, true, tmp, cnt);
            for (int i = 0; i < cnt; ++i) insn[n++] = tmp[i];
            insn[n++] = EncodeFmovD0X0();   // FMOV D0, X0
            insn[n++] = kRet;
            break;
        }
    }

    if (n == 0 || n > 8) {
        r.error = "指令生成异常";
        return r;
    }

    // 检查 span 是否足够
    const size_t need = (size_t) n * 4;
    if (need > t.span) {
        char buf[128];
        snprintf(buf, sizeof(buf), "补丁需要 %zu 字节，但目标只确认了 %zu 字节可覆盖",
                 need, t.span);
        r.error = buf;
        return r;
    }

    return WriteCode(t.addr, (const uint8_t*) insn, need);
}

} // namespace Patch