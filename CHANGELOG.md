# 变更日志

版本号格式：`主版本.次版本-标记`。

---

## v3.2-ai — 2026-12-11

> 在 v3.1-ai 基础上补齐「改行为」和「看场景」两件事：能把任意方法改成返回常量，能把世界坐标算成屏幕坐标。

### 新增 · 方法补丁（il2cpp）

- `il2cpp.patch` — 定位方法并写入「返回常量」的机器码，支持 `void / bool / int32 / uint32 / int64 / float / double`
- `il2cpp.restore` — 按 `address + hex` 还原原始字节
- 内置 ARM64 指令编码器（`Patcher.cpp/.h`），自行拼 `MOVZ/MOVK/FMOV/RET`，不引入 asmjit，省约 1MB
- 自动解跳板：命中 `ADRP + BR` 时追到真实函数体再写
- 返回 `{ok, addr, trampoline, bytes, code, original}`，`original` 可直接喂给 `restore`

### 新增 · 场景与坐标（il2cpp）

- `il2cpp.scene` — 枚举场景对象（优先 `Il2Cpp.gc.choose`），返回 `handle / name`；`withPos:true` 时附带世界坐标
- `il2cpp.w2s` — 世界坐标转屏幕坐标，返回 `{x, y, z, onScreen}`
  - 相机默认 `Camera.current`，找不到则取场景里第一个相机；可用 `handle` 指定
  - 首次调用定位 `Camera.WorldToScreenPoint(Vector3, Eye)` 并挂常驻 hook 读取 `s0/s1/s2` 返回值，后续调用复用

### 新增 · 结构探查（il2cpp）

- `il2cpp.describe` — 类全貌：父类链、接口、字段、方法，一次返回
- `il2cpp.xref` — 扫目标方法所在模块的 `.text`，按 ARM64 `BL` 立即数回算调用点，回答「这个值是谁在改」

### 新增 · Hook 增强（il2cpp）

- `il2cpp.hook` 新增 `backtrace` 参数（默认 0 = 关闭），命中时打印调用栈

### 变更

- 版本号 `3.1-ai` → `3.2-ai`（`main.cpp` 与 MCP `initialize` 响应同步）
- MCP 工具数不变（4 个），action 30 → 38
- JS 侧 `U.*` 新增 `describe / xref / scene / w2s`，共 37 个 API
- `README.md` / `说明书.md` 同步补全新增 action 与 API

### 已知限制

- `w2s` 首次调用会挂一个常驻 hook，脚本卸载前不会移除
- `xref` 只扫目标方法所在模块，跨模块的间接调用（`BLR`）不覆盖
- `patch` 仅 arm64-v8a

---

## v3.1-ai — 2026-12-08

首个公开版本。

- 附着：`JNI_OnLoad` → dex 加载 → ImGui 覆盖层挂载
- 脚本：GumJS 执行、常驻/一次性、输出捕获、死循环拦截
- 侦察 / 读写：类字段方法枚举、宽松路径匹配、Obscured 解密、方法调用、原生函数调用
- Hook / 内存扫描 / Dump（`dump.cs` + `script.json`）
- AI 辅助：SDK 快照、10 个脚本模板、静态检查、模糊搜索
- 反检测：maps 抹除、ELF 头抹除、线程名伪装
- MCP：`script` / `il2cpp` / `memory` / `ai` 四个工具
