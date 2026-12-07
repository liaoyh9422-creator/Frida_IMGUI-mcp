#pragma once
/**
 * GumJS 脚本引擎（第二层核心）
 *
 * 职责：
 *   - 起独立线程跑 V8（GumScriptBackend）
 *   - 提供同步执行入口：给一段 JS，跑完返回输出
 *   - 捕获 console.log / send() 到日志队列
 *   - 防死循环：提交前词法拦截 while(true) / for(;;)
 *
 * 线程模型：
 *   调用方线程 --Execute--> 加锁提交到 GMainContext --> V8 线程执行 --> 回调写日志 --> 通知调用方返回
 */
#include <string>
#include <vector>
#include <utility>

namespace JsEngine {

    /** 启动引擎线程。幂等。 */
    void Init();

    /** 引擎是否就绪（V8 backend 已创建） */
    bool IsReady();

    struct Result {
        bool ok = false;
        std::string output;   // console.log / send 的内容，按行
        std::string error;    // 失败原因
        int scriptId = 0;     // keep_loaded 时的脚本 ID
        bool rejected = false; // 是否被静态检查拒掉
        std::string result;   // 结构化返回值（脚本通过 send('@@RESULT@@', json) 提交）
    };

    /**
     * 执行一段 JS。
     * @param code         JS 源码
     * @param name         脚本名（用于日志标识）
     * @param waitMs       最多等多久收集输出（0 = 用默认 800）
     * @param keepLoaded   true 时脚本常驻（装 Hook 用），false 执行完卸载
     */
    Result Execute(const std::string& code, const std::string& name,
                   int waitMs = 800, bool keepLoaded = true);

    /** 当前常驻脚本列表：<id, name> */
    std::vector<std::pair<int, std::string>> ListScripts();

    /** 卸载脚本。id<=0 且 all=true 时全部卸载 */
    bool StopScript(int id, bool all);

    /** 从 since 之后读日志（seq 递增）。filter 为空表示不过滤 */
    std::vector<std::string> ReadLogs(int since, int limit, const std::string& filter);

    /** 当前日志最大序号（用于游标） */
    int MaxLogSeq();

    /** 清空日志队列 */
    void ClearLogs();

    /** 导出日志为文本：plain=true 只留内容，false 带序号 */
    std::string ExportLogs(int since, bool plain);

    /** 统计各级别条数 */
    void LogStats(int& total, int& errors, int& warns);

    /** 直接推一条引擎自身日志进队列 */
    void PushLog(const std::string& line);
}