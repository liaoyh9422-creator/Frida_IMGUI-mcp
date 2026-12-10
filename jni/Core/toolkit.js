/**
 * 通用 Unity IL2CPP 工具箱（JS 侧）
 *
 * 不依赖任何具体游戏。核心是四个通用算子：
 *   findClass / findByField / resolve / read / write / call
 *
 * 路径语法：
 *   Class                     类
 *   Class.staticField         静态字段
 *   Class.staticField.member  逐级下钻
 *   [n]                       数组下标
 *   .method()                 调用无参方法
 *
 * 示例：
 *   GameManager.BHFKHPKFDPP.mUserData.gold
 *   UserData.<gold>k__BackingField
 */

// ============================================================
// 全局索引：第一次调用时建立，之后复用
// ============================================================
// 跨脚本共享的状态（Hook 表、扫描结果必须存活于脚本切换）
globalThis.__SHARED = globalThis.__SHARED || {
    hooks: [],          // [{id, tag, path, addr, detach}]
    scanHits: [],       // [{address, read}]
    hookSeq: 0,

    // 结构化结果：记录本次脚本执行期间的读写调用
    trace: [],          // [{op, path, value?, ok, error?, at}]
    traceOn: true,
};

// 类索引也跨脚本复用 —— 每次重建要遍历 1.8 万个类，太慢
globalThis.__U = globalThis.__SHARED.index || {
    built: false,
    classes: [],
    byName: {},
    byFull: {},
};
globalThis.__SHARED.index = globalThis.__U;

function __uBuild() {
    if (__U.built) return;
    var asms = Il2Cpp.domain.assemblies;
    for (var i = 0; i < asms.length; i++) {
        var a = asms[i], cs;
        try { cs = a.image.classes; } catch (e) { continue; }
        for (var j = 0; j < cs.length; j++) {
            var c;
            try { c = cs[j]; } catch (e) { continue; }
            var n = '';
            try { n = c.name; } catch (e) { continue; }
            if (!n || n === '<Module>') continue;
            var ns = '';
            try { ns = c.namespace || ''; } catch (e) { }
            var full = (ns ? ns + '.' : '') + n;
            var idx = __U.classes.length;
            __U.classes.push({ name: n, fullName: full, ns: ns, assembly: a.name, cls: c });
            (__U.byName[n] = __U.byName[n] || []).push(idx);
            if (!(full in __U.byFull)) __U.byFull[full] = idx;
        }
    }
    __U.built = true;
    __U.count = __U.classes.length;
}

// ============================================================
// 查找
// ============================================================
function __uFindClass(name) {
    __uBuild();
    if (__U.byFull[name] !== undefined) return __U.classes[__U.byFull[name]];
    if (__U.byName[name] && __U.byName[name].length) {
        return __U.classes[__U.byName[name][0]];
    }
    return null;
}

function __uFindClassesByField(fieldName, typeHint) {
    __uBuild();
    var out = [];
    for (var i = 0; i < __U.classes.length; i++) {
        var e = __U.classes[i], fs;
        try { fs = e.cls.fields; } catch (err) { continue; }
        for (var k = 0; k < fs.length; k++) {
            var fn = '';
            try { fn = fs[k].name; } catch (err) { continue; }
            if (fn !== fieldName) continue;
            var tn = '';
            try { tn = fs[k].type.name; } catch (err) { }
            if (typeHint && tn.indexOf(typeHint) < 0) continue;
            out.push({ cls: e.name, fullName: e.fullName, assembly: e.assembly,
                       field: fn, type: tn });
        }
    }
    return out;
}

// ============================================================
// Obscured 类型支持
// 已确认算法：真实值 = hiddenValue ^ currentCryptoKey
// 结构：+0 hidden (UInt64)  +8 key (UInt64)
// ============================================================
function __uIsObscured(typeName) {
    return typeName && typeName.indexOf('Obscured') >= 0;
}

function __uReadObscured(ptr, is64) {
    try {
        if (is64) {
            var h = ptr.readU64();
            var k = ptr.add(8).readU64();
            return h.xor(k).toString();
        } else {
            var h32 = ptr.readU32();
            var k32 = ptr.add(4).readU32();
            return (h32 ^ k32).toString();
        }
    } catch (e) {
        return '<err:' + e.message + '>';
    }
}

function __uWriteObscured(ptr, is64, value) {
    try {
        if (is64) {
            var k = ptr.add(8).readU64();
            var v = uint64(String(value));
            ptr.writeU64(k.xor(v));
            return true;
        } else {
            var k32 = ptr.add(4).readU32();
            var v32 = parseInt(value) >>> 0;
            ptr.writeU32((k32 ^ v32) >>> 0);
            return true;
        }
    } catch (e) {
        return false;
    }
}

// ============================================================
// 路径解析：返回 { value, ptr, type }
// ============================================================

// ============================================================
// 辅助：路径切分 / 值解包 / 简单写入
// ============================================================


// ============================================================
// 内存扫描辅助
// ============================================================
function __uPatternOf(type, value) {
    if (type === 'i64' || type === 'u64') {
        // 8 字节小端
        var v = (typeof value === 'string') ? value : String(value);
        var hi = uint64(v).shr(32).and(0xFFFFFFFF).toString(16);
        var lo = uint64(v).and(0xFFFFFFFF).toString(16);
        function pad(x) { while (x.length < 8) x = '0' + x; return x; }
        var h = pad(lo), g = pad(hi);
        return h.match(/../g).reverse().join('') + g.match(/../g).reverse().join('');
    }
    if (type === 'i8') {
        var b = (parseInt(value) & 0xFF).toString(16);
        if (b.length < 2) b = '0' + b;
        return b;
    }
    if (type === 'f32') {
        var buf = Memory.alloc(4);
        buf.writeFloat(parseFloat(value));
        return buf.readByteArray(4).toUpperCase().split('').map(function(c){
            return c.charCodeAt(0).toString(16);
        }).join('');
    }
    if (type === 'f64') {
        var buf8 = Memory.alloc(8);
        buf8.writeDouble(parseFloat(value));
        return buf8.readByteArray(8).toUpperCase().split('').map(function(c){
            return c.charCodeAt(0).toString(16);
        }).join('');
    }
    // i32 / u32
    var n = parseInt(value) >>> 0;
    var hex = n.toString(16);
    while (hex.length < 8) hex = '0' + hex;
    return hex.match(/../g).reverse().join('');
}

function __uReadAt(a, type) {
    try {
        switch (type) {
            case 'i8':  return a.readS8();
            case 'i32': return a.readS32();
            case 'u32': return a.readU32();
            case 'i64': return a.readS64().toString();
            case 'u64': return a.readU64().toString();
            case 'f32': return a.readFloat();
            case 'f64': return a.readDouble();
        }
    } catch (e) { return '<err>'; }
    return null;
}

function __uWriteAt(a, value, type) {
    switch (type) {
        case 'i8':  a.writeS8(parseInt(value)); break;
        case 'i32': a.writeS32(parseInt(value)); break;
        case 'u32': a.writeU32(parseInt(value) >>> 0); break;
        case 'i64': a.writeS64(int64(String(value))); break;
        case 'u64': a.writeU64(uint64(String(value))); break;
        case 'f32': a.writeFloat(parseFloat(value)); break;
        case 'f64': a.writeDouble(parseFloat(value)); break;
        default: throw new Error('bad type: ' + type);
    }
}

/** 把 'A.b.c' 切成 { parent:'A.b', field:'c' }，正确处理 <x>k__BackingField */
function __uSplitPath(path) {
    if (!path || path.indexOf('.') < 0) return null;
    var depth = 0;
    var lastDot = -1;
    for (var i = 0; i < path.length; i++) {
        var ch = path[i];
        if (ch === '<') depth++;
        else if (ch === '>') depth--;
        else if (ch === '.' && depth === 0) lastDot = i;
    }
    if (lastDot <= 0 || lastDot >= path.length - 1) return null;
    return { parent: path.substring(0, lastDot), field: path.substring(lastDot + 1) };
}

/** 把 bridge 返回值转成可序列化的 JS 值 */
function __uUnwrap(v, typeName) {
    if (v === null || v === undefined) return null;

    // Obscured：解密
    if (__uIsObscured(typeName)) {
        try {
            var is64 = typeName.indexOf('Long') >= 0;
            return __uReadObscured(v.handle, is64);
        } catch (e) {
            return '<err:' + e.message + '>';
        }
    }

    // 基本类型
    if (typeof v !== 'object') return v;

    // Unity 字符串
    if (typeName === 'System.String' || typeName === 'String') {
        try { return v.value; } catch (e) { }
    }

    // 数组
    if (typeName.indexOf('[]') >= 0 || typeName.indexOf('List') >= 0) {
        try {
            var els = v.elements;
            var out = [];
            for (var i = 0; i < els.length && i < 500; i++) {
                var et = __uTypeOf(els[i]);
                out.push(__uUnwrap(els[i], et));
            }
            return { __array: true, length: els.length, items: out };
        } catch (e) { }
    }

    // 枚举 / 值类型
    if (v.value !== undefined) {
        try { return v.value; } catch (e) { }
    }

    // 对象：返回句柄
    try { return { __object: true, type: typeName, handle: v.handle.toString() }; } catch (e) { }

    return null;
}

