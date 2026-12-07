#pragma once
/**
 * MCP 服务统一入口
 */

namespace McpServer {

    /** 启动 MCP 服务。返回 false 表示端口不可用。 */
    bool Start(int port);

    void Stop();

    bool IsRunning();

} // namespace McpServer