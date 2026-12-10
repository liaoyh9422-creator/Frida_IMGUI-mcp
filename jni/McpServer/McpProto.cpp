#include "McpProto.h"
#include "MiniJson.h"
#include "Log.h"
#include "JsEngine.h"
#include "Il2CppDumperEngine.h"
#include "Patcher.h"

#ifndef FMCP_BUILD_STAMP
#define FMCP_BUILD_STAMP "dev"
#endif

#include <string>
#include <vector>
#include <sys/stat.h>
#include <unistd.h>

using mjson::Value;
using mjson::ValuePtr;

namespace McpProto {

namespace {

const char* kLatest = "2025-06-18";
const char* kSupported[] = {"2024-11-05", "2025-03-26", "2025-06-18"};

// ============================================================
// Schema 构造
// ============================================================
ValuePtr ToolDef(const char* name, const char* desc, ValuePtr schema) {
    auto o = Value::Obj();
    o->set("name", name);
    o->set("description", desc);
    o->set("inputSchema", schema);
    return o;
}

ValuePtr ObjSchema(std::vector<std::pair<std::string, ValuePtr>> props,
                   std::vector<std::string> required = {}) {
    auto s = Value::Obj();
    s->set("type", "object");
    auto p = Value::Obj();
    for (auto& kv : props) p->set(kv.first, kv.second);
    s->set("properties", p);
    if (!required.empty()) {
        auto r = Value::Arr();
        for (auto& k : required) r->push(Value::Str(k));
        s->set("required", r);
    }
    return s;
}

ValuePtr Prop(const char* type, const char* desc) {
    auto o = Value::Obj();
    o->set("type", type);
    o->set("description", desc);
    return o;
}

ValuePtr PropEnum(const char* type, const char* desc, std::vector<std::string> enums) {
    auto o = Prop(type, desc);
    auto e = Value::Arr();
    for (auto& x : enums) e->push(Value::Str(x));
    o->set("enum", e);
    return o;
}

// ============================================================
// 工具定义：3 个工具，action 分发
// ============================================================
ValuePtr GetToolDefinitions() {
    auto arr = Value::Arr();

    // ---------- 1. script ----------
    arr->push(ToolDef("script",
        "Frida JS 引擎。action=run 执行任意 JS（返回 console.log / send 输出）；"
        "action=list 列出常驻脚本；action=stop 卸载脚本；action=logs 读取历史日志。"
        "run 的 wait_ms 是收集输出上限而非固定等待，脚本执行完且静默约 120ms 会提前返回。"
        "脚本顶层死循环会在提交前被拒绝（改用 setInterval）。",
        ObjSchema({
            {"action", PropEnum("string", "操作", {"run","list","stop","logs"})},
            {"script", Prop("string", "JS 源码（action=run）")},
            {"name",   Prop("string", "脚本名，默认 MCP_Script")},
            {"wait_ms", Prop("number", "收集输出等待(ms)，默认 800，上限 5000")},
            {"keep_loaded", Prop("boolean", "是否常驻（装 Hook 必须 true），默认 true")},
            {"id",     Prop("number", "要卸载的脚本 ID（action=stop）")},
            {"all",    Prop("boolean", "卸载全部（action=stop）")},
            {"since",  Prop("number", "读取该编号之后的日志（action=logs），默认 0")},
            {"limit",  Prop("number", "最大行数（action=logs），默认 200")},
            {"filter", Prop("string", "关键字过滤（action=logs）")},
            {"debug",  Prop("boolean", "是否开启 DEBUG 级日志（action=run）")}
        }, {"action"})));

    // ---------- 2. il2cpp ----------
    arr->push(ToolDef("il2cpp",
        "Unity IL2CPP 全套操作。\n"
        "action=probe    探测模块/版本/assembly 数量\n"
        "action=find     查找：kind=class 按类名、kind=field 按字段名、kind=singleton 找单例\n"
        "action=fields   列出类的全部字段（名/类型/偏移）\n"
        "action=methods  列出类的全部方法（名/参数/返回/RVA）\n"
        "action=read     按路径读值（Obscured 自动解密）\n"
        "action=write    按路径写值（Obscured 自动重算加密）\n"
        "action=call     调用方法\n"
        "action=hook     挂 Hook 抓参数与返回值\n"
        "action=unhook   移除 Hook\n"
        "action=hooks    列出当前 Hook\n"
        "action=dump     原生引擎导出 dump.cs + script.json（可喂 IDA/Ghidra）\n"
        "action=patch    方法改为直接返回常量（retType / value）\n"
        "action=restore  按 address + hex 还原方法原始字节\n"
        "action=xref     扫 .text 找谁调用了这个方法\n"
        "action=describe 类全貌：父类链 / 接口 / 字段 / 方法\n"
        "action=scene    枚举场景对象，withPos 可带世界坐标\n"
        "action=w2s      世界坐标转屏幕坐标\n"
        "\n"
        "路径语法：Class.staticField.member.<field>k__BackingField\n"
        "例：GameManager.BHFKHPKFDPP.mUserData.<gold>k__BackingField",
        ObjSchema({
            {"action", PropEnum("string", "操作",
                {"probe","find","fields","methods","read","write","call",
                 "hook","unhook","hooks","dump","nativeCall",
                 "readAt","writeAt","instances","arr","boxed","gc","attachException",
                 "patch","restore","w2s","scene","xref","describe"})},
            {"onMainThread", Prop("boolean", "call 时是否切到 Java 主线程（Unity API 必须）")},
            {"module",      Prop("string", "nativeCall 的模块名，默认 libil2cpp.so")},
            {"offset",      Prop("string", "nativeCall 的模块内偏移，如 0x1234")},
            {"address",     Prop("string", "nativeCall 的绝对地址（优先于 offset）")},
            {"retType",     Prop("string", "nativeCall：返回类型，默认 void；patch：void/bool/int32/uint32/int64/float/double")},
            {"argTypes",    Prop("string", "nativeCall 参数类型 JSON 数组，如 [\"int\",\"pointer\"]")},
            {"argValues",   Prop("string", "nativeCall 参数值 JSON 数组，如 [1,\"0x1234\"]")},
            {"callCount",   Prop("number", "nativeCall 调用次数，默认 1")},
            {"interval",    Prop("number", "nativeCall 调用间隔 ms，默认 0")},
            {"handle",      Prop("string", "readAt/writeAt/arr 的对象或数组指针；w2s 时指定相机句柄")},
            {"index",       Prop("number", "arr.get/set 的索引")},
            {"elemType",    Prop("string", "类型名：System.Int32 / int32（两者都支持）")},
            {"hex",         Prop("string", "restore：原始字节 hex")},
            {"backtrace",   Prop("number", "hook：调用栈深度，0=关闭")},
            {"x", Prop("number", "w2s 世界坐标 X")},
            {"y", Prop("number", "w2s 世界坐标 Y")},
            {"z", Prop("number", "w2s 世界坐标 Z")},
            {"withPos",    Prop("boolean", "scene：是否取世界坐标")},
            {"kind",      PropEnum("string", "find 的查找类型", {"class","field","singleton"})},
            {"query",     Prop("string", "find 的搜索子串")},
            {"className", Prop("string", "目标类名（fields/methods 用）")},
            {"path",      Prop("string", "字段或方法路径（read/write/call/hook/dump）")},
            {"value",     Prop("string", "写入值（write）")},
            {"args",      Prop("string", "调用参数 JSON 数组（call），如 [1,\"abc\"]")},
            {"tag",       Prop("string", "Hook 日志标签")},
            {"onLeave",   Prop("boolean", "Hook 是否打印返回值，默认 true")},
            {"id",        Prop("number", "Hook ID（unhook）")},
            {"mode",      PropEnum("string", "dump 范围", {"all","game"})},
            {"limit",     Prop("number", "返回条数上限，默认 50")}
        }, {"action"})));

    // ---------- 3. memory ----------
    arr->push(ToolDef("memory",
        "内存操作。\n"
        "action=scan   按值全内存扫描（type: i8/i32/u32/i64/u64/f32/f64）\n"
        "action=refine 在上次扫描结果里按新值过滤（数值变化后缩小范围）\n"
        "action=poke   直接写入内存地址\n"
        "action=hits   列出缓存的扫描结果",
        ObjSchema({
            {"action",  PropEnum("string", "操作", {"scan","refine","poke","hits"})},
            {"value",   Prop("string", "要搜索或写入的值")},
            {"type",    PropEnum("string", "数据类型", {"i8","i32","u32","i64","u64","f32","f64"})},
            {"max",     Prop("number", "scan 最多返回条数，默认 200")},
            {"address", Prop("string", "写入地址（poke），如 0x7a12345678")}
        }, {"action"})));

    // ---------- 4. ai ----------
    arr->push(ToolDef("ai",
        "AI 辅助工具，用于降低写脚本的试探成本。\n"
        "action=sdk      导出结构化 SDK 快照（类/字段/方法/RVA），分页\n"
        "action=template 生成脚本模板代码（10 种预置模板）\n"
        "action=templates 列出全部模板\n"
        "action=dryrun   静态检查脚本：语法 + 路径是否可解析\n"
        "action=hint     模糊名称搜索，返回最可能的类/字段",
        ObjSchema({
            {"action",   PropEnum("string", "操作", {"sdk","template","templates","dryrun","hint"})},
            {"assembly", Prop("string", "sdk：程序集过滤")},
            {"className",Prop("string", "sdk：类名过滤 / template 参数")},
            {"offset",   Prop("number", "sdk：起始索引（分页）")},
            {"limit",    Prop("number", "sdk：每页类数，默认 50")},
            {"withMethods", Prop("boolean", "sdk：是否含方法，默认 true")},
            {"template", Prop("string", "template：模板名")},
            {"params",   Prop("string", "template：参数 JSON 对象，如 {\"path\":\"...\"}")},
            {"script",   Prop("string", "dryrun：要检查的脚本")},
            {"query",    Prop("string", "hint：模糊名称")}
        }, {"action"})));

    return arr;
}

// ============================================================
// 结果封装
// ============================================================
std::string ToolResult(ValuePtr id, const std::string& text, bool isError) {
    auto root = Value::Obj();
    root->set("jsonrpc", "2.0");
    root->set("id", id);
    auto result = Value::Obj();
    auto content = Value::Arr();
    auto item = Value::Obj();
    item->set("type", "text");
    item->set("text", text);
    content->push(item);
    result->set("content", content);
    if (isError) result->set("isError", true);
    root->set("result", result);
    return root->dump();
}

std::string ErrorResp(ValuePtr id, int code, const std::string& message) {
    auto root = Value::Obj();
    root->set("jsonrpc", "2.0");
    root->set("id", id);
    auto err = Value::Obj();
    err->set("code", code);
    err->set("message", message);
    root->set("error", err);
    return root->dump();
}

// ============================================================
// 公共辅助
// ============================================================
std::string J(const std::string& s) { return Value::Str(s)->dump(); }

/** 跑一段工具脚本：自动 build 索引，包 try/catch */
std::string RunKit(const std::string& body, int waitMs, const char* tag) {
    std::string js;
    js.reserve(body.size() + 128);
    js += "Il2Cpp.perform(function(){ try { U.build(); ";
    js += body;
    js += " } catch(e) { console.log('ERR:' + e.message); } });";
    JsEngine::Result r = JsEngine::Execute(js, tag, waitMs, false);
    if (!r.ok) return std::string("ERR:") + r.error;
    return r.output;
}

/** 跑一段不需要 il2cpp 的工具脚本 */
std::string RunPlain(const std::string& body, int waitMs, const char* tag) {
    std::string js = "try { " + body + " } catch(e) { console.log('ERR:' + e.message); }";
    JsEngine::Result r = JsEngine::Execute(js, tag, waitMs, false);
    if (!r.ok) return std::string("ERR:") + r.error;
    return r.output;
}

bool IsErr(const std::string& out) { return out.rfind("ERR:", 0) == 0; }

// ============================================================
// 分发：script
// ============================================================
ValuePtr DispatchScript(ValuePtr a, bool& isError) {
    std::string action = a ? a->strOf("action") : "";

    if (action == "run") {
        std::string script = a->strOf("script");
        if (script.empty()) { isError = true; return Value::Str("script 不能为空"); }

        std::string name = a->strOf("name", "MCP_Script");
        int waitMs = (int) a->numOf("wait_ms", 800);
        bool keep = a->has("keep_loaded") ? a->boolOf("keep_loaded", true) : true;

        if (a->has("debug")) {
            Log::SetMinLevel(a->boolOf("debug", false) ? Log::LVL_DBG : Log::LVL_INFO);
        }

        LOGI("[MCP] run name=%s wait=%d keep=%d len=%zu",
             name.c_str(), waitMs, (int) keep, script.size());

        JsEngine::Result r = JsEngine::Execute(script, name, waitMs, keep);
        if (!r.ok) { isError = true; return Value::Str(r.error); }

        auto o = Value::Obj();
        o->set("ok", true);
        o->set("script_id", r.scriptId);
        o->set("kept", keep);
        o->set("output", r.output);
        return o;
    }

    if (action == "list") {
        auto list = JsEngine::ListScripts();
        auto o = Value::Obj();
        auto arr = Value::Arr();
        for (auto& p : list) {
            auto e = Value::Obj();
            e->set("id", p.first);
            e->set("name", p.second);
            arr->push(e);
        }
        o->set("count", (int) list.size());
        o->set("scripts", arr);
        return o;
    }

    if (action == "stop") {
        int id = (int) (a->has("id") ? a->numOf("id", 0) : 0);
        bool all = a->boolOf("all", false);
        bool ok = JsEngine::StopScript(id, all);
        auto o = Value::Obj();
        o->set("ok", ok);
        o->set("message", ok ? "已卸载" : "没有匹配的脚本");
        return o;
    }

    if (action == "logs") {
        int since = (int) a->numOf("since", 0);
        int limit = (int) a->numOf("limit", 200);
        std::string filter = a->strOf("filter");
        auto lines = JsEngine::ReadLogs(since, limit, filter);
        auto o = Value::Obj();
        auto arr = Value::Arr();
        for (auto& l : lines) arr->push(Value::Str(l));
        o->set("count", (int) lines.size());
        o->set("max_seq", JsEngine::MaxLogSeq());
        o->set("lines", arr);
        return o;
    }

    isError = true;
    return Value::Str("script 不支持 action=" + action);
}

// ============================================================
// 分发：il2cpp
// ============================================================
ValuePtr DispatchIl2Cpp(ValuePtr a, bool& isError) {
    std::string action = a ? a->strOf("action") : "";

    // ---------- probe ----------
    if (action == "probe") {
        const char* js = R"JS(
try {
  var out = { module: Il2Cpp.module.name,
              base: Il2Cpp.module.base.toString(),
              unityVersion: Il2Cpp.unityVersion,
              arch: Process.arch,
              pointerSize: Process.pointerSize };
  Il2Cpp.perform(function () {
    var asms = Il2Cpp.domain.assemblies;
    var cls = 0, imgs = 0, names = [];
    for (var i = 0; i < asms.length; i++) {
      try {
        var c = asms[i].image.classes;
        cls += c.length; imgs++;
        if (names.length < 200) names.push(asms[i].name);
      } catch (e) {}
    }
    console.log(JSON.stringify({ info: out, assemblies: asms.length,
                                 images: imgs, classes: cls, names: names }));
  });
} catch (e) { console.log(JSON.stringify({ error: e.message })); }
)JS";
        JsEngine::Result r = JsEngine::Execute(js, "_probe", 3000, false);
        if (!r.ok) { isError = true; return Value::Str(r.error); }
        return Value::Str(r.output);
    }

