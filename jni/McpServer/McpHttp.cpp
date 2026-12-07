#include "McpHttp.h"
#include "Log.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
#include <fcntl.h>
#include <poll.h>
#include <cstring>
#include <sys/stat.h>
#include <ctime>
#include <cstdlib>
#include <cstdio>
#include <atomic>
#include <thread>
#include <string>
#include <vector>
#include <algorithm>
#include <sstream>

namespace McpHttp {

namespace {

constexpr int    kMaxClients   = 4;
constexpr size_t kMaxHeader    = 16 * 1024;
constexpr size_t kMaxBody      = 1024 * 1024;
constexpr int    kRecvTimeoutMs = 5000;

std::atomic<bool> g_running{false};
int               g_listenFd = -1;
std::thread       g_acceptThread;
Handler           g_handler;

// ============================================================
// 工具
// ============================================================
std::string ToLower(std::string s) {
    for (auto& c : s) c = (char) tolower((unsigned char) c);
    return s;
}

std::string Trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

struct Request {
    std::string method;
    std::string path;
    std::string body;
    std::string origin;
    bool ok = false;
    int  errorCode = 0;      // 400 / 413 / 405
    std::string errorText;
};


Request ReadRequest(int fd) {
    Request req;

    // 1) 读头部直到 \r\n\r\n
    std::string head;
    head.reserve(2048);
    char tmp[2048];
    size_t headerEnd = std::string::npos;

    while (headerEnd == std::string::npos) {
        struct pollfd pfd{fd, POLLIN, 0};
        int pr = poll(&pfd, 1, kRecvTimeoutMs);
        if (pr <= 0) { req.errorCode = 408; req.errorText = "timeout"; return req; }
        ssize_t n = recv(fd, tmp, sizeof(tmp), 0);
        if (n <= 0) { req.errorCode = 400; req.errorText = "recv failed"; return req; }
        head.append(tmp, (size_t) n);
        if (head.size() > kMaxHeader) { req.errorCode = 431; req.errorText = "header too large"; return req; }
        headerEnd = head.find("\r\n\r\n");
    }

    const std::string headerPart = head.substr(0, headerEnd);
    std::string bodyPart = head.substr(headerEnd + 4);

    // 2) 解析请求行
    {
        size_t eol = headerPart.find("\r\n");
        std::string line = (eol == std::string::npos) ? headerPart : headerPart.substr(0, eol);
        std::istringstream iss(line);
        std::string ver;
        iss >> req.method >> req.path >> ver;
        if (req.method.empty() || req.path.empty()) {
            req.errorCode = 400; req.errorText = "bad request line";
            return req;
        }
    }

    // 3) 解析头部
    size_t contentLength = 0;
    bool hasLength = false;
    {
        size_t pos = headerPart.find("\r\n");
        while (pos != std::string::npos && pos + 2 < headerPart.size()) {
            size_t next = headerPart.find("\r\n", pos + 2);
            std::string line = headerPart.substr(pos + 2,
                    (next == std::string::npos ? headerPart.size() : next) - pos - 2);
            size_t colon = line.find(':');
            if (colon != std::string::npos) {
                std::string k = ToLower(Trim(line.substr(0, colon)));
                std::string v = Trim(line.substr(colon + 1));
                if (k == "content-length") {
                    contentLength = (size_t) strtoul(v.c_str(), nullptr, 10);
                    hasLength = true;
                } else if (k == "origin") {
                    req.origin = v;

                } else if (k == "transfer-encoding") {
                    if (ToLower(v).find("chunked") != std::string::npos) {
                        req.errorCode = 411; req.errorText = "chunked not supported";
                        return req;
                    }
                }
            }
            if (next == std::string::npos) break;
            pos = next;
        }
    }

    if (!hasLength) { req.errorCode = 411; req.errorText = "content-length required"; return req; }
    if (contentLength > kMaxBody) { req.errorCode = 413; req.errorText = "body too large"; return req; }

    // 4) 读剩余 body
    req.body = bodyPart;
    while (req.body.size() < contentLength) {
        size_t need = contentLength - req.body.size();
        if (need > sizeof(tmp)) need = sizeof(tmp);
        struct pollfd pfd{fd, POLLIN, 0};
        int pr = poll(&pfd, 1, kRecvTimeoutMs);
        if (pr <= 0) { req.errorCode = 408; req.errorText = "body timeout"; return req; }
        ssize_t n = recv(fd, tmp, need, 0);
        if (n <= 0) { req.errorCode = 400; req.errorText = "body recv failed"; return req; }
        req.body.append(tmp, (size_t) n);
    }
    if (req.body.size() > contentLength) req.body.resize(contentLength);

    req.ok = true;
    return req;
}

void SendResponse(int fd, int status, const std::string& body, const char* contentType) {
    const char* reason =
            status == 200 ? "OK" :
            status == 202 ? "Accepted" :
            status == 204 ? "No Content" :
            status == 400 ? "Bad Request" :
            status == 403 ? "Forbidden" :
            status == 405 ? "Method Not Allowed" :
            status == 408 ? "Request Timeout" :
            status == 411 ? "Length Required" :
            status == 413 ? "Payload Too Large" :
            status == 431 ? "Request Header Fields Too Large" : "Error";

    std::string resp;
    resp.reserve(body.size() + 256);
    resp += "HTTP/1.1 ";
    resp += std::to_string(status);
    resp += ' ';
    resp += reason;
    resp += "\r\n";
    if (!body.empty()) {
        resp += "Content-Type: ";
        resp += contentType ? contentType : "text/plain; charset=utf-8";
        resp += "\r\n";
        resp += "Content-Length: ";
        resp += std::to_string(body.size());
        resp += "\r\n";
    }
    resp += "Connection: close\r\n";
    resp += "Access-Control-Allow-Origin: *\r\n";
    resp += "\r\n";
    resp += body;

    size_t sent = 0;
    while (sent < resp.size()) {
        ssize_t n = send(fd, resp.data() + sent, resp.size() - sent, MSG_NOSIGNAL);
        if (n <= 0) break;
        sent += (size_t) n;
    }
}

bool OriginAllowed(const std::string& origin) {
    if (origin.empty()) return true;   // 原生客户端不带 Origin
    const std::string o = ToLower(origin);
    return o.rfind("http://127.0.0.1", 0) == 0 ||
           o.rfind("http://localhost", 0) == 0 ||
           o.rfind("http://[::1]", 0) == 0 ||
           o.rfind("https://127.0.0.1", 0) == 0 ||
           o.rfind("https://localhost", 0) == 0;
}

void HandleClient(int fd) {
    // 设置超时
    struct timeval tv;
    tv.tv_sec = 5; tv.tv_usec = 0;
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
    int one = 1;
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));

