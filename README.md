# Frida_IMGUI-mcp

[![Version](https://img.shields.io/badge/version-3.2--ai-blue)](https://github.com/liaoyh9422-creator/Frida_IMGUI-mcp/releases)
[![License](https://img.shields.io/badge/license-MIT-green)](LICENSE)
[![Platform](https://img.shields.io/badge/platform-Android%20arm64-lightgrey)]()

Unity IL2CPP 进程内工具链：**ImGui 悬浮窗 + GumJS 脚本引擎 + MCP 服务**。
让 AI 直接连上游戏进程，完成侦察、读写、Hook、扫描、Dump。

> 4 个 MCP 工具 / 38 个 action / U.* 37 个 API / W.* 5 个 API
>
> 变更记录见 [CHANGELOG.md](CHANGELOG.md)

---

## 快速开始

```bash
# 1. 获取 Frida 静态库（192MB，未随仓库提供）
wget https://github.com/frida/frida/releases/download/16.7.14/frida-gumjs-devkit-16.7.14-android-arm64.tar.xz
tar -xf frida-gumjs-devkit-16.7.14-android-arm64.tar.xz \
    -C jni/third/Frida/arm64-v8a/ \
    libfrida-gumjs.a frida-gumjs.h frida-gumjs-example.c

# 2. 编译
sh 编译.sh
# → libs/arm64-v8a/libFrida_IMGUI_mcp.so

# 3. 注入主进程，看日志
tail -f /sdcard/Download/FridaMCP/layer2.log
```

看到 `========== 全部就绪 ==========` 即可用。

---

## 目录

1. [能力总览](#一能力总览)
2. [编译](#二编译)
3. [注入与日志](#三注入与日志)
4. [悬浮窗 UI](#四悬浮窗-ui)
5. [MCP 接入](#五mcp-接入)
6. [工具：script](#六工具script)
7. [工具：il2cpp](#七工具il2cpp)
8. [工具：memory](#八工具memory)
9. [工具：ai](#九工具ai)
10. [路径语法](#十路径语法)
11. [JS 侧 API](#十一js-侧-api)
12. [Obscured 加密类型](#十二obscured-加密类型)
13. [常见问题](#十三常见问题)

---

1. [能力总览](#一能力总览)
2. [编译](#二编译)
3. [注入与日志](#三注入与日志)
4. [悬浮窗 UI](#四悬浮窗-ui)
5. [MCP 接入](#五mcp-接入)
6. [工具：script](#六工具script)
7. [工具：il2cpp](#七工具il2cpp)
8. [工具：memory](#八工具memory)
9. [工具：ai](#九工具ai)
10. [路径语法](#十路径语法)
11. [JS 侧 API（U / W）](#十一js-侧-api)
12. [Obscured 加密类型](#十二obscured-加密类型)
13. [常见问题](#十三常见问题)
14. [附录：重建 dex](#附录重建-dex)

---

## 一、能力总览

| 层 | 能力 |
|---|---|
| **附着** | 注入 so → 加载内嵌 dex → 挂载 ImGui 覆盖层 |
| **脚本** | 进程内执行 Frida JS，捕获 console 输出，支持常驻/一次性 |
| **侦察** | IL2CPP 类 / 字段 / 方法枚举，结构化 SDK 导出 |
| **读写** | 按路径读写字段、调用方法、原生函数调用、数组操作、装箱 |
| **Hook** | 拦截方法，抓参数与返回值 |
| **扫描** | 全内存按值搜索 + 二次过滤 |
| **Dump** | 原生引擎导出 dump.cs + script.json（可喂 IDA/Ghidra）|
| **补丁** | 方法直接返回常量（void/bool/int32/int64/float/double），自动解跳板，可还原 |
| **场景** | GameObject 枚举、世界坐标、世界转屏幕坐标 |
| **AI 辅助** | SDK 快照、脚本模板、静态检查、模糊搜索 |
| **隐藏** | maps 抹除 / ELF 头抹除 / 线程名伪装 |
| **查询** | 从裸指针读字段、GC 实例枚举、异常监听 |

---

## 二、编译

```sh
sh 编译.sh
```

产物：

```
libs/arm64-v8a/libFrida_IMGUI_mcp.so
```

### 完全重编

```sh
rm -rf obj libs
mkdir -p obj/local/arm64-v8a libs/arm64-v8a
ndk-build -j4
```

> `classes.dex` 已预生成，只有改 `OverlayBridge.java` 时才需要重建（见附录）。

---

## 三、注入与日志

注入**主进程**（不是 `:unity` 等子进程）。

### 日志文件

```
/sdcard/Download/FridaMCP/layer2.log
```

或 logcat：

```sh
logcat -s FridaMCP
```

### 格式

```
[时:分:秒][#步骤][级别][标签] 内容
```

```
[01:45:22][#055][INFO][inject] 组装 kit=1 ai=1 user=16 total=215455
[01:45:22][#056][OK  ][core  ] 版本 3.2-ai  build=20260808-014443
```

- **步骤号全局递增**，命中断在哪里就是哪里
- **级别**：DBG / INFO / OK / WARN / ERR
- **标签**：core / inject / mcp / dump

### 日志特性

- 连续重复自动折叠成 `^^^ 上一行重复 N 次`
- 超长内容按 120 字符折行，续行缩进
- DEBUG 级默认关闭，`script.run` 传 `debug:true` 打开

### 启动自检

```
[OK] 版本 3.2-ai  build=...
[OK] 隐藏: maps 已抹除
[OK] GumJS 就绪
[OK] MCP 就绪: http://0.0.0.0:8892/mcp
[OK] UI: ImGui 初始化完成
[OK] 目标识别: Unity IL2CPP（符号 0x...）
```

---

## 四、悬浮窗 UI

屏幕左侧蓝色图标球（目标 App 图标），点击展开面板。

| 页签 | 内容 |
|---|---|
| **脚本** | JS 编辑器、运行（常驻/一次性）、清空、粘贴、剪贴板 |
| **日志** | 实时日志、级别上色、JSON 美化、长内容折叠、复制、统计 |
| **Dump** | 导出全部 / 仅游戏核心 |
| **关于** | 版本、MCP 地址、工具清单、输出路径 |

### 日志页特性

- **JSON 自动美化**：`console.log(JSON.stringify(obj))` 自动缩进显示
- **折叠展开**：超过 4 项或 400 字符出现「折叠 N 项」按钮
- **级别配色**：ERROR 红 / WARN 橙 / OK 绿 / LOG 淡蓝
- **UTF-8 安全折行**：中文不截断
- **复制全部**：带序号前缀
- **复制纯文本**：只留内容

### 交互

| 操作 | 效果 |
|---|---|
| 点球 | 展开/收起面板 |
| 拖球 | 移动位置（自动限屏）|
| 拖标题 | 移动面板 |
| 点「折叠 N 项」| 收起长 JSON |

---

## 五、MCP 接入

```
http://127.0.0.1:8892/mcp
```

4 个工具，共 30 个 action。

### initialize 响应

```json
{"result":{"protocolVersion":"2025-06-18",
 "serverInfo":{"name":"frida-imgui-mcp","version":"3.2-ai","build":"20260808-014443"}}}
```

---

## 六、工具：script

### run

执行 Frida JS。

```json
{"name":"script","arguments":{
  "action":"run",
  "script":"console.log(Process.id)",
  "name":"my_script",
  "wait_ms":1500,
  "keep_loaded":false,
  "debug":false
}}
```

| 参数 | 说明 |
|---|---|
| `script` | JS 源码（必填）|
| `name` | 脚本名，默认 `MCP_Script` |
| `wait_ms` | 收集输出上限（默认 800，上限 5000）|
| `keep_loaded` | 是否常驻（默认 true）|
| `debug` | 是否输出 DEBUG 日志 |

**防死循环**：提交前会词法扫描，`while(true)` / `for(;;)` 直接拒绝，超过 512KB 也拒绝。

### list / stop / logs

```json
{"action":"list"}
{"action":"stop","id":1}      // 或 "all":true
{"action":"logs","since":0,"limit":200,"filter":"gold"}
```

---

## 七、工具：il2cpp

### probe

```json
{"action":"probe"}
```

返回模块名、基址、Unity 版本、assembly 数量、类总数。

### find

```json
{"action":"find","kind":"class|field|singleton","query":"Manager","limit":50}
```

| kind | 说明 |
|---|---|
| `class` | 按类名子串 |
| `field` | 按字段名跨类搜索 |
| `singleton` | 找「静态字段类型 == 自身类名」的单例 |

### fields / methods

```json
{"action":"fields","className":"UserData"}
{"action":"methods","className":"UserData"}
```

返回：

```json
[{"name":"<gold>k__BackingField","type":"...ObscuredLong","offset":176,"static":false}]
[{"name":"get_gold","params":0,"returnType":"...ObscuredLong","rva":"0x2ba98b0","static":false}]
```

### read / write

```json
{"action":"read","path":"GameManager.mUserData.gold"}
{"action":"write","path":"GameManager.mUserData.gold","value":"999999"}
```

**支持宽松路径**，见[路径语法](#十路径语法)。

返回带 `TRACE=` 结构化追踪：

```json
VALUE="424242"
TRACE=[{"op":"read","path":"...","value":"424242","type":"...ObscuredLong"}]
```

写入返回：

```json
{"ok":true,"mode":"obscured","type":"...ObscuredLong","offset":176}
```

`mode` 三种：`obscured`（重算 XOR）/ `bridge`（游戏 setter）/ `raw`（内存直写）

### call

```json
{"action":"call","path":"GameManager.mUserData.get_gold","args":"[]","onMainThread":false}
```

`onMainThread:true` 时切到 Android 主线程执行（Unity API 必须）。

### hook / unhook / hooks

```json
{"action":"hook","path":"UserData.get_gold","tag":"gg","onLeave":true,"backtrace":4}
{"action":"unhook","id":1}
{"action":"hooks"}
```

Hook 会自动常驻，用 `get_logs` 读捕获内容。`backtrace: N` 命中时打印 N 层调用栈（默认 0 = 关闭，深度越大越慢）。

### nativeCall

按模块偏移直接调原生函数。

```json
{"action":"nativeCall",
 "module":"libil2cpp.so",
 "offset":"0x2ba6e24",
 "retType":"void",
 "argTypes":["pointer","int"],
 "argValues":["0x79343c9000", 1],
 "callCount":3,
 "interval":100}
```

也可用 `address` 指定绝对地址。

参数类型：`pointer` / `int` / `uint` / `long` / `float` / `double`

### readAt / writeAt

从**裸指针**读写字段（Hook 回调里最有用）。

```json
{"action":"readAt","handle":"0x7930a12000","path":"gold"}
{"action":"writeAt","handle":"0x7930a12000","path":"gold","value":"999"}
```

### instances

枚举类实例，三重查找：单例 → GC 扫描 → 字段扫描。

```json
{"action":"instances","className":"UserData","limit":50}
```

```json
{"source":"gc","count":1,"items":[{"handle":"0x79222c9000"}]}
```

`source` 三种：`singleton` / `gc` / `field-scan`

### arr

数组操作。

```json
{"action":"arr","kind":"create","elemType":"System.Int32","args":"[1,2,3]"}
{"action":"arr","kind":"len","handle":"0x7880bf8e10"}
{"action":"arr","kind":"get","handle":"0x7880bf8e10","index":1}
{"action":"arr","kind":"set","handle":"0x7880bf8e10","index":1,"value":"99"}
{"action":"arr","kind":"all","handle":"0x7880bf8e10","limit":100}
```

### boxed

装箱基元值。

```json
{"action":"boxed","value":"42","elemType":"System.Int32"}
```

`elemType` 支持两种写法：`System.Int32` 或 `int32`。

| 类型 | 支持的值 |
|---|---|
| `System.Int32` / `int32` | 整数 |
| `System.Single` / `float` | 小数 |
| `System.Boolean` / `bool` | `true` / `1` |
| `System.Int64` / `int64` | 长整数 |
| `System.String` | 字符串 |

### gc / attachException

```json
{"action":"gc"}
{"action":"attachException"}
```

- `gc`：手动触发垃圾回收，清理创建的临时对象
- `attachException`：打开 C# 异常监听，异常会打印到日志

### dump

```json
{"action":"dump","mode":"all|game","path":"可选"}
```

输出：

```
/sdcard/Download/{包名}/dump.cs
/sdcard/Download/{包名}/script.json
```

`dump.cs` 可直接拖进 IDA / Ghidra。

### patch / restore

把方法改成「直接返回某个常量」。

```json
{"action":"patch","path":"SkillBehaviour.get_isReady","retType":"bool","value":"true"}
{"action":"patch","path":"Player.get_hp","retType":"int32","value":"99999"}
{"action":"restore","address":"0x7a12345678","hex":"fd7bbfa9"}
```

返回：

```json
{"ok":true,"addr":5281994000,"trampoline":false,"bytes":12,
 "code":"20 00 80 52 c0 03 5f d6","original":"fd 7b bf a9 ..."}
```

| 字段 | 说明 |
|---|---|
| `retType` | `void` / `bool` / `int32` / `uint32` / `int64` / `float` / `double` |
| `trampoline` | 命中跳板时是否已追到真实函数体 |
| `original` | 被覆盖的原始字节，直接喂给 `restore` 即可还原 |

原理：内置 ARM64 指令编码器现场拼 `MOVZ / MOVK / FMOV + RET`，不依赖 asmjit。

### xref

扫目标方法所在模块的 `.text`，找出**谁在调用它**。

```json
{"action":"xref","path":"Player.get_hp","limit":50}
```

返回调用点地址、所属函数、命中的 `BL` 指令。适合回答「这个值是谁在改」。

### describe

一次给出类全貌：父类链、接口、字段、方法。

```json
{"action":"describe","className":"UserData"}
```

比 `fields` + `methods` 两次调用更省事，还带继承关系。

### scene

枚举场景对象。

```json
{"action":"scene","className":"UnityEngine.GameObject","withPos":true,"limit":50}
```

走 `Il2Cpp.gc.choose` 拿实例，`withPos:true` 时附带世界坐标。

### w2s

世界坐标 → 屏幕坐标。

```json
{"action":"w2s","x":12.5,"y":0.3,"z":-40}
{"action":"w2s","x":12.5,"y":0.3,"z":-40,"handle":"0x7930a12000"}
```

返回 `{"x":640,"y":310,"z":42.1,"onScreen":true}`。

首次调用会定位 `Camera.WorldToScreenPoint(Vector3, Eye)` 并挂常驻 hook 读取返回值，之后复用；不传 `handle` 时依次尝试 `Camera.current` → 场景第一个相机。

---

## 八、工具：memory

```json
{"action":"scan","value":"424242","type":"i32","max":200}
{"action":"refine","value":"999","type":"i32"}
{"action":"poke","address":"0x7a12345678","value":"1","type":"i32"}
{"action":"hits"}
```

类型：`i8` / `i32` / `u32` / `i64` / `u64` / `f32` / `f64`

**refine** 用于数值变化后缩小范围。

---

## 九、工具：ai

### sdk

结构化 SDK 快照，分页返回。

```json
{"action":"sdk","className":"UserData","limit":50,"offset":0,"withMethods":true}
```

```json
{"totalClasses":18019,"emitted":1,
 "data":{"UserData":{
   "a":"Assembly-CSharp",
   "f":{"<gold>k__BackingField":"...ObscuredLong@176"},
   "m":{"get_gold":"0x2ba98b0/0"}
 }}}
```

字段格式：`类型@偏移`，方法格式：`RVA/参数数`，`:s` 表示静态。

### templates / template

10 个预置模板：

| 模板 | 用途 | 参数 |
|---|---|---|
| `read_field` | 读字段并打印 | path |
| `write_field` | 写字段 | path, value |
| `freeze_field` | 定时冻结值 | path, value |
| `watch_field` | 监听变化 | path |
| `hook_method` | Hook 抓参数 | path, tag |
| `call_method` | 调方法 | path, args, onMainThread |
| `list_classes` | 搜索类 | query |
| `dump_class` | 打印类结构 | className |
| `scan_value` | 扫内存 | value, type |
| `native_call` | 调原生函数 | module, offset, ... |

```json
{"action":"templates"}
{"action":"template","template":"freeze_field",
 "params":"{\"path\":\"GameManager.mUserData.gold\",\"value\":\"999999\"}"}
```

### dryrun

静态检查脚本：语法 + 所有 `U.read/write/call/hook/fields/methods` 的路径是否可解析。

```json
{"action":"dryrun","script":"U.read('GameManager.mUserData.gld')"}
```

```json
{"ok":false,"issues":[{
  "line":1,"type":"path",
  "error":"field gld not found on UserData | 字段: ...（共 550）",
  "suggest":["GameManager.mUserData.<gold>k__BackingField", ...]
}]}
```

### hint

模糊名称搜索。

```json
{"action":"hint","query":"gold"}
```

---

## 十、路径语法

```
Class                        类
Class.staticField            静态字段
Class.staticField.member     逐级下钻
[0]                          数组下标
.method()                    无参方法
```

### 宽松匹配（重点）

**不用记混淆名，不用记后缀**：

```json
U.read('GameManager.mUserData.gold')
```

内部自动完成：

```
1. GameManager 类
2. mUserData 不是静态字段 → 自动取单例 BHFKHPKFDPP
3. 在实例上找 mUserData
4. 在 UserData 上匹配 gold → <gold>k__BackingField
```

四级匹配：精确 → 补 `<>k__BackingField` → 忽略大小写 → 去掉包装后比较 → 子串

### 错误提示

找不到时给出候选：

```
field gld not found on UserData | 字段: <charLockCount>k__BackingField, ... （共 550）
class not found: UserDt | 候选: UserData, UserDataList
```

---

## 十一、JS 侧 API

打在 `globalThis`，脚本里直接用。

### U.*（toolkit）

**查找 / 索引**

| API | 说明 |
|---|---|
| `U.build()` | 建立类索引（首次自动）|
| `U.findClass(name)` | 按名找类 |
| `U.findClasses(query, limit)` | 模糊搜索类 |
| `U.findFields(fieldName, typeHint)` | 跨类搜字段 |
| `U.findSingletons(filter)` | 找单例 |

**读写**

| API | 说明 |
|---|---|
| `U.read(path)` | 读字段（Obscured 自动解密）|
| `U.write(path, value)` | 写字段（自动选 obscured/bridge/raw）|
| `U.writeRaw(path, value)` | 强制按 Obscured 结构写入 |
| `U.readAt(handle, field)` | **从裸指针读字段** |
| `U.writeAt(handle, field, v)` | **从裸指针写字段** |

**调用**

| API | 说明 |
|---|---|
| `U.call(path, args, opts)` | 调方法，`opts.onMainThread` 切主线程 |
| `U.nativeCall(opts)` | 按模块偏移调原生函数 |

**Hook**

| API | 说明 |
|---|---|
| `U.hook(path, opts, tag)` | 挂拦截，打印参数与返回值 |
| `U.unhook(id)` | 卸载（id=0 全部）|
| `U.listHooks()` | 列出当前 Hook |

**扫描**

| API | 说明 |
|---|---|
| `U.scan(value, opts)` | 全内存扫描 |
| `U.refine(value, opts)` | 二次过滤 |
| `U.hits()` | 列出扫描结果 |
| `U.poke(address, value, type)` | 地址直写 |

**对象 / 类型**

| API | 说明 |
|---|---|
| `U.obj(handle)` | 裸指针 → 可读对象 |
| `U.str(text)` | 造 managed string |
| `U.val(handle, cls)` | 值类型包装 |
| `U.instances(className)` | 枚举实例（单例 → GC → 字段扫描）|
| `U.arr.len/get/set/all/create` | 数组操作 |
| `U.boxed(value, type)` | 装箱基元 |
| `U.delegate(addr, cls)` | 从函数地址造委托 |
| `U.describe(className)` | 类全貌：父类链、接口、字段、方法 |
| `U.xref(path, limit)` | 扫模块 `.text`，找谁调用了这个方法 |
| `U.scene(className, withPos, limit)` | 枚举场景对象，可带世界坐标 |
| `U.w2s(x, y, z[, camHandle])` | 世界转屏幕，返回 `{x,y,z,onScreen}` |

**运行时**

| API | 说明 |
|---|---|
| `U.gc()` | 触发垃圾回收 |
| `U.mainThread()` | 主线程信息 |
| `U.attachException(tag)` | 打开 C# 异常监听 |
| `U.trace()` | 取出读写追踪并清空 |
| `U.setTrace(on)` | 开关追踪 |

**元信息**

| API | 说明 |
|---|---|
| `U.fields(className)` | 列出字段 |
| `U.methods(className)` | 列出方法 |

### W.*（aihelper）

| API | 说明 |
|---|---|
| `W.sdk(opts)` | 结构化 SDK 快照 |
| `W.templates()` | 列出模板 |
| `W.template(name, params)` | 生成模板代码 |
| `W.dryRun(code)` | 静态检查 |
| `W.hint(query, limit)` | 模糊搜索 |

### 自动注入规则

| 脚本包含 | 注入内容 |
|---|---|
| `U.` 或 `Il2Cpp.perform` | toolkit（约 56KB）|
| `W.` | toolkit + aihelper（约 16KB）|
| `Il2Cpp` | frida-il2cpp-bridge（约 167KB）|

**组装顺序**：wrapper → toolkit → aihelper → bridge → 用户代码
（工具箱必须在用户代码之前，否则执行时 U/W 还不存在）

---

## 十二、Obscured 加密类型

Anti-Cheat Toolkit 的加密基元，读写全自动。

```
真实值 = hiddenValue ^ currentCryptoKey
写入：hiddenValue = currentCryptoKey ^ 新值
```

内存布局：

```
+0  hiddenValue       (UInt64)
+8  currentCryptoKey  (UInt64)
```

支持：`ObscuredInt` / `ObscuredLong` / `ObscuredBool` / `ObscuredFloat` / `ObscuredDouble` / `ObscuredString`

---

## 十三、常见问题

| 现象 | 原因 | 处理 |
|---|---|---|
| `拿不到 Application` | 注入太早或注入到子进程 | 延后注入 / 换主进程 |
| `bridge class loaded` 失败 | dex 未打进 so 或类名不符 | 查 `Cfg::bridge_class` |
| `bootstrap 20 秒内未成功` | Activity 未就绪 | 等 App 启动完再注入 |
| `目标识别: 原生 App` | 非 Unity 或探测失败 | 不影响其他功能 |
| `U is not defined` | 脚本未触发工具箱注入 | 脚本里带上 `U.` 或 `Il2Cpp.perform` |
| `W is not defined` | 同上，需带 `W.` | 脚本里出现 `W.` |
| `field xxx not found` | 路径错 | 看错误里的候选列表 |
| `null object before .xxx` | 父对象为空 | 检查上一级路径 |
| `Il2Cpp is not defined` | 脚本没有 il2cpp 上下文 | 用 `Il2Cpp.perform(function(){...})` |
| Hook 状态丢失 | 已挂 `globalThis.__SHARED` | 已修复 |
| 日志页空白 | 队列只存 console 输出 | `ai` 结果走结构化通道，不进队列 |
| 中文显示成 `?` | UTF-8 被按字节截断 | 已修复（按字符切分）|

---

## 附录：重建 dex

只有改了 `jni/assets/OverlayBridge.java` 才需要。

```sh
cd /storage/emulated/0/workspace/Frida_IMGUI-mcp
mkdir -p _b

# 1) 取工具
dsh-root exec "cp /data/user/0/com.termux/files/home/android-sdk/platforms/android-34/android.jar /sdcard/workspace/Frida_IMGUI-mcp/_b/android.jar"
dsh-root exec "cp /data/user/0/com.termux/files/home/android-sdk/build-tools/34.0.0/lib/d8.jar /sdcard/workspace/Frida_IMGUI-mcp/_b/d8.jar"

# 2) javac
mkdir -p _b/classes
javac -source 8 -target 8 -encoding UTF-8 \
  -bootclasspath _b/android.jar -classpath _b/android.jar \
  -d _b/classes jni/assets/OverlayBridge.java

# 3) d8
java -Xmx1G -cp _b/d8.jar com.android.tools.r8.D8 \
  --min-api 24 --lib _b/android.jar --output _b \
  $(find _b/classes -name '*.class')

# 4) 换进去
cp _b/classes.dex jni/assets/classes.dex
rm -rf _b
```

然后重新 `sh 编译.sh`。

### 重建 toolkit / aihelper 嵌入

只有改了 `jni/Core/toolkit.js` 或 `jni/Core/aihelper.js` 才需要。

```python
# 必须用二进制模式，否则中文会被截断
p = 'jni/Core/Il2CppBridge.cpp'
kit = open('jni/Core/toolkit.js','rb').read()
ah  = open('jni/Core/aihelper.js','rb').read()
cpp = open(p,'rb').read()

def repl(cpp, delim, content):
    sm = b'R"' + delim.encode() + b'('
    em = b')' + delim.encode() + b'";'
    a = cpp.find(sm); z = cpp.find(em, a)
    assert a > 0 and z > a
    return cpp[:a+len(sm)] + content + cpp[z:]

cpp = repl(cpp, 'UJSKIT', kit)
cpp = repl(cpp, 'AIHLP', ah)
open(p,'wb').write(cpp)

# 校验
cpp2 = open(p,'rb').read()
for d, exp in [('UJSKIT', len(kit)), ('AIHLP', len(ah))]:
    a = cpp2.find(b'R"'+d.encode()+b'(')
    z = cpp2.find(b')'+d.encode()+b'";', a)
    got = z - a - len(d) - 3
    print(f"{d}: {got} / {exp}", "OK" if got == exp else "MISMATCH")
```

然后重新编译。