    // ---------- find ----------
    if (action == "find") {
        std::string kind = a->strOf("kind", "class");
        std::string q = a->strOf("query");
        int limit = (int) a->numOf("limit", 50);
        if (limit <= 0) limit = 50;
        if (limit > 500) limit = 500;

        std::string call;
        if (kind == "field")          call = "U.findFields(" + J(q) + ")";
        else if (kind == "singleton") call = "U.findSingletons(" + J(q) + ").slice(0," + std::to_string(limit) + ")";
        else                          call = "U.findClasses(" + J(q) + "," + std::to_string(limit) + ")";

        std::string body = "var r = " + call + ";"
                           "console.log('COUNT=' + (r ? r.length : 0));"
                           "console.log(JSON.stringify(r));";
        std::string out = RunKit(body, 25000, "_find");
        if (IsErr(out)) { isError = true; return Value::Str(out); }
        return Value::Str(out);
    }

    // ---------- fields / methods ----------
    if (action == "fields" || action == "methods") {
        std::string cls = a->strOf("className");
        if (cls.empty()) { isError = true; return Value::Str("className 不能为空"); }

        std::string fn = (action == "fields") ? "fields" : "methods";
        std::string body = "var r = U." + fn + "(" + J(cls) + ");"
                           "console.log('COUNT=' + (r ? r.length : 0));"
                           "console.log(JSON.stringify(r));";
        std::string out = RunKit(body, 20000, action == "fields" ? "_fields" : "_methods");
        if (IsErr(out)) { isError = true; return Value::Str(out); }
        return Value::Str(out);
    }

