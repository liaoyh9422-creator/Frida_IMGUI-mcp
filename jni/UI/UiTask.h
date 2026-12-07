#pragma once
/**
 * UI 任务队列
 *
 * GL 线程直接调 JsEngine::Execute 会阻塞渲染（dump 可能要几秒），
 * 所以 UI 只负责投递任务，后台线程执行，结果写回共享区，UI 轮询刷新。
 *
 * 支持的任务：
 *   DumpAll   导出全部 assembly
 *   DumpGame  只导 Assembly-CSharp
 *   RunScript 执行用户输入的 JS
 */

#include <string>

namespace UiTask {

    enum class Kind {
        None = 0,
        DumpAll,
        DumpGame,
        RunScript,
    };

    enum class State {
        Idle = 0,
        Running,
        Done,
        Failed,
    };

    /** 投递一个 dump 任务 */
    void SubmitDump(bool gameOnly);

    /**
     * 投递一个脚本执行任务
     * @param keepLoaded false = 执行后停止（顶层代码跑完即卸载）
     *                   true  = 常驻（装 Hook / 定时器需要）
     */
    void SubmitScript(const std::string& code, bool keepLoaded);

    /** 当前状态 */
    State GetState();

    /** 状态文字（用于 UI 显示） */
    std::string GetStatusText();

    /** 取出上次结果（Done/Failed 后有效） */
    std::string GetResult();

    /** 清空结果 */
    void ClearResult();

    /** 启动后台工作线程（幂等） */
    void Start();
}