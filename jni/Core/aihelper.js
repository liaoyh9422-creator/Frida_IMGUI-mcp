/**
 * AI 辅助工具箱
 *
 * 目标：降低 AI 写脚本的试探成本
 *
 * 提供：
 *   1. W.sdk()       —— 结构化 SDK 快照（分页）
 *   2. W.template()  —— 脚本模板库
 *   3. W.dryRun()    —— 静态检查（路径/方法是否可解析）
 *   4. W.hint()      —— 给定模糊名称，返回最佳匹配
 *
 * 依赖 toolkit.js 的 __U 索引与解析器
 */
(function () {
    'use strict';

    // 诊断：把初始化异常暴露到全局，避免静默失败
    try { __aihelperInit(); } catch (e) {
        globalThis.__AIHELPER_ERR = (e && e.message) ? e.message : String(e);
        if (typeof console !== 'undefined') {
            console.log('[AIHELPER] init failed: ' + globalThis.__AIHELPER_ERR);
        }
        return;
    }
    globalThis.__AIHELPER_ERR = null;

    function __aihelperInit() {

    // ============================================================
    // 1. SDK 快照
    // ============================================================

    /**
     * 导出结构化 SDK
     * @param opts {
     *   assembly: 只导该程序集，可空
     *   className: 只导该类，可空
     *   offset:   起始索引（分页）
     *   limit:    每页类数，默认 50
     *   withMethods: 是否含方法，默认 true
     * }
     */
    function sdk(opts) {
        opts = opts || {};
        if (typeof __uBuild === 'function') __uBuild();
        if (typeof __U === 'undefined' || !__U.classes) {
            return { error: 'toolkit not loaded' };
        }

        var asmFilter = String(opts.assembly || '').toLowerCase();
        var clsFilter = String(opts.className || '').toLowerCase();
        var start = opts.offset || 0;
        var limit = opts.limit || 50;
        var withMethods = opts.withMethods !== false;

        var out = {};
        var scanned = 0, emitted = 0, nextOffset = -1;

        for (var i = start; i < __U.classes.length; i++) {
            var e = __U.classes[i];
            scanned++;

            if (asmFilter && String(e.assembly || '').toLowerCase().indexOf(asmFilter) < 0) continue;
            if (clsFilter && e.name.toLowerCase().indexOf(clsFilter) < 0) continue;

            var item = { a: e.assembly, n: e.fullName, f: {}, m: {} };

            // 字段
            try {
                var fs = e.cls.fields;
                for (var k = 0; k < fs.length; k++) {
                    var fn = '', ft = '', fo = -1, fst = false;
                    try { fn = fs[k].name; } catch (x) { continue; }
                    try { ft = fs[k].type.name; } catch (x) { }
                    try { fo = fs[k].offset; } catch (x) { }
                    try { fst = fs[k].isStatic; } catch (x) { }
                    item.f[fn] = ft + '@' + fo + (fst ? ':s' : '');
                }
            } catch (x) { }

            // 方法
            if (withMethods) {
                try {
                    var ms = e.cls.methods;
                    for (var k2 = 0; k2 < ms.length; k2++) {
                        var mn = '', mr = '', mp = 0, mst = false;
                        try { mn = ms[k2].name; } catch (x) { continue; }
                        try { mr = (ms[k2].relativeVirtualAddress >>> 0).toString(16); } catch (x) { }
                        try { mp = ms[k2].parameterCount; } catch (x) { }
                        try { mst = ms[k2].isStatic; } catch (x) { }
                        item.m[mn] = '0x' + mr + '/' + mp + (mst ? ':s' : '');
                    }
                } catch (x) { }
            }

            out[e.name] = item;
            emitted++;

            if (emitted >= limit) {
                nextOffset = i + 1;
                break;
            }
        }

        return {
            totalClasses: __U.classes.length,
            scanned: scanned,
            emitted: emitted,
            nextOffset: nextOffset,
            data: out
        };
    }

    // ============================================================
    // 2. 脚本模板库
    // ============================================================

    var TEMPLATES = {
        'read_field': {
            desc: '读取字段值，打印到日志',
            params: ['path'],
            code: function (p) {
                return "Il2Cpp.perform(function(){\n" +
                       "  var v = U.read(" + JSON.stringify(p.path) + ");\n" +
                       "  console.log('value = ' + v);\n" +
                       "});";
            }
        },
        'write_field': {
            desc: '写入字段值',
            params: ['path', 'value'],
            code: function (p) {
                return "Il2Cpp.perform(function(){\n" +
                       "  var r = U.write(" + JSON.stringify(p.path) + "," +
                       JSON.stringify(String(p.value)) + ");\n" +
                       "  console.log(JSON.stringify(r));\n" +
                       "});";
            }
        },
        'freeze_field': {
            desc: '定时把字段冻结在某值（每 500ms 写一次）',
            params: ['path', 'value'],
            code: function (p) {
                var path = JSON.stringify(p.path);
                var val = JSON.stringify(String(p.value));
                return "Il2Cpp.perform(function(){\n" +
                       "  var timer = setInterval(function(){\n" +
                       "    try { U.write(" + path + "," + val + "); } catch(e) {}\n" +
                       "  }, 500);\n" +
                       "  console.log('frozen: ' + " + path + ");\n" +
                       "});";
            }
        },
        'watch_field': {
            desc: '监听字段变化并打印',
            params: ['path'],
            code: function (p) {
                var path = JSON.stringify(p.path);
                return "Il2Cpp.perform(function(){\n" +
                       "  var last = null;\n" +
                       "  setInterval(function(){\n" +
                       "    try {\n" +
                       "      var v = U.read(" + path + ");\n" +
                       "      if (v !== last) { console.log('changed: ' + v); last = v; }\n" +
                       "    } catch(e) {}\n" +
                       "  }, 300);\n" +
                       "  console.log('watching: ' + " + path + ");\n" +
                       "});";
            }
        },
        'hook_method': {
            desc: 'Hook 方法抓参数',
            params: ['path', 'tag'],
            code: function (p) {
                var path = JSON.stringify(p.path);
                var tag = JSON.stringify(p.tag || 'hook');
                return "Il2Cpp.perform(function(){\n" +
                       "  var r = U.hook(" + path + ", {}, " + tag + ");\n" +
                       "  console.log(JSON.stringify(r));\n" +
                       "});";
            }
        },
        'call_method': {
            desc: '调用方法，可选主线程',
            params: ['path', 'args', 'onMainThread'],
            code: function (p) {
                var path = JSON.stringify(p.path);
                var args = p.args || '[]';
                var main = p.onMainThread ? 'true' : 'false';
                return "Il2Cpp.perform(function(){\n" +
                       "  var r = U.call(" + path + ", " + args + ", {onMainThread:" + main + "});\n" +
                       "  console.log('result = ' + JSON.stringify(r));\n" +
                       "});";
            }
        },
        'list_classes': {
            desc: '按名称搜索类',
            params: ['query'],
            code: function (p) {
                return "Il2Cpp.perform(function(){\n" +
                       "  var cs = U.findClasses(" + JSON.stringify(p.query || '') + ", 50);\n" +
                       "  console.log('found: ' + cs.length);\n" +
                       "  for (var i = 0; i < cs.length; i++)\n" +
                       "    console.log('  ' + cs[i].fullName + ' (' + cs[i].assembly + ')');\n" +
                       "});";
            }
        },
        'dump_class': {
            desc: '打印一个类的字段和方法',
            params: ['className'],
            code: function (p) {
                var cn = JSON.stringify(p.className);
                return "Il2Cpp.perform(function(){\n" +
                       "  var fs = U.fields(" + cn + ") || [];\n" +
                       "  console.log('=== fields (' + fs.length + ') ===');\n" +
                       "  for (var i = 0; i < fs.length; i++)\n" +
                       "    console.log('  ' + fs[i].name + ' : ' + fs[i].type + ' @' + fs[i].offset);\n" +
                       "  var ms = U.methods(" + cn + ") || [];\n" +
                       "  console.log('=== methods (' + ms.length + ') ===');\n" +
                       "  for (var j = 0; j < ms.length; j++)\n" +
                       "    console.log('  ' + ms[j].name + ' params=' + ms[j].params);\n" +
                       "});";
            }
        },
        'scan_value': {
            desc: '按值扫内存',
            params: ['value', 'type'],
            code: function (p) {
                var v = JSON.stringify(String(p.value));
                var t = JSON.stringify(p.type || 'i32');
                return "Il2Cpp.perform(function(){\n" +
                       "  var r = U.scan(" + v + ", {type:" + t + ", max:50});\n" +
                       "  console.log('hits: ' + r.count);\n" +
                       "  for (var i = 0; i < r.hits.length; i++)\n" +
                       "    console.log('  ' + r.hits[i].address + ' => ' + r.hits[i].read);\n" +
                       "});";
            }
        },
        'native_call': {
            desc: '按偏移调原生函数',
            params: ['module', 'offset', 'retType', 'argTypes', 'argValues'],
            code: function (p) {
                return "Il2Cpp.perform(function(){\n" +
                       "  var r = U.nativeCall({\n" +
                       "    module: " + JSON.stringify(p.module || 'libil2cpp.so') + ",\n" +
                       "    offset: " + JSON.stringify(p.offset || '0x0') + ",\n" +
                       "    retType: " + JSON.stringify(p.retType || 'void') + ",\n" +
                       "    argTypes: " + (p.argTypes || '[]') + ",\n" +
                       "    argValues: " + (p.argValues || '[]') + "\n" +
                       "  });\n" +
                       "  console.log(JSON.stringify(r));\n" +
                       "});";
            }
        }
    };

    function listTemplates() {
        var out = [];
        for (var k in TEMPLATES) {
            if (!TEMPLATES.hasOwnProperty(k)) continue;
            out.push({ name: k, desc: TEMPLATES[k].desc, params: TEMPLATES[k].params });
        }
        return out;
    }

    function template(name, params) {
        var t = TEMPLATES[name];
        if (!t) throw new Error('template not found: ' + name);
        return t.code(params || {});
    }

    // ============================================================
    // 3. 试运行（静态检查）
    // ============================================================
    function dryRun(code) {
        var issues = [];

        if (!code || !code.trim()) {
            return { ok: false, issues: [{ line: 0, error: 'empty script' }] };
        }

        // ---- A. 语法检查 ----
        try {
            new Function(code);
        } catch (e) {
            issues.push({ line: 0, type: 'syntax', error: e.message });
            return { ok: false, issues: issues };
        }

        // ---- B. 提取字符串里的路径并验证 ----
        if (typeof __uResolve === 'function' && typeof __uBuild === 'function') {
            __uBuild();

            // 匹配 U.read('...') / U.write('...') / U.call('...') / U.hook('...')
            var re = /U\.(read|write|writeRaw|call|hook|methods|fields)\s*\(\s*(['"])((?:[^'"\\]|\\.)*)\2/g;
            var m;
            var lines = code.split('\n');

            while ((m = re.exec(code)) !== null) {
                var fn = m[1];
                var arg = m[3];

                // fields/methods 参数是类名
                if (fn === 'fields' || fn === 'methods') {
                    if (typeof __uFindClass === 'function' && !__uFindClass(arg)) {
                        issues.push({
                            line: lineOf(code, m.index, lines),
                            type: 'path',
                            error: 'class not found: ' + arg,
                            suggest: suggestClass(arg)
                        });
                    }
                    continue;
                }

                // read/write/call/hook 的参数是路径
                var checkPath = arg;
                if (fn === 'call' || fn === 'hook') {
                    // 去掉末尾方法名再验证父路径
                    var dot = checkPath.lastIndexOf('.');
                    if (dot > 0) checkPath = checkPath.substring(0, dot);
                }

                if (!checkPath) continue;

                try {
                    __uResolve(checkPath);
                } catch (e) {
                    issues.push({
                        line: lineOf(code, m.index, lines),
                        type: 'path',
                        error: e.message,
                        path: checkPath,
                        suggest: suggestPath(checkPath)
                    });
                }
            }
        }

        return { ok: issues.length === 0, issues: issues };
    }

    function lineOf(code, index, lines) {
        var n = 0;
        for (var i = 0; i < index && i < code.length; i++) {
            if (code[i] === '\n') n++;
        }
        return n + 1;
    }

    function suggestClass(name) {
        if (typeof __U === 'undefined' || !__U.classes) return [];
        var q = String(name).toLowerCase();
        var out = [];
        for (var i = 0; i < __U.classes.length && out.length < 8; i++) {
            if (__U.classes[i].name.toLowerCase().indexOf(q) >= 0) {
                out.push(__U.classes[i].name);
            }
        }
        return out;
    }

    function suggestPath(path) {
        // 返回同层级字段候选
        if (typeof __uSplitPath !== 'function') return [];
        var loc = __uSplitPath(path);
        if (!loc) return [];
        try {
            var parent = __uResolve(loc.parent);
            if (parent && parent.cls && typeof __uFieldNames === 'function') {
                var names = __uFieldNames(parent.cls);
                var out = [];
                for (var i = 0; i < names.length && out.length < 10; i++) {
                    out.push(loc.parent + '.' + names[i]);
                }
                return out;
            }
        } catch (e) { }
        return [];
    }

    // ============================================================
    // 4. 模糊名称提示
    // ============================================================
    function hint(query, limit) {
        limit = limit || 20;
        if (typeof __uBuild === 'function') __uBuild();

        var q = String(query || '').toLowerCase();
        var out = { classes: [], fields: [], methods: [] };

        if (typeof __U === 'undefined' || !__U.classes) return out;

        for (var i = 0; i < __U.classes.length && out.classes.length < limit; i++) {
            var e = __U.classes[i];
            if (e.name.toLowerCase().indexOf(q) >= 0) {
                out.classes.push({ name: e.name, fullName: e.fullName, assembly: e.assembly });
            }
        }

        if (typeof __uFindClassesByField === 'function') {
            var fs = __uFindClassesByField(query);
            for (var k = 0; k < fs.length && k < limit; k++) out.fields.push(fs[k]);
        }

        return out;
    }

    // ============================================================
    // 导出
    // ============================================================
    globalThis.W = {
        sdk: sdk,
        templates: listTemplates,
        template: template,
        dryRun: dryRun,
        hint: hint
    };
    }   // __aihelperInit
})();