    // ---------- read ----------
    if (action == "read") {
        std::string path = a->strOf("path");
        if (path.empty()) { isError = true; return Value::Str("path 不能为空"); }

        std::string body = "console.log('VALUE=' + JSON.stringify(U.read(" + J(path) + ")));";
        body += " console.log('TRACE=' + JSON.stringify(U.trace()));";
        std::string out = RunKit(body, 15000, "_read");
        if (IsErr(out)) { isError = true; return Value::Str(out); }
        return Value::Str(out);
    }

    // ---------- write ----------
    if (action == "write") {
        std::string path = a->strOf("path");
        std::string value = a->strOf("value");
        if (path.empty()) { isError = true; return Value::Str("path 不能为空"); }

        std::string body = "console.log('RESULT=' + JSON.stringify(U.write("
                           + J(path) + "," + J(value) + ")));";
        body += " console.log('TRACE=' + JSON.stringify(U.trace()));";
        std::string out = RunKit(body, 15000, "_write");
        if (IsErr(out)) { isError = true; return Value::Str(out); }
        return Value::Str(out);
    }

    // ---------- call ----------
    if (action == "call") {
        std::string path = a->strOf("path");
        if (path.empty()) { isError = true; return Value::Str("path 不能为空"); }
        std::string args = a->strOf("args");
        if (args.empty()) args = "[]";
        bool onMain = a->has("onMainThread") ? a->boolOf("onMainThread", false) : false;

        std::string body = "var r = U.call(" + J(path) + ", " + args + ","
                           "{onMainThread:" + (onMain ? "true" : "false") + "});"
                           "console.log('RESULT=' + JSON.stringify(r));"
                           "console.log('TRACE=' + JSON.stringify(U.trace()));";
        std::string out = RunKit(body, 15000, "_call");
        if (IsErr(out)) { isError = true; return Value::Str(out); }
        return Value::Str(out);
    }