/** 非 Obscured 类型的内存直写 */
function __uWriteSimple(fobj, typeName, value) {
    var p = fobj.handle;
    if (typeName === 'System.Int32' || typeName === 'System.UInt32') p.writeS32(parseInt(value));
    else if (typeName === 'System.Int64') p.writeS64(int64(String(value)));
    else if (typeName === 'System.UInt64') p.writeU64(uint64(String(value)));
    else if (typeName === 'System.Single') p.writeFloat(parseFloat(value));
    else if (typeName === 'System.Double') p.writeDouble(parseFloat(value));
    else if (typeName === 'System.Boolean') p.writeU8(value ? 1 : 0);
    else if (typeName === 'System.Byte') p.writeU8(parseInt(value) & 0xFF);
    else throw new Error('unsupported type: ' + typeName);
}

/** 按字段类型直接写内存 */
// ============================================================
// 原生对象操作：指针 ↔ 可读对象
// ============================================================

/** 把裸指针包装成 il2cpp 对象 */
function __uObj(handle) {
    if (handle === null || handle === undefined) return null;
    try {
        var p = (typeof handle === 'string') ? ptr(handle) : handle;
        return new Il2Cpp.Object(p);
    } catch (e) {
        return null;
    }
}

// ============================================================
// 地址 → 方法名（用于 backtrace 符号化）
// ============================================================

