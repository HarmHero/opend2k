#pragma once
// The MCP server's protocol side (docs/editor-mcp.md): JSON-RPC 2.0 messages, one per line (the MCP stdio transport),
// with initialize, ping, tools/list and tools/call. Pure: lines in, lines out. The same class answers on stdin /
// stdout (`d2k --mcp`, headless) and on the running game's live link (requests forwarded by `d2k --mcp`).

#include "editor/mcp/tools.hpp"

#include <functional>
#include <string>

namespace d2k::editor::mcp {

constexpr const char* kProtocolVersion = "2025-06-18";

class Server {
public:
    explicit Server(EditorTools& tools, bool linkTools = false) : tools_(tools), linkTools_(linkTools) {}
    // One request / notification line in; the response line ("" for a notification or a response we were sent).
    std::string handle(const std::string& line);
    // The stdio server answers connect_game / disconnect_game itself (the link): set by the stdio main.
    std::function<ToolResult(const std::string& name, const formats::json::Value& args)> linkCall;
    std::string serverName = "opend2k-editor";
    std::string version = "0";

    static std::string result(const std::string& idJson, const std::string& resultJson);
    static std::string error(const std::string& idJson, int code, const std::string& message);
    static std::string toolResult(const ToolResult& r);

private:
    EditorTools& tools_;
    bool linkTools_;
};

}  // namespace d2k::editor::mcp