    // ---------- hook ----------
    if (action == "hook") {
        std::string path = a->strOf("path");
        if (path.empty()) { isError = true; return Value::Str("path 不能为空"); }
        std::string tag = a->strOf("tag");
        bool onLeave = a->has("onLeave") ? a->boolOf("onLeave", true) : true;

        int btDepth = a->has("backtrace") ? (int) a->numOf("backtrace", 0) : 0;

        std::string js;
        js += "Il2Cpp.perform(function(){ try { U.build();";
        js += " var r = U.hook(" + J(path) + ",{onLeave:" +
              (onLeave ? "true" : "false") +
              ",backtrace:" + std::to_string(btDepth) + "}," + J(tag) + ");";
        js += " console.log('RESULT=' + JSON.stringify(r));";
        js += " } catch(e) { console.log('ERR:' + e.message); } });";

        // Hook 必须常驻
        JsEngine::Result r = JsEngine::Execute(js, "_hook", 12000, true);
        if (!r.ok) { isError = true; return Value::Str(r.error); }
        return Value::Str(r.output);
    }

    // ---------- unhook / hooks ----------
    if (action == "unhook") {
        int id = (int) a->numOf("id", 0);
        std::string out = RunPlain(
            "console.log('RESULT=' + JSON.stringify(U.unhook(" + std::to_string(id) + ")));",
            5000, "_unhook");
        if (IsErr(out)) { isError = true; return Value::Str(out); }
        return Value::Str(out);
    }

    if (action == "hooks") {
        std::string out = RunPlain(
            "console.log('RESULT=' + JSON.stringify(U.listHooks()));", 5000, "_hooks");
        if (IsErr(out)) { isError = true; return Value::Str(out); }
        return Value::Str(out);
    }

    // ---------- nativeCall ----------
    if (action == "nativeCall") {
        std::string body;
        body += "var opts = {";
        body += "module:" + J(a->strOf("module", "libil2cpp.so")) + ",";
        body += "retType:" + J(a->strOf("retType", "void")) + ",";
        body += "callCount:" + std::to_string((int) a->numOf("callCount", 1)) + ",";
        body += "interval:" + std::to_string((int) a->numOf("interval", 0));

        if (a->has("address") && !a->strOf("address").empty())
            body += ",address:" + J(a->strOf("address"));
        if (a->has("offset") && !a->strOf("offset").empty())
            body += ",offset:" + J(a->strOf("offset"));

        std::string at = a->strOf("argTypes");
        body += ",argTypes:" + (at.empty() ? "[]" : at);
        std::string av = a->strOf("argValues");
        body += ",argValues:" + (av.empty() ? "[]" : av);
        body += "};";
        body += "var r = U.nativeCall(opts);";
        body += "console.log('RESULT=' + JSON.stringify(r));";

        // nativeCall 不需要 il2cpp 索引，直接用 RunPlain
        std::string out = RunPlain(body, 10000, "_nativecall");
        if (IsErr(out)) { isError = true; return Value::Str(out); }
        return Value::Str(out);
    }

