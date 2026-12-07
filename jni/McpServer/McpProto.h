#pragma once
/**
 * MCP 协议层（JSON-RPC 2.0 over HTTP）
 * 支持方法：initialize、ping、notifications 系列、tools/list、tools/call
 * 版本：2025-06-18（并兼容 2024-11-05、2025-03-26）
 *
 * 返回空字符串表示 notification（协议要求不回包）。
 */
#include <string>

namespace McpProto {
    std::string HandleRequest(const std::string& body);
}