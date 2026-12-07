#pragma once
/**
 * 极简 HTTP/1.1 服务：只为 MCP 的 POST /mcp 服务。
 * 单端点、无 keep-alive 复用、无 chunked、无 TLS。
 *
 * 特性：
 *   - 绑定 127.0.0.1，仅本机可访问
 *   - POST /mcp 处理 JSON-RPC
 *   - GET /mcp 返回 405
 *   - Origin 校验（防 DNS rebinding）
 *   - 请求体上限 1MB
 */

#include <functional>
#include <string>

namespace McpHttp {

    // 处理一个已解析的请求体，返回响应 JSON 字符串（空字符串表示 202 无内容）
    using Handler = std::function<std::string(const std::string& body)>;

    /** 启动服务。返回 false 表示端口占用或 bind 失败。 */
    bool Start(int port, Handler handler);

    /** 停止服务 */
    void Stop();

    bool IsRunning();
}