    // ---------- readAt / writeAt ----------
    if (action == "readAt") {
        std::string h = a->strOf("handle");
        std::string f = a->strOf("path");
        if (h.empty() || f.empty()) { isError = true; return Value::Str("handle 与 path 必填"); }
        std::string body = "console.log('VALUE=' + JSON.stringify(U.readAt(" + J(h) + "," + J(f) + ")));";
        std::string out = RunKit(body, 10000, "_readAt");
        if (IsErr(out)) { isError = true; return Value::Str(out); }
        return Value::Str(out);
    }

    if (action == "writeAt") {
        std::string h = a->strOf("handle");
        std::string f = a->strOf("path");
        std::string v = a->strOf("value");
        if (h.empty() || f.empty()) { isError = true; return Value::Str("handle 与 path 必填"); }
        std::string body = "console.log('RESULT=' + JSON.stringify(U.writeAt(" +
                           J(h) + "," + J(f) + "," + J(v) + ")));";
        std::string out = RunKit(body, 10000, "_writeAt");
        if (IsErr(out)) { isError = true; return Value::Str(out); }
        return Value::Str(out);
    }

    // ---------- instances ----------
    if (action == "instances") {
        std::string cn = a->strOf("className");
        if (cn.empty()) { isError = true; return Value::Str("className 必填"); }
        std::string body = "console.log('RESULT=' + JSON.stringify(U.instances(" +
                           J(cn) + "," + std::to_string((int) a->numOf("limit", 50)) + ")));";
        std::string out = RunKit(body, 20000, "_inst");
        if (IsErr(out)) { isError = true; return Value::Str(out); }
        return Value::Str(out);
    }

    // ---------- arr ----------
    if (action == "arr") {
        std::string sub = a->strOf("kind", "len");   // len/get/set/all/create
        std::string h = a->strOf("handle");
        int idx = (int) a->numOf("index", 0);
        std::string v = a->strOf("value");
        std::string et = a->strOf("elemType", "System.Int32");

        std::string body;
        if (sub == "len")         body = "console.log('RESULT=' + JSON.stringify(U.arr.len(" + J(h) + ")));";
        else if (sub == "get")    body = "console.log('RESULT=' + JSON.stringify(U.arr.get(" + J(h) + "," + std::to_string(idx) + ")));";
        else if (sub == "all")    body = "console.log('RESULT=' + JSON.stringify(U.arr.all(" + J(h) + "," + std::to_string((int) a->numOf("limit", 100)) + ")));";
        else if (sub == "set")    body = "console.log('RESULT=' + JSON.stringify(U.arr.set(" + J(h) + "," + std::to_string(idx) + "," + J(v) + ")));";
        else if (sub == "create") {
            std::string init = a->strOf("args");
            body = "console.log('RESULT=' + JSON.stringify(U.arr.create(" + J(et) + "," +
                   (init.empty() ? "0" : init) + ")));";
        } else { isError = true; return Value::Str("arr 不支持 kind=" + sub); }

        std::string out = RunKit(body, 15000, "_arr");
        if (IsErr(out)) { isError = true; return Value::Str(out); }
        return Value::Str(out);
    }

    // ---------- boxed ----------
    if (action == "boxed") {
        std::string v = a->strOf("value");
        std::string t = a->strOf("elemType", "int32");   // 支持 int32 或 System.Int32
        std::string body = "console.log('RESULT=' + JSON.stringify(U.boxed(" + J(v) + "," + J(t) + ")));";
        std::string out = RunKit(body, 10000, "_boxed");
        if (IsErr(out)) { isError = true; return Value::Str(out); }
        return Value::Str(out);
    }

    // ---------- gc / attachException ----------
    if (action == "gc") {
        std::string out = RunKit("console.log('RESULT=' + JSON.stringify(U.gc()));", 8000, "_gc");
        if (IsErr(out)) { isError = true; return Value::Str(out); }
        return Value::Str(out);
    }

    if (action == "attachException") {
        std::string out = RunKit("console.log('RESULT=' + JSON.stringify(U.attachException('exc')));",
                                 8000, "_exc");
        if (IsErr(out)) { isError = true; return Value::Str(out); }
        return Value::Str(out);
    }

