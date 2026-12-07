#include "McpServer.h"
#include "McpHttp.h"
#include "McpProto.h"
#include "Log.h"

namespace McpServer {

namespace {
int g_port = 0;
}

bool Start(int port) {
    if (McpHttp::IsRunning()) return true;

    bool ok = McpHttp::Start(port, [](const std::string& body) {
        return McpProto::HandleRequest(body);
    });

    if (!ok) {
        LOGE("[MCP] 启动失败，端口 %d 被占用或无权限", port);
        return false;
    }

    g_port = port;
    LOGOK("[MCP] 已启动 http://127.0.0.1:%d/mcp", port);
    return true;
}

void Stop() {
    if (!McpHttp::IsRunning()) return;
    McpHttp::Stop();
    g_port = 0;
    LOGI("[MCP] 已停止");
}

bool IsRunning() { return McpHttp::IsRunning(); }

} // namespace McpServer