/** 把绝对地址转成 Class.Method 或模块+偏移 */
function __uAddrToName(addr) {
    try {
        var p = (typeof addr === 'string') ? ptr(addr) : addr;

        // 1) Frida 符号
        try {
            var ds = DebugSymbol.fromAddress(p);
            if (ds && ds.name) return ds.name + (ds.moduleName ? ' @' + ds.moduleName : '');
        } catch (e) { }

        // 2) 模块
        var mod = Process.findModuleByAddress(p);
        if (!mod) return p.toString();

        // 3) il2cpp RVA 索引（首次构建，之后 O(log n) 查找）
        if (mod.name.indexOf('libil2cpp') >= 0 && typeof __U !== 'undefined' && __U.classes) {
            if (!__SHARED.rvaIndex) {
                // 构建 RVA → 方法名 的排序索引
                var idx = [];
                for (var i = 0; i < __U.classes.length; i++) {
                    var e = __U.classes[i];
                    var ms;
                    try { ms = e.cls.methods; } catch (x) { continue; }
                    for (var k = 0; k < ms.length; k++) {
                        var mr = 0;
                        try { mr = ms[k].relativeVirtualAddress >>> 0; } catch (x) { continue; }
                        if (mr === 0) continue;
                        var cn = '', mn = '';
                        try { cn = e.name; } catch (x) { }
                        try { mn = ms[k].name; } catch (x) { }
                        idx.push([mr, cn + '.' + mn]);
                    }
                }
                idx.sort(function (a, b) { return a[0] - b[0]; });
                __SHARED.rvaIndex = idx;
            }

            var arr = __SHARED.rvaIndex;
            var rva = p.sub(mod.base).toNumber();

            // 二分找 <= rva 的最后一个
            var lo = 0, hi = arr.length - 1, best = -1;
            while (lo <= hi) {
                var mid = (lo + hi) >> 1;
                if (arr[mid][0] <= rva) { best = mid; lo = mid + 1; }
                else hi = mid - 1;
            }

            if (best >= 0) {
                var delta = rva - arr[best][0];
                if (delta < 0x1000) {   // 方法体内
                    return arr[best][1] + (delta ? '+0x' + delta.toString(16) : '');
                }
            }
        }

        // 4) 退化
        return mod.name.replace(/^.*\//, '') + '+0x' + p.sub(mod.base).toString(16);
    } catch (e) {
        return String(addr);
    }
}

/** 把 handle 包装成 Il2Cpp.Array */
function __uArr(handle) {
    if (handle === null || handle === undefined) return null;
    try {
        var p = (typeof handle === 'string') ? ptr(handle) : handle;
        return new Il2Cpp.Array(p);
    } catch (e) {
        return null;
    }
}

/** 找元素类型对应的 Il2Cpp.Class */
function __uElemClass(typeName) {
    var prim = {
        'System.Int32': 'System.Int32', 'int': 'System.Int32',
        'System.Int64': 'System.Int64', 'long': 'System.Int64',
        'System.Single': 'System.Single', 'float': 'System.Single',
        'System.Double': 'System.Double', 'double': 'System.Double',
        'System.Boolean': 'System.Boolean', 'bool': 'System.Boolean',
        'System.Byte': 'System.Byte', 'byte': 'System.Byte',
        'System.String': 'System.String', 'string': 'System.String'
    };
    var full = prim[typeName] || typeName;

    // 统一走 __U 索引（含 mscorlib/System 等全部程序集）
    if (typeof __uBuild === 'function') __uBuild();

    // 1) 全名精确
    var e = __uFindClass(full);
    if (e && e.cls) return e.cls;

    // 2) 短名精确（System.Int32 → Int32）
    var shortName = full.indexOf('.') >= 0 ? full.substring(full.lastIndexOf('.') + 1) : full;
    e = __uFindClass(shortName);
    if (e && e.cls) return e.cls;

    return null;
}

/** 造 managed string（调用 System.String 参数时必需） */
function __uStr(text) {
    return Il2Cpp.string(String(text));
}

/** 值类型包装 */
function __uVal(handle, cls) {
    try {
        var p = (typeof handle === 'string') ? ptr(handle) : handle;
        return new Il2Cpp.ValueType(p, cls);
    } catch (e) {
        return null;
    }
}

/** 从「对象 + 字段偏移」直接读值（最可靠，不依赖 ValueType.handle） */
function __uReadByOffset(pobj, fieldName) {
    var fld = pobj.field(fieldName);
    var ftype = '';
    try { ftype = fld.type.name; } catch (e) { }
    var foff = -1;
    try { foff = fld.offset; } catch (e) { }

    if (foff < 0) {
        // 退化：直接用 bridge 的 value
        var v = fld.value;
        return { value: (v && v.value !== undefined) ? v.value : v, type: ftype };
    }

    var dataPtr = pobj.handle.add(foff);

    if (__uIsObscured(ftype)) {
        var is64 = ftype.indexOf('Long') >= 0;
        return { value: __uReadObscured(dataPtr, is64), type: ftype };
    }

    var raw = null;
    var t = ftype;
    try {
        if (t === 'System.Int32') raw = dataPtr.readS32();
        else if (t === 'System.UInt32') raw = dataPtr.readU32();
        else if (t === 'System.Int64') raw = dataPtr.readS64().toString();
        else if (t === 'System.UInt64') raw = dataPtr.readU64().toString();
        else if (t === 'System.Int16') raw = dataPtr.readS16();
        else if (t === 'System.UInt16') raw = dataPtr.readU16();
        else if (t === 'System.Byte' || t === 'System.SByte') raw = dataPtr.readU8();
        else if (t === 'System.Single') raw = dataPtr.readFloat();
        else if (t === 'System.Double') raw = dataPtr.readDouble();
        else if (t === 'System.Boolean') raw = dataPtr.readU8() !== 0;
    } catch (e) { }

    if (raw !== null) return { value: raw, type: ftype };

    // 引用类型：返回句柄描述
    try {
        var ov = pobj.field(fieldName).value;
        return { value: __uUnwrap(ov, ftype), type: ftype };
    } catch (e) {
        return { value: '<err>', type: ftype };
    }
}

/** 通过 Java 主线程调度执行方法调用 */
function __uCallOnMainThread(m, args, name) {
    var result = { done: false, value: null, error: null };

    try {
        var Runnable = Java.use('java.lang.Runnable');
        var r = Java.registerClass({
            name: 'fmcp.CallRunnable' + Date.now(),
            implements: [Runnable],
            methods: {
                run: function () {
                    try {
                        var v;
                        if (args.length === 0) v = m.invoke();
                        else v = m.invoke.apply(m, args);
                        result.value = (v === undefined || v === null) ? null : String(v);
                    } catch (e) {
                        result.error = e.message;
                    }
                    result.done = true;
                }
            }
        });

        var Looper = Java.use('android.os.Looper');
        var Handler = Java.use('android.os.Handler');
        var main = Looper.getMainLooper();
        var h = Handler.$new(main);
        h.post(r.$new());

        // 等最多 3 秒
        var t0 = Date.now();
        while (!result.done && Date.now() - t0 < 3000) {
            // 让出
        }
    } catch (e) {
        return { onMainThread: true, error: e.message };
    }

    return { onMainThread: true, done: result.done,
             value: result.value, error: result.error };
}

function __uWriteSimplePtr(p, typeName, value) {
    var t = typeName || '';
    if (t === 'System.Int32' || t === 'System.UInt32') p.writeS32(parseInt(value));
    else if (t === 'System.Int64') p.writeS64(int64(String(value)));
    else if (t === 'System.UInt64') p.writeU64(uint64(String(value)));
    else if (t === 'System.Int16') p.writeS16(parseInt(value));
    else if (t === 'System.UInt16') p.writeU16(parseInt(value));
    else if (t === 'System.Byte' || t === 'System.SByte') p.writeU8(parseInt(value) & 0xFF);
    else if (t === 'System.Single') p.writeFloat(parseFloat(value));
    else if (t === 'System.Double') p.writeDouble(parseFloat(value));
    else if (t === 'System.Boolean') p.writeU8(value ? 1 : 0);
    else if (t === 'System.IntPtr' || t === 'System.UIntPtr') p.writePointer(ptr(String(value)));
    else throw new Error('unsupported type: ' + t);
}

function __uTypeOf(v) {
    try { if (v && v.class && v.class.name) return v.class.name; } catch (e) { }
    try { if (v && v.type && v.type.name) return v.type.name; } catch (e) { }
    return '';
}

function __uClsOf(v) {
    try { if (v && v.class) return v.class; } catch (e) { }
    return null;
}

// ============================================================
// 宽松路径匹配：让 AI 不用记混淆名和后缀
// ============================================================

/** 从一组字段名里找最匹配的（忽略 <x>k__BackingField 包装） */
function __uMatchField(candidates, want) {
    if (!candidates || !candidates.length) return null;
    var w = String(want || '').toLowerCase();

    // 1) 精确
    for (var i = 0; i < candidates.length; i++) {
        if (candidates[i] === want) return candidates[i];
    }
    // 2) 包一层 <x>k__BackingField
    var backed = '<' + want + '>k__BackingField';
    for (var i = 0; i < candidates.length; i++) {
        if (candidates[i] === backed) return candidates[i];
    }
    // 3) 忽略大小写
    for (var i = 0; i < candidates.length; i++) {
        if (String(candidates[i]).toLowerCase() === w) return candidates[i];
    }
    // 4) 去掉 <>/k__BackingField 后比较
    var norm = function (x) {
        return String(x).replace(/^</, '').replace(/>k__BackingField$/, '').toLowerCase();
    };
    for (var i = 0; i < candidates.length; i++) {
        if (norm(candidates[i]) === w) return candidates[i];
    }
    // 5) 子串
    for (var i = 0; i < candidates.length; i++) {
        if (norm(candidates[i]).indexOf(w) >= 0) return candidates[i];
    }
    return null;
}

/** 取某个类的所有字段名 */
function __uFieldNames(cls) {
    var out = [];
    try {
        var fs = cls.fields;
        for (var i = 0; i < fs.length; i++) {
            try { out.push(fs[i].name); } catch (e) { }
        }
    } catch (e) { }
    return out;
}

/** 取某个类的所有方法名 */
function __uMethodNames(cls) {
    var out = [];
    try {
        var ms = cls.methods;
        for (var i = 0; i < ms.length; i++) {
            try { out.push(ms[i].name); } catch (e) { }
        }
    } catch (e) { }
    return out;
}

/** 找静态单例字段：类型名 == 类名的 static 字段 */
function __uFindSingletonField(cls, clsName) {
    try {
        var fs = cls.fields;
        for (var i = 0; i < fs.length; i++) {
            var st = false, tn = '';
            try { st = fs[i].isStatic; } catch (e) { continue; }
            if (!st) continue;
            try { tn = fs[i].type.name; } catch (e) { continue; }
            if (tn === clsName) return fs[i].name;
        }
    } catch (e) { }
    return null;
}

/** 生成候选提示，最多 12 个 */
function __uHint(list, limit) {
    if (!list || !list.length) return '';
    var n = Math.min(list.length, limit || 12);
    var out = [];
    for (var i = 0; i < n; i++) out.push(list[i]);
    return out.join(', ') + (list.length > n ? ' ...（共 ' + list.length + '）' : '');
}

/** 内部：强制按 Obscured 结构写入 */
function __uWriteRawImpl(path, value) {
    var loc = __uSplitPath(path);
    if (!loc) throw new Error('need Class.field syntax');
    var parent = __uResolve(loc.parent);
    if (!parent || parent.isClass) throw new Error('parent not writable');

    var pobj = parent.value;
    if (!pobj || !pobj.handle) throw new Error('parent has no handle');

    var clsOfP = __uClsOf(pobj);
    var availNames = clsOfP ? __uFieldNames(clsOfP) : [];
    var realField = __uMatchField(availNames, loc.field);
    if (!realField) throw new Error('field ' + loc.field + ' not found');

    var fld = pobj.field(realField);
    var ftype = '';
    try { ftype = fld.type.name; } catch (e) { }
    var foff = -1;
    try { foff = fld.offset; } catch (e) { }
    if (foff < 0) throw new Error('cannot get field offset');

    var is64 = ftype.indexOf('Long') >= 0;
    return __uWriteObscured(pobj.handle.add(foff), is64, value);
}

/** 记录一次操作到结构化追踪 */
function __uTrace(op, path, extra) {
    if (!__SHARED.traceOn) return;
    var e = { op: op, path: path };
    if (extra) {
        for (var k in extra) {
            if (extra.hasOwnProperty(k)) e[k] = extra[k];
        }
    }
    __SHARED.trace.push(e);
    if (__SHARED.trace.length > 500) __SHARED.trace.shift();
}

/** 取出并清空追踪记录 */
function __uTakeTrace() {
    var t = __SHARED.trace.slice();
    __SHARED.trace.length = 0;
    return t;
}

function __uResolve(path, opts) {
    __uBuild();
    opts = opts || {};

    var parts = [];
    var cur = '';
    var depth = 0;
    for (var i = 0; i < path.length; i++) {
        var ch = path[i];
        if (ch === '<') depth++;
        else if (ch === '>') depth--;
        if (ch === '.' && depth === 0 && cur !== '') { parts.push(cur); cur = ''; }
        else if (ch === '.' && depth === 0) { /* 跳过连续点 */ }
        else cur += ch;
    }
    if (cur) parts.push(cur);
    if (!parts.length) throw new Error('empty path');

    // ---- 类 ----
    var entry = __uFindClass(parts[0]);
    if (!entry) {
        var hint = [];
        var q = String(parts[0]).toLowerCase();
        for (var i = 0; i < __U.classes.length && hint.length < 12; i++) {
            if (__U.classes[i].name.toLowerCase().indexOf(q) >= 0) hint.push(__U.classes[i].name);
        }
        throw new Error('class not found: ' + parts[0] +
                        (hint.length ? ' | 候选: ' + __uHint(hint) : ''));
    }

    var node = { value: null, type: entry.fullName, isClass: true, cls: entry.cls };

    for (var pi = 1; pi < parts.length; pi++) {
        var seg = parts[pi];
        if (!seg) continue;

        // ---- 数组下标 ----
        var mArr = seg.match(/^\[(\d+)\]$/);
        if (mArr) {
            if (node.isClass) throw new Error('cannot index a class: ' + path);
            var idx = parseInt(mArr[1]);
            var elem = null;
            try { elem = node.value.elements[idx]; } catch (e) { }
            if (!elem) throw new Error('array index ' + idx + ' out of range');
            node = { value: elem, type: __uTypeOf(elem), isClass: false, cls: __uClsOf(elem) };
            continue;
        }

        // ---- 方法调用 ----
        var mCall = seg.match(/^(\w+)\(\)$/);
        if (mCall && !node.isClass) {
            var mname = mCall[1];
            var mn = __uMethodNames(node.cls || node.value.class);
            var realM = mname;
            if (mn.indexOf(mname) < 0) {
                var mm = __uMatchField(mn, mname);
                if (mm) realM = mm;
            }
            try {
                var v = node.value.method(realM).invoke();
                node = { value: v, type: __uTypeOf(v), isClass: false, cls: __uClsOf(v) };
            } catch (e) {
                throw new Error('call ' + mname + ' failed: ' + e.message +
                                (mn.length ? ' | 可用方法: ' + __uHint(mn) : ''));
            }
            continue;
        }

        // ---- 字段 ----
        var fieldName = seg;

        if (node.isClass) {
            // 静态字段解析
            var names = __uFieldNames(node.cls);

            // 1) 先按静态字段名匹配
            var real = null;
            for (var si = 0; si < names.length; si++) {
                var fobj = null;
                try { fobj = node.cls.field(names[si]); } catch (e) { continue; }
                var isStatic = false;
                try { isStatic = fobj.isStatic; } catch (e) { }
                if (!isStatic) continue;
                if (__uMatchField([names[si]], fieldName)) { real = names[si]; break; }
            }

            var fv = null;
            if (real) {
                try { fv = node.cls.field(real).value; } catch (e) { fv = null; }
                node = { value: fv, type: __uTypeOf(fv), isClass: false, cls: __uClsOf(fv) };
                continue;
            }

            // 2) 静态字段里没有 → 自动取单例实例，在实例上找
            var singletonName = __uFindSingletonField(node.cls, node.type);
            if (!singletonName) singletonName = __uFindSingletonField(node.cls, node.cls.name);

            if (singletonName) {
                var inst = null;
                try { inst = node.cls.field(singletonName).value; } catch (e) { inst = null; }
                if (inst) {
                    var instCls = __uClsOf(inst) || node.cls;
                    var instNames = __uFieldNames(instCls);
                    var realInst = __uMatchField(instNames, fieldName);
                    if (realInst) {
                        var iv = null;
                        try { iv = inst.field(realInst).value; } catch (e) { iv = null; }
                        node = { value: iv, type: __uTypeOf(iv), isClass: false, cls: __uClsOf(iv) };
                        continue;
                    }
                    // 实例上也没有 → 报错（给出实例字段）
                    throw new Error('field ' + fieldName + ' not found on ' + node.type +
                                    ' (通过单例 ' + singletonName + ')' +
                                    (instNames.length ? ' | 字段: ' + __uHint(instNames) : ''));
                }
            }

            throw new Error('static field ' + fieldName + ' not found on ' + node.type +
                            (names.length ? ' | 静态字段: ' + __uHint(names) : ''));
        } else {
            if (!node.value) throw new Error('null object before .' + fieldName);

            var cls2 = node.cls || (function () { try { return node.value.class; } catch (e) { return null; } })();
            var names2 = cls2 ? __uFieldNames(cls2) : [];
            var real2 = __uMatchField(names2, fieldName);

            var raw = null;
            if (real2) {
                try { raw = node.value.field(real2).value; } catch (e) {
                    throw new Error('field ' + real2 + ' read failed: ' + e.message);
                }
            } else {
                throw new Error('field ' + fieldName + ' not found' +
                                (node.type ? ' on ' + node.type : '') +
                                (names2.length ? ' | 字段: ' + __uHint(names2) : ''));
            }
            node = { value: raw, type: __uTypeOf(raw), isClass: false, cls: __uClsOf(raw) };
        }
    }
    return node;
}

// ============================================================
// 对外 API
// ============================================================
globalThis.U = {
    build: function () { __uBuild(); return { classes: __U.count }; },

    findClass: function (name) {
        var e = __uFindClass(name);
        if (!e) return null;
        return { name: e.name, fullName: e.fullName, ns: e.ns, assembly: e.assembly };
    },

    findClasses: function (query, limit) {
        __uBuild();
        var q = (query || '').toLowerCase();
        var out = [];
        for (var i = 0; i < __U.classes.length && out.length < (limit || 100); i++) {
            var e = __U.classes[i];
            if (q && e.fullName.toLowerCase().indexOf(q) < 0) continue;
            out.push({ name: e.name, fullName: e.fullName, assembly: e.assembly });
        }
        return out;
    },

    findFields: function (fieldName, typeHint) {
        return __uFindClassesByField(fieldName, typeHint);
    },

    /** 找单例：静态字段类型 == 自身类名 */
    findSingletons: function (filter) {
        __uBuild();
        var out = [];
        var q = (filter || '').toLowerCase();
        for (var i = 0; i < __U.classes.length; i++) {
            var e = __U.classes[i];
            if (q && e.name.toLowerCase().indexOf(q) < 0) continue;
            var fs;
            try { fs = e.cls.fields; } catch (err) { continue; }
            for (var k = 0; k < fs.length; k++) {
                var st = false, tn = '', fn = '';
                try { st = fs[k].isStatic; } catch (err) { }
                if (!st) continue;
                try { tn = fs[k].type.name; } catch (err) { }
                if (tn !== e.name) continue;
                try { fn = fs[k].name; } catch (err) { }
                out.push({ cls: e.name, fullName: e.fullName, field: fn });
            }
        }
        return out;
    },

    /** 读任意路径（Obscured 自动解密，结果进结构化追踪） */
    read: function (path) {
        try {
            var loc = __uSplitPath(path);

            // 有父对象 → 走偏移直读（最稳）
            if (loc) {
                try {
                    var parent = __uResolve(loc.parent);
                    if (parent && !parent.isClass && parent.value && parent.value.handle) {
                        var r = __uReadByOffset(parent.value, loc.field);
                        __uTrace('read', path, { value: r.value, type: r.type });
                        return r.value;
                    }
                } catch (e) { }
            }

            // 退化：整路径解析
            var node = __uResolve(path);
            if (!node || node.value === null || node.value === undefined) {
                __uTrace('read', path, { value: null, error: 'null' });
                return null;
            }
            var v = __uUnwrap(node.value, node.type);
            __uTrace('read', path, { value: v, type: node.type });
            return v;
        } catch (e) {
            __uTrace('read', path, { error: e.message });
            throw e;
        }
    },

    write: function (path, value) {
        try {
            return __uWriteImpl(path, value);
        } catch (e) {
            __uTrace('write', path, { value: value, ok: false, error: e.message });
            throw e;
        }
    },

    writeRaw: function (path, value) {
        var r = __uWriteRawImpl(path, value);
        __uTrace('writeRaw', path, { value: value, ok: r });
        return r;
    },

    __uWriteImpl: function (path, value, directObj) {
        var loc = __uSplitPath(path);
        if (!loc) throw new Error('need Class.field syntax');

        // 走「父对象 + 字段偏移」，这是唯一稳定的路径：
        // Il2Cpp.ValueType 包装的 handle 不是值类型数据本身
        var pobj;
        if (directObj) {
            pobj = directObj;
        } else {
            var parent = __uResolve(loc.parent);
            if (!parent || parent.isClass) throw new Error('parent not writable (static?)');
            pobj = parent.value;
        }
        if (!pobj || !pobj.handle) throw new Error('parent has no handle');

        // 取字段描述（含 offset / type）—— 宽松匹配字段名
        var clsOfP = __uClsOf(pobj);
        var availNames = clsOfP ? __uFieldNames(clsOfP) : [];
        var realField = __uMatchField(availNames, loc.field);
        if (!realField) {
            throw new Error('field ' + loc.field + ' not found' +
                            (availNames.length ? ' | 字段: ' + __uHint(availNames) : ''));
        }
        var fld = null;
        try { fld = pobj.field(realField); } catch (e) {
            throw new Error('field ' + realField + ' not found');
        }

        var ftype = '';
        try { ftype = fld.type.name; } catch (e) { }
        var foff = -1;
        try { foff = fld.offset; } catch (e) { }
        if (foff < 0) throw new Error('cannot get field offset');

        var dataPtr = pobj.handle.add(foff);

        // Obscured：重算 XOR
        if (__uIsObscured(ftype)) {
            var is64 = ftype.indexOf('Long') >= 0;
            if (__uWriteObscured(dataPtr, is64, value)) {
                return { ok: true, mode: 'obscured', type: ftype, offset: foff };
            }
            return { ok: false, mode: 'obscured', type: ftype, error: 'write failed' };
        }

        // 普通类型：按 size 直写
        var okRaw = false, rawErr = '';
        try { __uWriteSimplePtr(dataPtr, ftype, value); okRaw = true; }
        catch (e) { rawErr = e.message; }

        if (okRaw) return { ok: true, mode: 'raw', type: ftype, offset: foff };

        // 兜底：bridge setter
        try {
            pobj.field(realField).value = value;
            return { ok: true, mode: 'bridge', type: ftype, offset: foff };
        } catch (e2) {
            return { ok: false, mode: 'none', type: ftype, error: rawErr + ' | ' + e2.message };
        }
    },

/**
     * 调用方法
     * path 形如 'Class.staticField.mObj.methodName'
     * args 是 JS 值数组
     */
    /**
     * 调用方法
     * @param path  Class.singleton.method 或 Class.staticMethod
     * @param args  参数数组
     * @param opts  { onMainThread: true } 走 Java 主线程调度
     */
    call: function (path, args, opts) {
        var loc = __uSplitPath(path);
        if (!loc) throw new Error('need ...method syntax');

        args = args || [];
        opts = opts || {};

        var parent = __uResolve(loc.parent);
        if (!parent) throw new Error('parent not resolvable');

        var target = parent.isClass ? parent.cls : parent.value;
        var m = target.method(loc.field);

        if (opts.onMainThread) {
            return __uCallOnMainThread(m, args, loc.field);
        }

        var ret;
        if (args.length === 0) ret = m.invoke();
        else ret = m.invoke.apply(m, args);

        return __uUnwrap(ret, __uTypeOf(ret));
    },

    /**
     * 按模块偏移直接调 Native 函数（不走 il2cpp 反射）
     * @param opts {
     *   module:    模块名，默认 libil2cpp.so
     *   offset:    模块内偏移，如 0x1234
     *   address:   绝对地址（优先于 offset）
     *   retType:   返回类型，默认 void
     *   argTypes:  参数类型数组，如 ["int","pointer"]
     *   argValues: 参数值数组
     *   callCount: 调用次数，默认 1
     *   interval:  间隔 ms，默认 0
     * }
     */
    nativeCall: function (opts) {
        opts = opts || {};
        var modName = opts.module || 'libil2cpp.so';
        var retType = opts.retType || 'void';
        var argTypes = opts.argTypes || [];
        var argValues = opts.argValues || [];
        var callCount = opts.callCount || 1;
        var interval = opts.interval || 0;

        var addr;
        if (opts.address) {
            addr = ptr(opts.address);
        } else {
            if (opts.offset === undefined || opts.offset === null) {
                throw new Error('need address or offset');
            }
            var mod = Process.findModuleByName(modName);
            if (!mod) throw new Error('module not found: ' + modName);
            addr = mod.base.add(ptr(opts.offset));
        }

        // 参数值转换
        var conv = [];
        for (var i = 0; i < argValues.length; i++) {
            var t = argTypes[i] || 'pointer';
            var v = argValues[i];
            if (t === 'pointer' || t === 'void*') conv.push(ptr(String(v)));
            else if (t === 'int') conv.push(parseInt(v));
            else if (t === 'uint') conv.push(parseInt(v) >>> 0);
            else if (t === 'long') conv.push(int64(String(v)));
            else if (t === 'float') conv.push(parseFloat(v));
            else if (t === 'double') conv.push(parseFloat(v));
            else conv.push(ptr(String(v)));
        }

        var fn;
        try {
            fn = new NativeFunction(addr, retType, argTypes);
        } catch (e) {
            throw new Error('NativeFunction failed: ' + e.message);
        }

        var results = [];
        for (var n = 0; n < callCount; n++) {
            try {
                var r = fn.apply(null, conv);
                results.push({ n: n + 1, ok: true,
                               ret: (r === undefined) ? null : r.toString() });
            } catch (e) {
                results.push({ n: n + 1, ok: false, error: e.message });
                break;
            }
            if (interval > 0 && n < callCount - 1) {
                // 同步等待（Frida 里用忙等，简单可靠）
                var t0 = Date.now();
                while (Date.now() - t0 < interval) { }
            }
        }

        return { address: addr.toString(), calls: results };
    },

    /** 列出某个类的全部方法签名 */
    methods: function (className) {
        var e = __uFindClass(className);
        if (!e) return null;
        var ms;
        try { ms = e.cls.methods; } catch (err) { return []; }
        var out = [];
        for (var i = 0; i < ms.length; i++) {
            var o = { name: '' };
            try { o.name = ms[i].name; } catch (err) { continue; }
            try { o.static = ms[i].isStatic; } catch (err) { }
            try { o.params = ms[i].parameterCount; } catch (err) { }
            try { o.returnType = ms[i].returnType.name; } catch (err) { }
            try { o.rva = ms[i].relativeVirtualAddress; } catch (err) { }
            out.push(o);
        }
        return out;
    },

    // ============================================================
    // Hook：拦截方法调用，抓参数
    // 状态存在 globalThis.__SHARED，跨脚本存活
    // ============================================================
    get hooks() { return __SHARED.hooks; },

    /**
     * 挂 Hook
     * @param path      'Class.method' 或 'Class.singleton.method'
     * @param opts      { onEnter: 'params'|'backtrace'|'none', onLeave: bool, keep: bool }
     * @param tag       日志标签
     * @returns { ok, id, addr, tag }
     */
    hook: function (path, opts, tag) {
        opts = opts || {};
        tag = tag || ('hook_' + (U.hooks.length + 1));

        var loc = __uSplitPath(path);
        if (!loc) throw new Error('need Class.method syntax');

        var entry = __uFindClass(loc.parent);
        if (!entry) throw new Error('class not found: ' + loc.parent);

        var m;
        try { m = entry.cls.method(loc.field); } catch (e) {
            throw new Error('method ' + loc.field + ' not found on ' + loc.parent);
        }

        var addr = m.virtualAddress;
        var id = ++__SHARED.hookSeq;

        var listener = Interceptor.attach(addr, {
            onEnter: function (args) {
                var line = '[' + tag + '] enter';
                try {
                    var pc = 0;
                    try { pc = m.parameterCount; } catch (e) { }
                    var pieces = [];
                    for (var i = 0; i < pc && i < 8; i++) {
                        var v;
                        try {
                            // 指针参数尝试解成对象信息
                            if (typeof opts.resolvePtr === 'function') {
                                v = opts.resolvePtr(args[i], i) || args[i].toString();
                            } else {
                                v = args[i].toString();
                            }
                        } catch (e) { v = '?'; }
                        pieces.push('a' + i + '=' + v);
                    }
                    line += ' @' + this.returnAddress + ' ' + pieces.join(' ');

                    // 调用栈回溯
                    if (opts.backtrace) {
                        var depth = typeof opts.backtrace === 'number' ? opts.backtrace : 6;
                        try {
                            var bt = Thread.backtrace(this.context, Backtracer.ACCURATE);
                            var frames = [];
                            for (var k = 0; k < bt.length && k < depth; k++) {
                                var nm = '';
                                try { nm = __uAddrToName(bt[k]); }
                                catch (e4) { nm = bt[k].toString() + '(sym-err)'; }
                                frames.push(nm);
                            }
                            line += '\n    <- ' + frames.join('\n    <- ');
                        } catch (e3) {
                            line += ' [backtrace failed: ' + (e3 && e3.message ? e3.message : String(e3)) + ']';
                        }
                    }
                } catch (e) {
                    line += ' <' + e.message + '>';
                }
                console.log(line);
                this.__t = tag;
            },
            onLeave: function (retval) {
                if (opts.onLeave === false) return;
                var v = '?';
                try { v = retval.toString(); } catch (e) { }
                console.log('[' + tag + '] leave ret=' + v);
            }
        });

        var rec = { id: id, tag: tag, path: path, addr: addr.toString(), listener: listener,
                    detach: function () { try { listener.detach(); } catch (e) { } } };
        __SHARED.hooks.push(rec);
        return { ok: true, id: id, addr: addr.toString(), tag: tag,
                 params: (function () { try { return m.parameterCount; } catch (e) { return -1; } })() };
    },

    /** 移除 Hook */
    unhook: function (id) {
        if (id === 0 || id === undefined) {
            var n = __SHARED.hooks.length;
            while (__SHARED.hooks.length) __SHARED.hooks.pop().detach();
            return { ok: true, removed: 'all', count: n };
        }
        for (var i = 0; i < __SHARED.hooks.length; i++) {
            if (__SHARED.hooks[i].id === id) {
                __SHARED.hooks[i].detach();
                __SHARED.hooks.splice(i, 1);
                return { ok: true, removed: id };
            }
        }
        return { ok: false, error: 'no such hook: ' + id };
    },

    /** 列出所有 Hook */
    listHooks: function () {
        var out = [];
        for (var i = 0; i < __SHARED.hooks.length; i++) {
            var h = __SHARED.hooks[i];
            out.push({ id: h.id, tag: h.tag, path: h.path, addr: h.addr });
        }
        return out;
    },

    // ============================================================
    // 内存扫描
    // ============================================================

    /** 扫描结果缓存（跨脚本存活） */
    get scanHits() { return __SHARED.scanHits; },
    set scanHits(v) { __SHARED.scanHits = v; },

    /**
     * 按值扫描内存
     * @param value      目标值（字符串形式）
     * @param opts       { type: 'i32'|'i64'|'f32'|'f64'|'u32'|'u64', max: 200, ranges: 'rw'|'all' }
     */
    scan: function (value, opts) {
        opts = opts || {};
        var type = opts.type || 'i32';
        var max = opts.max || 200;

        var pattern;
        var sv = String(value);
        switch (type) {
            case 'i8':  pattern = Math.abs(parseInt(sv)) & 0xFF; break;
            case 'i32': case 'u32': pattern = parseInt(sv); break;
            case 'i64': case 'u64': pattern = sv; break;
            case 'f32': pattern = parseFloat(sv); break;
            case 'f64': pattern = parseFloat(sv); break;
            default: throw new Error('bad type: ' + type);
        }

        var ranges = [];
        var all = Process.enumerateRanges('r--');
        for (var i = 0; i < all.length; i++) {
            var r = all[i];
            if (r.protection !== 'rw-' && r.protection !== 'rwx') continue;
            ranges.push(r);
        }

        var hits = [];
        for (var i = 0; i < ranges.length && hits.length < max; i++) {
            try {
                var found = Memory.scanSync(ranges[i].base, ranges[i].size, __uPatternOf(type, pattern));
                for (var k = 0; k < found.length && hits.length < max; k++) {
                    var a = found[k].address;
                    hits.push({ address: a.toString(),
                                read: __uReadAt(a, type) });
                }
            } catch (e) { }
        }
        __SHARED.scanHits = hits;
        return { count: hits.length, type: type, value: sv, hits: hits.slice(0, 50) };
    },

    /** 再次过滤已扫描到的结果（数值变化后缩小范围） */
    refine: function (value, opts) {
        opts = opts || {};
        var type = opts.type || 'i32';
        var out = [];
        var prev = __SHARED.scanHits;
        for (var i = 0; i < prev.length; i++) {
            var h = prev[i];
            var a = ptr(h.address);
            var cur = __uReadAt(a, type);
            if (String(cur) === String(value)) out.push({ address: h.address, read: cur });
        }
        __SHARED.scanHits = out;
        return { count: out.length, type: type, hits: out.slice(0, 50) };
    },

    /** 列出缓存中的扫描结果 */
    hits: function () {
        var h = __SHARED.scanHits;
        return { count: h.length, hits: h.slice(0, 100) };
    },

    /** 写内存地址 */
    poke: function (address, value, type) {
        var a = ptr(address);
        __uWriteAt(a, value, type || 'i32');
        return { ok: true, address: address, value: String(value), type: type || 'i32' };
    },

    // ============================================================
    // 原生对象与字符串
    // ============================================================

    /** 把裸指针包装成可读对象 */
    obj: function (handle) { return __uObj(handle); },

    /** 造 managed string（调用 System.String 参数时用） */
    str: function (text) { return __uStr(text); },

    /** 值类型包装 */
    val: function (handle, cls) { return __uVal(handle, cls); },

    /**
     * 从裸指针直接读字段
     * @param handle 对象指针
     * @param field  字段名（宽松匹配）
     */
    readAt: function (handle, field) {
        try {
            var o = __uObj(handle);
            if (!o) throw new Error('cannot wrap handle: ' + handle);
            var cls = null;
            try { cls = o.class; } catch (e) { }
            var names = cls ? __uFieldNames(cls) : [];
            var real = __uMatchField(names, field);
            if (!real) {
                throw new Error('field ' + field + ' not found' +
                                (names.length ? ' | 字段: ' + __uHint(names) : ''));
            }
            var r = __uReadByOffset(o, real);
            __uTrace('readAt', String(handle) + '.' + field, { value: r.value, type: r.type });
            return r.value;
        } catch (e) {
            __uTrace('readAt', String(handle) + '.' + field, { error: e.message });
            throw e;
        }
    },

    /**
     * 从裸指针直接写字段
     */
    writeAt: function (handle, field, value) {
        try {
            var o = __uObj(handle);
            if (!o) throw new Error('cannot wrap handle: ' + handle);
            var cls = null;
            try { cls = o.class; } catch (e) { }
            var names = cls ? __uFieldNames(cls) : [];
            var real = __uMatchField(names, field);
            if (!real) throw new Error('field ' + field + ' not found');
            // 复用 write 的偏移写入逻辑
            return __uWriteImpl(field, value, o);
        } catch (e) {
            __uTrace('writeAt', String(handle) + '.' + field, { error: e.message });
            throw e;
        }
    },

    /**
     * 枚举某个类的所有实例（扫描 GC 堆）
     * 注意：frida-il2cpp-bridge 0.14 没有 instances，
     * 这里走 Il2Cpp.gc.choose / 单例兜底。
     */
    instances: function (className, limit) {
        limit = limit || 50;
        var e = __uFindClass(className);
        if (!e) throw new Error('class not found: ' + className);

        // 1) 先找单例
        var single = __uFindSingletonField(e.cls, e.name);
        if (single) {
            var inst = null;
            try { inst = e.cls.field(single).value; } catch (x) { }
            if (inst) {
                return { source: 'singleton:' + single, count: 1,
                         items: [{ handle: inst.handle.toString() }] };
            }
        }

        // 2) 扫 GC
        var gcErr = '';
        try {
            if (Il2Cpp.gc && typeof Il2Cpp.gc.choose === 'function') {
                var out = [];
                var it = Il2Cpp.gc.choose(e.cls);
                it.forEach(function (o) {
                    if (out.length < limit) {
                        var h = '';
                        try { h = o.handle.toString(); } catch (x) { }
                        if (h) out.push({ handle: h });
                    }
                });
                if (out.length > 0) {
                    return { source: 'gc', count: out.length, items: out };
                }
            } else {
                gcErr = 'Il2Cpp.gc.choose 不可用';
            }
        } catch (x) {
            gcErr = x.message;
        }

        // 3) 兜底：从已知单例的字段里找该类型的引用
        try {
            var found = [];
            var seen = {};
            for (var i = 0; i < __U.classes.length && found.length < limit; i++) {
                var ce = __U.classes[i];
                var singleField = __uFindSingletonField(ce.cls, ce.name);
                if (!singleField) continue;
                var holder = null;
                try { holder = ce.cls.field(singleField).value; } catch (x) { continue; }
                if (!holder) continue;

                var hcls = __uClsOf(holder);
                var hnames = hcls ? __uFieldNames(hcls) : [];
                for (var k = 0; k < hnames.length; k++) {
                    var v = null;
                    try { v = holder.field(hnames[k]).value; } catch (x) { continue; }
                    if (!v) continue;
                    var tn = __uTypeOf(v);
                    if (tn !== e.name && tn !== e.fullName) continue;
                    var hh = '';
                    try { hh = v.handle.toString(); } catch (x) { continue; }
                    if (!hh || seen[hh]) continue;
                    seen[hh] = 1;
                    found.push({ handle: hh, via: ce.name + '.' + hnames[k] });
                    if (found.length >= limit) break;
                }
            }
            if (found.length > 0) {
                return { source: 'field-scan', count: found.length, items: found };
            }
        } catch (x) { }

        return { source: 'none', count: 0, items: [],
                 note: '无单例、GC 扫描为空' + (gcErr ? '（' + gcErr + '）' : '') };
    },

    // ============================================================
    // 数组操作
    // ============================================================

    arr: {
        /** 数组长度 */
        len: function (handle) {
            var a = __uArr(handle);
            if (!a) throw new Error('cannot wrap array: ' + handle);
            return a.length;
        },

        /** 读第 i 个元素（自动解包 Obscured） */
        get: function (handle, index) {
            var a = __uArr(handle);
            if (!a) throw new Error('cannot wrap array: ' + handle);
            var v = a.get(index);
            var t = '';
            try { t = a.elementType.name; } catch (e) { }
            return __uUnwrap(v, t);
        },

        /** 写第 i 个元素 */
        set: function (handle, index, value) {
            var a = __uArr(handle);
            if (!a) throw new Error('cannot wrap array: ' + handle);
            a.set(index, value);
            return true;
        },

        /** 全部元素（最多 limit 个） */
        all: function (handle, limit) {
            var a = __uArr(handle);
            if (!a) throw new Error('cannot wrap array: ' + handle);
            limit = limit || 100;
            var out = [];
            var n = Math.min(a.length, limit);
            var t = '';
            try { t = a.elementType.name; } catch (e) { }
            for (var i = 0; i < n; i++) out.push(__uUnwrap(a.get(i), t));
            return { length: a.length, items: out };
        },

        /**
         * 创建新数组
         * @param type 元素类型名，如 'System.Int32'
         * @param init 初始值数组（可空，只给长度）
         */
        create: function (type, init) {
            var cls = __uElemClass(type);
            if (!cls) throw new Error('element class not found: ' + type);
            var v = (typeof init === 'number') ? init : (init || []);
            var a = Il2Cpp.array(cls, v);
            return a.handle.toString();
        }
    },

    // ============================================================
    // 装箱 / 委托
    // ============================================================

    /**
     * 装箱：把 JS 值包成 object
     * @param value 值
     * @param type  类型名，如 'System.Int32'
     */
    boxed: function (value, type) {
        var t = type || 'int32';

        // bridge 的 Il2Cpp.boxed(value, fridaType) 接受的是 Frida 类型名，
        // 不是 .NET 类型名。这里做双向映射。
        var toFrida = {
            'System.SByte': 'int8',   'sbyte': 'int8',   'int8': 'int8',
            'System.Byte': 'uint8',   'byte': 'uint8',   'uint8': 'uint8',
            'System.Int16': 'int16',  'short': 'int16',  'int16': 'int16',
            'System.UInt16': 'uint16','ushort': 'uint16','uint16': 'uint16',
            'System.Int32': 'int32',  'int': 'int32',    'int32': 'int32',
            'System.UInt32': 'uint32','uint': 'uint32',  'uint32': 'uint32',
            'System.Int64': 'int64',  'long': 'int64',   'int64': 'int64',
            'System.UInt64': 'uint64','ulong': 'uint64', 'uint64': 'uint64',
            'System.Char': 'char',    'char': 'char',
            'System.IntPtr': 'intptr','intptr': 'intptr',
            'System.UIntPtr': 'uintptr','uintptr': 'uintptr',
            'System.Single': 'float', 'float': 'float',
            'System.Double': 'double','double': 'double',
            'System.Boolean': 'bool', 'bool': 'bool'
        };

        var ft = toFrida[t];
        if (!ft) {
            // 不是基元类型 → 尝试按对象类型装箱（bridge 也支持 object 类）
            throw new Error('boxed 只支持基元类型，收到: ' + t +
                            ' | 可用: ' + Object.keys(toFrida).filter(function(k){
                                return k.indexOf('System.') === 0; }).join(', '));
        }

        // 值转换
        var v = value;
        if (ft === 'float' || ft === 'double') {
            v = parseFloat(String(value));
            if (isNaN(v)) throw new Error('cannot convert to ' + ft + ': ' + value);
        } else if (ft === 'bool') {
            var sv = String(value).toLowerCase();
            v = (sv === 'true' || sv === '1');
        } else if (ft === 'int64' || ft === 'uint64') {
            v = ft === 'int64' ? int64(String(value)) : uint64(String(value));
        } else if (ft === 'intptr' || ft === 'uintptr') {
            v = ptr(String(value));
        } else if (ft === 'char') {
            v = String(value).charCodeAt(0);
        } else {
            v = parseInt(String(value), 10);
            if (isNaN(v)) throw new Error('cannot convert to ' + ft + ': ' + value);
        }

        var b = Il2Cpp.boxed(v, ft);
        return b.handle ? b.handle.toString() : String(b);
    },

    /**
     * 从 native 函数地址造委托
     * @param addr          函数地址（字符串或指针）
     * @param delegateClass 委托类型名，如 'System.Action'
     */
    delegate: function (addr, delegateClass) {
        var cls = __uElemClass(delegateClass);
        if (!cls) throw new Error('delegate class not found: ' + delegateClass);
        var fn = NativeFunction ?
            new NativeFunction(ptr(String(addr)), 'void', []) : null;
        if (!fn) throw new Error('NativeFunction unavailable');
        var d = Il2Cpp.delegate(fn, cls);
        return d.handle ? d.handle.toString() : d;
    },

    // ============================================================
    // 类详情（增强版 dump）
    // ============================================================

    /**
     * 详细类信息：父类链、接口、字段、方法、属性
     * @param className  类名
     * @param opts       { fields:true, methods:true, parents:true, interfaces:true }
     */
    describe: function (className, opts) {
        opts = opts || {};
        var wantFields = opts.fields !== false;
        var wantMethods = opts.methods !== false;
        var wantParents = opts.parents !== false;
        var wantIfaces = opts.interfaces !== false;

        try {
            var e = __uFindClass(className);
            if (!e) throw new Error('class not found: ' + className);

            var out = {
                name: e.fullName,
                assembly: e.assembly,
                namespace: e.ns || ''
            };

            // ---- 父类链 ----
            if (wantParents) {
                var chain = [];
                var cur = e.cls;
                var guard = 0;
                while (cur && guard++ < 20) {
                    var pn = '';
                    try { pn = cur.name; } catch (x) { break; }
                    chain.push(pn);
                    try { cur = cur.parent; } catch (x) { break; }
                    if (cur && cur.handle.isNull()) break;
                }
                out.parents = chain;
            }

            // ---- 接口 ----
            if (wantIfaces) {
                var ifaces = [];
                try {
                    var ic = e.cls.interfaces;
                    for (var i = 0; i < ic.length; i++) {
                        var iname = '';
                        try { iname = ic[i].name; } catch (x) { continue; }
                        ifaces.push(iname);
                    }
                } catch (x) { }
                out.interfaces = ifaces;
            }

            // ---- 类型标志 ----
            try { out.isEnum = e.cls.isEnum; } catch (x) { }
            try { out.isValueType = e.cls.isValueType; } catch (x) { }
            try { out.isAbstract = e.cls.isAbstract; } catch (x) { }
            try { out.instanceSize = e.cls.instanceSize; } catch (x) { }

            // ---- 字段 ----
            if (wantFields) {
                var fs = __uFieldNames(e.cls);
                var fdetail = [];
                for (var k = 0; k < fs.length; k++) {
                    var fd = { name: fs[k] };
                    try {
                        var fo = e.cls.field(fs[k]);
                        try { fd.type = fo.type.name; } catch (x) { }
                        try { fd.offset = fo.offset; } catch (x) { }
                        try { fd.isStatic = fo.isStatic; } catch (x) { }
                    } catch (x) { }
                    fdetail.push(fd);
                }
                out.fieldCount = fdetail.length;
                out.fields = fdetail;
            }

            // ---- 方法 ----
            if (wantMethods) {
                var ms = [];
                try { ms = e.cls.methods; } catch (x) { }
                var mdetail = [];
                for (var j = 0; j < ms.length; j++) {
                    var md = { name: '' };
                    try { md.name = ms[j].name; } catch (x) { continue; }
                    try { md.params = ms[j].parameterCount; } catch (x) { }
                    try { md.rva = '0x' + (ms[j].relativeVirtualAddress >>> 0).toString(16); } catch (x) { }
                    try { md.isStatic = ms[j].isStatic; } catch (x) { }
                    try { md.returnType = ms[j].returnType.name; } catch (x) { }
                    mdetail.push(md);
                }
                out.methodCount = mdetail.length;
                out.methods = mdetail;
            }

            return out;
        } catch (e) {
            return { error: e.message };
        }
    },

    // ============================================================
    // 交叉引用（找谁调用了某个方法）
    // ============================================================

    /**
     * 扫描 .text 中的 BL 指令，找出调用目标方法的位置
     *
     * ARM64 BL 编码：
     *   31..26 = 100101
     *   25..0  = imm26 (偏移 / 4，符号扩展到 28 位)
     *
     * @param path      目标方法路径 Class.Method
     * @param method    'il2cpp'（只扫 libil2cpp.so）或 true（全进程）
     * @param limit     最多返回多少条
     */
    xref: function (path, limit) {
        limit = limit || 50;
        try {
            // ---- 1) 解析目标方法地址 ----
            var loc = __uSplitPath(path);
            if (!loc) throw new Error('need Class.Method');

            var entry = __uFindClass(loc.parent);
            if (!entry) throw new Error('class not found: ' + loc.parent);

            var m = null;
            try { m = entry.cls.method(loc.field); } catch (e) {
                throw new Error('method not found: ' + loc.field);
            }

            var targetAddr = m.virtualAddress;
            // 解跳板
            if (targetAddr.readU32() === 0x58000051) {
                targetAddr = targetAddr.add(8).readPointer();
            }

            // ---- 2) 扫模块的 .text ----
            var mod = Process.findModuleByAddress(targetAddr);
            if (!mod) throw new Error('module not found');

            var modStart = mod.base;
            var modEnd = mod.base.add(mod.size);

            var hits = [];
            var scanned = 0;

            // 逐 4 字节扫（ARM64 指令对齐）
            var cur = modStart;
            while (cur.compare(modEnd) < 0 && hits.length < limit) {
                var insn;
                try { insn = cur.readU32(); } catch (e) {
                    // 不可读页，跳过 4KB
                    cur = cur.add(4096);
                    continue;
                }
                scanned++;

                // BL: 0x94000000 掩码
                if ((insn & 0xFC000000) === 0x94000000) {
                    var imm26 = insn & 0x03FFFFFF;
                    // 符号扩展 26 位 -> 28 位，左移 2
                    if (imm26 & 0x02000000) imm26 = imm26 - 0x04000000;
                    var tgt = cur.add(imm26 * 4);

                    if (tgt.equals(targetAddr)) {
                        var off = cur.sub(mod.base);
                        hits.push({
                            addr: cur.toString(),
                            module: mod.name,
                            rva: '0x' + off.toString(16)
                        });
                    }
                }

                cur = cur.add(4);
                if (scanned > 8000000) break;   // 防止卡死（~32MB）
            }

            return {
                target: targetAddr.toString(),
                module: mod.name,
                scannedInstr: scanned,
                count: hits.length,
                hits: hits
            };
        } catch (e) {
            return { error: e.message };
        }
    },

    // ============================================================
    // 场景对象枚举（GameObject / Transform / 任意类）
    // ============================================================

    /**
     * 枚举场景对象
     * @param className  类名，默认 UnityEngine.GameObject
     * @param withPos    是否附带世界坐标（仅 GameObject/Transform 有效）
     * @param limit      最大返回数量
     */
    scene: function (className, withPos, limit) {
        className = className || 'UnityEngine.GameObject';
        limit = limit || 100;

        try {
            var entry = __uFindClass(className);
            if (!entry) throw new Error('class not found: ' + className);

            // 三级查找：单例 → liveness API → GC
            var objects = [];

            // 1) 尝试 il2cpp liveness calculation（最完整）
            try {
                if (typeof Il2Cpp.exports === 'object' &&
                    Il2Cpp.exports.unityLivenessCalculationBegin) {
                    var arr = [];
                    Il2Cpp.exports.unityLivenessCalculationBegin(
                        entry.cls, 0,
                        new NativeCallback(function (ptr, size, ud) {
                            // ptr 是 Il2CppObject** 数组
                        }, 'void', ['pointer', 'int', 'pointer']),
                        ptr(0), ptr(0), ptr(0));
                }
            } catch (e) { }

            // 2) GC 扫描（可靠）
            try {
                if (Il2Cpp.gc && typeof Il2Cpp.gc.choose === 'function') {
                    var it = Il2Cpp.gc.choose(entry.cls);
                    it.forEach(function (o) {
                        if (objects.length < limit) objects.push(o);
                    });
                }
            } catch (e) { }

            var out = [];
            for (var i = 0; i < objects.length; i++) {
                var o = objects[i];
                var item = { handle: '' };
                try { item.handle = o.handle.toString(); } catch (e) { continue; }

                // 取名字
                try {
                    var n = o.method('get_name').invoke();
                    item.name = n ? String(n) : '';
                } catch (e) { }

                // 取坐标
                if (withPos) {
                    try {
                        var tf = o.method('get_transform').invoke();
                        if (tf) {
                            var pos = tf.method('get_position').invoke();
                            if (pos) {
                                var p = pos.handle ? pos.handle : pos;
                                item.pos = {
                                    x: p.readFloat(),
                                    y: p.add(4).readFloat(),
                                    z: p.add(8).readFloat()
                                };
                            }
                        }
                    } catch (e) { }
                }

                out.push(item);
            }

            return { source: 'gc', count: out.length, items: out };
        } catch (e) {
            return { error: e.message };
        }
    },

    // ============================================================
    // 世界坐标 → 屏幕坐标
    // ============================================================

    /**
     * 世界坐标转屏幕坐标
     * @param wx, wy, wz  世界坐标
     * @returns { x, y, z, onScreen }  z>0 表示在相机前方
     */
    w2s: function (wx, wy, wz, camHandle) {
        try {
            // ---- 1) 准备（只做一次）----
            if (!__SHARED.w2s) {
                // 找相机
                var cam = null;
                try {
                    var it = Il2Cpp.gc.choose(__uFindClass('UnityEngine.Camera').cls);
                    it.forEach(function (o) { if (!cam) cam = o; });
                } catch (e) { }
                if (!cam) throw new Error('no camera available');

                // 找 WorldToScreenPoint(Vector3, Eye)
                var ms = cam.class.methods;
                var m = null;
                for (var i = 0; i < ms.length; i++) {
                    var n = ''; try { n = ms[i].name; } catch (e) { continue; }
                    if (n !== 'WorldToScreenPoint') continue;
                    var pc = 0; try { pc = ms[i].parameterCount; } catch (e) { }
                    if (pc === 2) { m = ms[i]; break; }
                }
                if (!m) throw new Error('WorldToScreenPoint(Vector3,Eye) not found');

                var addr = m.virtualAddress;
                if (addr.readU32() === 0x58000051) addr = addr.add(8).readPointer();

                var FN = new NativeFunction(addr, 'void',
                        ['pointer', 'float', 'float', 'float', 'int']);

                // 长期 hook：每次调用后把 Vector3 返回值存到共享区
                var slot = { x: 0, y: 0, z: 0, has: false };
                var listener = Interceptor.attach(addr, {
                    onLeave: function (r) {
                        try {
                            slot.x = this.context.s0;
                            slot.y = this.context.s1;
                            slot.z = this.context.s2;
                            slot.has = true;
                        } catch (e) { }
                    }
                });

                __SHARED.w2s = { fn: FN, cam: cam, slot: slot, listener: listener };
            }

            var W = __SHARED.w2s;

            // 允许临时换相机
            var target = camHandle ? __uObj(camHandle) : W.cam;
            if (!target) throw new Error('camera unavailable');

            // ---- 2) 调用 ----
            W.slot.has = false;
            W.fn(target.handle, wx, wy, wz, 0);

            if (!W.slot.has) {
                return { error: '返回值未捕获（hook 未触发）' };
            }

            return {
                x: W.slot.x,
                y: W.slot.y,
                z: W.slot.z,
                onScreen: W.slot.z < 0,      // Unity: 负 z 表示在相机前方
                cam: target.handle ? target.handle.toString() : '?'
            };
        } catch (e) {
            return { error: e.message };
        }
    },

    // ============================================================
    // 运行时辅助
    // ============================================================

    /** 手动触发 GC（清理创建的临时 string/array） */
    gc: function () {
        var errs = [];
        // 尝试多种签名
        try { Il2Cpp.gc.collect(0); return { ok: true, mode: 'collect(0)' }; }
        catch (e) { errs.push('collect(0): ' + e.message); }
        try { Il2Cpp.gc.collect(); return { ok: true, mode: 'collect()' }; }
        catch (e) { errs.push('collect(): ' + e.message); }
        try { Il2Cpp.exports.gc_collect(function () {}); return { ok: true, mode: 'exports' }; }
        catch (e) { errs.push('exports: ' + e.message); }
        return { ok: false, errors: errs };
    },

    /** 当前主线程信息 */
    mainThread: function () {
        try {
            var t = Il2Cpp.mainThread;
            return { threadId: t.threadId, handle: String(t.handle) };
        } catch (e) {
            return { error: e.message };
        }
    },

    /** 打开异常监听，捕获 Unity 侧 C# 异常 */
    attachException: function (tag) {
        tag = tag || 'exception';
        try {
            if (globalThis.__EXC_HOOKED) return { ok: true, note: 'already attached' };
            Il2Cpp.installExceptionListener(function (e) {
                var msg = '';
                try { msg = e.message; } catch (x) { msg = String(e); }
                console.log('[' + tag + '] ' + msg);
            });
            globalThis.__EXC_HOOKED = true;
            return { ok: true };
        } catch (e) {
            return { ok: false, error: e.message };
        }
    },

    /** 取出本次执行的读写追踪（调用后清空） */
    trace: function () { return __uTakeTrace(); },

    /** 开启/关闭追踪 */
    setTrace: function (on) { __SHARED.traceOn = !!on; return __SHARED.traceOn; },

    /** 列出某个类的全部字段 */
    fields: function (className) {
        var e = __uFindClass(className);
        if (!e) return null;
        var fs;
        try { fs = e.cls.fields; } catch (err) { return []; }
        var out = [];
        for (var i = 0; i < fs.length; i++) {
            var o = { name: '', type: '', offset: -1, static: false };
            try { o.name = fs[i].name; } catch (err) { continue; }
            try { o.type = fs[i].type.name; } catch (err) { }
            try { o.offset = fs[i].offset; } catch (err) { }
            try { o.static = fs[i].isStatic; } catch (err) { }
            out.push(o);
        }
        return out;
    }
};

// 兼容短名
globalThis.IL2CPP_U = globalThis.U;