    // ---------- patch ----------
    if (action == "patch") {
        std::string path = a->strOf("path");
        std::string val  = a->strOf("value");
        std::string rt   = a->strOf("retType", "void");
        if (path.empty()) { isError = true; return Value::Str("path 必填"); }

        LOGI("[patch] 定位 %s", path.c_str());
        Patch::Target t = Patch::Locate(path);
        if (!t.found) {
            isError = true;
            return Value::Str("定位失败: " + t.error);
        }

        Patch::Value pv;
        if (rt == "void")        pv = Patch::Value::Void();
        else if (rt == "bool")   pv = Patch::Value::Bool(val == "true" || val == "1");
        else if (rt == "int32")  pv = Patch::Value::Int32((int32_t) atoll(val.c_str()));
        else if (rt == "uint32") pv = Patch::Value::UInt32((uint32_t) strtoul(val.c_str(), nullptr, 0));
        else if (rt == "int64")  pv = Patch::Value::Int64((int64_t) atoll(val.c_str()));
        else if (rt == "float")  pv = Patch::Value::Float((float) atof(val.c_str()));
        else if (rt == "double") pv = Patch::Value::Double(atof(val.c_str()));
        else { isError = true; return Value::Str("不支持的 retType: " + rt); }

        auto res = Patch::ApplyReturn(t, pv);

        auto o = Value::Obj();
        o->set("ok", res.ok);
        o->set("addr", (long) res.addr);
        o->set("trampoline", t.wasTrampoline);
        o->set("bytes", (int) res.bytes);
        o->set("code", res.code);
        o->set("original", res.original);
        if (!res.ok) {
            o->set("error", res.error);
            isError = true;
        } else {
            LOGOK("[patch] 已写入 %zu 字节 @ 0x%lx", res.bytes, (unsigned long) res.addr);
        }
        return o;
    }

    // ---------- restore ----------
    if (action == "restore") {
        std::string addrStr = a->strOf("address");
        std::string hex     = a->strOf("hex");
        if (addrStr.empty() || hex.empty()) {
            isError = true;
            return Value::Str("address 与 hex 必填");
        }
        uintptr_t addr = (uintptr_t) strtoull(addrStr.c_str(), nullptr, 0);
        bool ok = Patch::Restore(addr, hex);

        auto o = Value::Obj();
        o->set("ok", ok);
        o->set("addr", (long) addr);
        if (!ok) { o->set("error", "还原失败"); isError = true; }
        return o;
    }

    // ---------- xref ----------
    if (action == "xref") {
        std::string path = a->strOf("path");
        if (path.empty()) { isError = true; return Value::Str("path 必填（Class.Method）"); }
        int lim = (int) a->numOf("limit", 50);

        char buf[320];
        snprintf(buf, sizeof(buf),
                 "console.log('RESULT=' + JSON.stringify(U.xref(%s,%d)));",
                 J(path).c_str(), lim);
        std::string out = RunKit(buf, 40000, "_xref");
        if (IsErr(out)) { isError = true; return Value::Str(out); }
        return Value::Str(out);
    }

    // ---------- describe ----------
    if (action == "describe") {
        std::string cn = a->strOf("className");
        if (cn.empty()) { isError = true; return Value::Str("className 必填"); }

        char buf[320];
        snprintf(buf, sizeof(buf),
                 "console.log('RESULT=' + JSON.stringify(U.describe(%s,{})));",
                 J(cn).c_str());
        std::string out = RunKit(buf, 25000, "_describe");
        if (IsErr(out)) { isError = true; return Value::Str(out); }
        return Value::Str(out);
    }

    // ---------- scene ----------
    if (action == "scene") {
        std::string cn = a->strOf("className", "UnityEngine.GameObject");
        bool withPos = a->has("withPos") ? a->boolOf("withPos", false) : false;
        int lim = (int) a->numOf("limit", 50);

        char buf[320];
        snprintf(buf, sizeof(buf),
                 "console.log('RESULT=' + JSON.stringify(U.scene(%s,%s,%d)));",
                 J(cn).c_str(), withPos ? "true" : "false", lim);
        std::string out = RunKit(buf, 25000, "_scene");
        if (IsErr(out)) { isError = true; return Value::Str(out); }
        return Value::Str(out);
    }

    // ---------- w2s ----------
    if (action == "w2s") {
        double x = a->has("x") ? a->numOf("x", 0) : 0;
        double y = a->has("y") ? a->numOf("y", 0) : 0;
        double z = a->has("z") ? a->numOf("z", 0) : 0;

        std::string ch = a->strOf("handle");
        char buf[320];
        if (ch.empty()) {
            snprintf(buf, sizeof(buf),
                     "console.log('RESULT=' + JSON.stringify(U.w2s(%f,%f,%f)));", x, y, z);
        } else {
            snprintf(buf, sizeof(buf),
                     "console.log('RESULT=' + JSON.stringify(U.w2s(%f,%f,%f,%s)));",
                     x, y, z, J(ch).c_str());
        }
        std::string out = RunKit(buf, 12000, "_w2s");
        if (IsErr(out)) { isError = true; return Value::Str(out); }
        return Value::Str(out);
    }

    // ---------- dump ----------
    if (action == "dump") {
        std::string modeStr = a->strOf("mode", "all");
        std::string path = a->strOf("path");

        auto mode = (modeStr == "game") ? Il2CppDumperEngine::DumpMode::GameOnly
                                        : Il2CppDumperEngine::DumpMode::Full;

        if (!Il2CppDumperEngine::IsReady()) {
            LOGI("[dump] 初始化原生引擎...");
            if (!Il2CppDumperEngine::Initialize(nullptr)) {
                isError = true;
                return Value::Str("il2cpp 初始化失败（非 Unity 进程或符号被剥离）");
            }
        }

        std::string target = path;
        if (target.empty()) {
            // 与原始项目一致：/sdcard/Download/{包名}/dump.cs
            std::string pkg = Il2CppDumperEngine::GetCurrentPackageName();
            std::string base = "/sdcard/Download";
            if (access("/sdcard/Download", W_OK) != 0 && access("/sdcard", W_OK) == 0) {
                base = "/sdcard";
            }
            std::string dir = base + "/" + pkg;
            mkdir("/sdcard/Download", 0777);
            mkdir(dir.c_str(), 0777);
            target = dir;
        }

        LOGI("[dump] 开始 mode=%s target=%s", modeStr.c_str(), target.c_str());
        auto res = Il2CppDumperEngine::Dump(target, mode, nullptr);

        auto o = Value::Obj();
        o->set("ok", res.success);
        o->set("dumpCs", res.dump_cs_path);
        o->set("scriptJson", res.script_json_path);
        o->set("assemblies", (long) res.total_assemblies);
        o->set("classes", (long) res.dumped_classes);
        o->set("methods", (long) res.dumped_methods);
        o->set("bytes", (long) res.dump_file_size);
        o->set("elapsedMs", res.elapsed_ms);
        if (!res.success) {
            o->set("error", res.error_message);
            isError = true;
        } else {
            LOGOK("[dump] 完成 %zu 类 / %zu 方法 / %.0f KB",
                  res.dumped_classes, res.dumped_methods, res.dump_file_size / 1024.0);
        }
        return o;
    }