    Request req = ReadRequest(fd);

    if (!req.ok) {
        SendResponse(fd, req.errorCode ? req.errorCode : 400,
                     "{\"error\":\"" + req.errorText + "\"}", "application/json");
        close(fd);
        return;
    }

    if (!OriginAllowed(req.origin)) {
        SendResponse(fd, 403, "{\"error\":\"forbidden origin\"}", "application/json");
        close(fd);
        return;
    }

    // 路径匹配（去掉 query）
    std::string path = req.path;
    size_t q = path.find('?');
    if (q != std::string::npos) path.resize(q);

    if (path != "/mcp") {
        SendResponse(fd, 404, "{\"error\":\"not found\"}", "application/json");
        close(fd);
        return;
    }

    if (req.method == "GET") {
        SendResponse(fd, 405, "", nullptr);
        close(fd);
        return;
    }
    if (req.method != "POST") {
        SendResponse(fd, 405, "", nullptr);
        close(fd);
        return;
    }

    std::string out;
    try {
        out = g_handler ? g_handler(req.body) : std::string();
    } catch (const std::exception& e) {
        out = std::string("{\"jsonrpc\":\"2.0\",\"id\":null,\"error\":{\"code\":-32603,"
                          "\"message\":\"internal error: ") + e.what() + "\"}}";
    }

    if (out.empty()) {
        SendResponse(fd, 202, "", nullptr);
    } else {
        SendResponse(fd, 200, out, "application/json; charset=utf-8");
    }
    close(fd);
}

void AcceptLoop() {
    while (g_running.load()) {
        struct pollfd pfd{g_listenFd, POLLIN, 0};
        int pr = poll(&pfd, 1, 200);
        if (pr <= 0) continue;
        if (!(pfd.revents & POLLIN)) continue;

        struct sockaddr_in addr;
        socklen_t len = sizeof(addr);
        int cfd = accept(g_listenFd, (struct sockaddr*) &addr, &len);
        if (cfd < 0) continue;

        // 记录来源 IP，不做拒绝（proot 容器需要从非回环地址访问）
        {
            char ip[INET_ADDRSTRLEN] = {0};
            inet_ntop(AF_INET, &addr.sin_addr, ip, sizeof(ip));
            static int s_connCount = 0;
            if (++s_connCount <= 20 || s_connCount % 50 == 0) {
                LOGI("[MCP] client %s:%d", ip, ntohs(addr.sin_port));
            }
        }

        std::thread(HandleClient, cfd).detach();
    }
}

} // namespace

// ============================================================
// 对外接口
// ============================================================
bool Start(int port, Handler handler) {
    if (g_running.load()) return true;
    if (port <= 1024 || port > 65535) return false;

    g_handler = std::move(handler);

    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) { LOGI("[MCP] socket() failed"); return false; }

    int opt = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons((uint16_t) port);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);   // 绑所有网卡，便于 proot 容器内访问

    if (bind(fd, (struct sockaddr*) &addr, sizeof(addr)) < 0) {
        LOGI("[MCP] bind 0.0.0.0:%d failed (errno=%d)", port, errno);
        close(fd);
        return false;
    }
    if (listen(fd, kMaxClients) < 0) {
        LOGI("[MCP] listen failed");
        close(fd);
        return false;
    }

    g_listenFd = fd;
    g_running.store(true);
    g_acceptThread = std::thread(AcceptLoop);

    LOGI("[MCP] listening on http://0.0.0.0:%d/mcp", port);
    return true;
}

void Stop() {
    if (!g_running.exchange(false)) return;
    if (g_listenFd >= 0) { ::shutdown(g_listenFd, SHUT_RDWR); close(g_listenFd); g_listenFd = -1; }
    if (g_acceptThread.joinable()) g_acceptThread.join();
    LOGI("[MCP] stopped");
}

bool IsRunning() { return g_running.load(); }

} // namespace McpHttp