    isError = true;
    return Value::Str("il2cpp 不支持 action=" + action);
}

// ============================================================
// 分发：memory
// ============================================================
ValuePtr DispatchMemory(ValuePtr a, bool& isError) {
    std::string action = a ? a->strOf("action") : "";

    if (action == "scan") {
        std::string value = a->strOf("value");
        std::string type = a->strOf("type", "i32");
        int max = (int) a->numOf("max", 200);
        if (value.empty()) { isError = true; return Value::Str("value 不能为空"); }

        std::string js =
            "try { U.build();"
            " var r = U.scan(" + J(value) + ",{type:" + J(type) +
            ",max:" + std::to_string(max) + "});"
            " console.log('RESULT=' + JSON.stringify(r));"
            "} catch(e) { console.log('ERR:' + e.message); }";
        JsEngine::Result r = JsEngine::Execute(js, "_scan", 30000, false);
        if (!r.ok) { isError = true; return Value::Str(r.error); }
        return Value::Str(r.output);
    }

    if (action == "refine") {
        std::string value = a->strOf("value");
        std::string type = a->strOf("type", "i32");

        std::string js =
            "try { var r = U.refine(" + J(value) + ",{type:" + J(type) + "});"
            " console.log('RESULT=' + JSON.stringify(r));"
            "} catch(e) { console.log('ERR:' + e.message); }";
        JsEngine::Result r = JsEngine::Execute(js, "_refine", 15000, false);
        if (!r.ok) { isError = true; return Value::Str(r.error); }
        return Value::Str(r.output);
    }

    if (action == "poke") {
        std::string address = a->strOf("address");
        std::string value = a->strOf("value");
        std::string type = a->strOf("type", "i32");
        if (address.empty()) { isError = true; return Value::Str("address 不能为空"); }

        std::string js =
            "try { var r = U.poke(" + J(address) + "," + J(value) + "," + J(type) + ");"
            " console.log('RESULT=' + JSON.stringify(r));"
            "} catch(e) { console.log('ERR:' + e.message); }";
        JsEngine::Result r = JsEngine::Execute(js, "_poke", 8000, false);
        if (!r.ok) { isError = true; return Value::Str(r.error); }
        return Value::Str(r.output);
    }

    if (action == "hits") {
        std::string js =
            "try { console.log('RESULT=' + JSON.stringify(U.hits())); }"
            " catch(e) { console.log('ERR:' + e.message); }";
        JsEngine::Result r = JsEngine::Execute(js, "_hits", 5000, false);
        if (!r.ok) { isError = true; return Value::Str(r.error); }
        return Value::Str(r.output);
    }

    isError = true;
    return Value::Str("memory 不支持 action=" + action);
}

// ============================================================
// 总分发
// ============================================================
ValuePtr DispatchAi(ValuePtr a, bool& isError) {
    std::string action = a ? a->strOf("action") : "";

    if (action == "sdk") {
        std::string body;
        body += "Il2Cpp.perform(function(){ try {";
        body += " var r = W.sdk({";
        body += "assembly:" + J(a->strOf("assembly")) + ",";
        body += "className:" + J(a->strOf("className")) + ",";
        body += "offset:" + std::to_string((int) a->numOf("offset", 0)) + ",";
        body += "limit:" + std::to_string((int) a->numOf("limit", 50)) + ",";
        body += "withMethods:" + std::string(a->has("withMethods") && !a->boolOf("withMethods", true) ? "false" : "true");
        body += "});";
        body += " console.log('SDK=' + JSON.stringify(r));";
        body += " } catch(e) { console.log('ERR:' + e.message); } });";
        JsEngine::Result r = JsEngine::Execute(body, "_sdk", 25000, false);
        if (!r.ok) { isError = true; return Value::Str(r.error); }
        return Value::Str(r.output);
    }

    if (action == "templates") {
        std::string js =
            "Il2Cpp.perform(function(){ try {"
            " send(\"@@RESULT@@|\" + JSON.stringify(W.templates()));"
            " } catch(e) { console.log('ERR:' + e.message); } });";
        JsEngine::Result r = JsEngine::Execute(js, "_tpl", 8000, false);
        if (!r.ok) { isError = true; return Value::Str(r.error); }
        return Value::Str(r.result.empty() ? r.output : r.result);
    }

    if (action == "template") {
        std::string tpl = a->strOf("template");
        std::string params = a->strOf("params");
        if (params.empty()) params = "{}";
        std::string js =
            "Il2Cpp.perform(function(){ try {"
            " var r = W.template(" + J(tpl) + ", " + params + ");"
            " send(\"@@RESULT@@|\" + JSON.stringify(r));"
            " } catch(e) { console.log('ERR:' + e.message); } });";
        JsEngine::Result r = JsEngine::Execute(js, "_tpl1", 10000, false);
        if (!r.ok) { isError = true; return Value::Str(r.error); }
        return Value::Str(r.result.empty() ? r.output : r.result);
    }

    if (action == "dryrun") {
        std::string script = a->strOf("script");
        if (script.empty()) { isError = true; return Value::Str("script 不能为空"); }
        std::string js =
            "Il2Cpp.perform(function(){ try {"
            " var r = W.dryRun(" + J(script) + ");"
            " send(\"@@RESULT@@|\" + JSON.stringify(r));"
            " } catch(e) { console.log('ERR:' + e.message); } });";
        JsEngine::Result r = JsEngine::Execute(js, "_dry", 20000, false);
        if (!r.ok) { isError = true; return Value::Str(r.error); }
        return Value::Str(r.result.empty() ? r.output : r.result);
    }

    if (action == "hint") {
        std::string q = a->strOf("query");
        std::string js =
            "Il2Cpp.perform(function(){ try {"
            " var r = W.hint(" + J(q) + ", 20);"
            " send(\"@@RESULT@@|\" + JSON.stringify(r));"
            " } catch(e) { console.log('ERR:' + e.message); } });";
        JsEngine::Result r = JsEngine::Execute(js, "_hint", 15000, false);
        if (!r.ok) { isError = true; return Value::Str(r.error); }
        return Value::Str(r.result.empty() ? r.output : r.result);
    }

    isError = true;
    return Value::Str("ai 不支持 action=" + action);
}

ValuePtr Dispatch(const std::string& name, ValuePtr args, bool& isError) {
    isError = false;

    if (name == "script") return DispatchScript(args, isError);
    if (name == "il2cpp") return DispatchIl2Cpp(args, isError);
    if (name == "memory") return DispatchMemory(args, isError);
    if (name == "ai") return DispatchAi(args, isError);

    isError = true;
    return Value::Str("未知工具: " + name + "（可用：script / il2cpp / memory）");
}

} // namespace

// ============================================================
// 入口
// ============================================================
std::string HandleRequest(const std::string& body) {
    std::string parseErr;
    ValuePtr req = mjson::parse(body, &parseErr);
    if (!req || req->type != mjson::T::OBJ) {
        return ErrorResp(Value::Null(), -32700,
                         "Parse error" + (parseErr.empty() ? std::string() : ": " + parseErr));
    }

    const bool isNotification = !req->has("id");
    ValuePtr rid = req->get("id");
    if (!rid) rid = Value::Null();

    std::string method = req->strOf("method");
    if (method.empty()) {
        return ErrorResp(rid, -32600, "Invalid Request: missing method");
    }

    // ---- initialize ----
    if (method == "initialize") {
        std::string agreed = kLatest;
        ValuePtr params = req->get("params");
        if (params && params->has("protocolVersion")) {
            std::string cv = params->strOf("protocolVersion");
            for (const char* v : kSupported) {
                if (cv == v) { agreed = v; break; }
            }
        }
        auto root = Value::Obj();
        root->set("jsonrpc", "2.0");
        root->set("id", rid);
        auto result = Value::Obj();
        result->set("protocolVersion", agreed);

        auto caps = Value::Obj();
        caps->set("tools", Value::Obj());
        result->set("capabilities", caps);

        auto info = Value::Obj();
        info->set("name", "frida-imgui-mcp");
        info->set("version", "3.2-ai");
        info->set("build", FMCP_BUILD_STAMP);
        result->set("serverInfo", info);

        root->set("result", result);
        return root->dump();
    }

    // ---- ping ----
    if (method == "ping") {
        if (isNotification) return "";
        auto root = Value::Obj();
        root->set("jsonrpc", "2.0");
        root->set("id", rid);
        root->set("result", Value::Obj());
        return root->dump();
    }

    // ---- notifications ----
    if (method.rfind("notifications/", 0) == 0) return "";

    // ---- tools/list ----
    if (method == "tools/list") {
        if (isNotification) return "";
        auto root = Value::Obj();
        root->set("jsonrpc", "2.0");
        root->set("id", rid);
        auto result = Value::Obj();
        result->set("tools", GetToolDefinitions());
        root->set("result", result);
        return root->dump();
    }

    // ---- tools/call ----
    if (method == "tools/call") {
        if (isNotification) return "";

        std::string toolName;
        ValuePtr toolArgs;
        ValuePtr params = req->get("params");
        if (params) {
            toolName = params->strOf("name");
            toolArgs = params->get("arguments");
        }
        if (toolName.empty()) {
            return ToolResult(rid, "tools/call 缺少 name 参数", true);
        }

        bool isError = false;
        ValuePtr out;
        try {
            out = Dispatch(toolName, toolArgs, isError);
        } catch (const std::exception& e) {
            return ToolResult(rid, std::string("工具异常: ") + e.what(), true);
        } catch (...) {
            return ToolResult(rid, "工具异常: unknown", true);
        }

        std::string text = out ? out->dump() : "null";
        return ToolResult(rid, text, isError);
    }

    if (isNotification) return "";
    return ErrorResp(rid, -32601, "Method not found: " + method);
}

} // namespace McpProto