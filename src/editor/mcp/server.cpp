#include "editor/mcp/server.hpp"

#include "editor/mcp/encode.hpp"

namespace d2k::editor::mcp {

using formats::json::Value;

std::string Server::result(const std::string& id, const std::string& r) { return "{\"jsonrpc\":\"2.0\",\"id\":" + id + ",\"result\":" + r + "}"; }
std::string Server::error(const std::string& id, int code, const std::string& m) {
    return "{\"jsonrpc\":\"2.0\",\"id\":" + id + ",\"error\":{\"code\":" + std::to_string(code) + ",\"message\":" + quote(m) + "}}";
}
std::string Server::toolResult(const ToolResult& r) {
    std::string c = "[{\"type\":\"text\",\"text\":" + quote(r.text) + "}";
    if (!r.png.empty()) c += ",{\"type\":\"image\",\"mimeType\":\"image/png\",\"data\":\"" + base64(r.png) + "\"}";
    c += "]";
    return "{\"content\":" + c + ",\"isError\":" + (r.error ? "true" : "false") + "}";
}

std::string Server::handle(const std::string& line) {
    if (line.find_first_not_of(" \t\r\n") == std::string::npos) return {};
    Value msg;
    std::string err;
    if (!formats::json::parse(line, msg, err) || msg.kind != Value::Object) return error("null", -32700, "Parse error: " + err);
    const Value* idv = formats::json::field(msg, "id");
    const std::string method = formats::json::str(msg, "method");
    if (method.empty()) return {};  // a response or garbage without a method: nothing to answer
    if (!idv) return {};            // notifications (notifications/initialized, cancelled ...)
    const std::string id = dump(*idv);
    static const Value kEmpty = [] {
        Value v;
        v.kind = Value::Object;
        return v;
    }();
    const Value* params = formats::json::field(msg, "params");
    const Value& p = params && params->kind == Value::Object ? *params : kEmpty;
    if (method == "initialize") {
        std::string pv = formats::json::str(p, "protocolVersion");
        if (pv.empty()) pv = kProtocolVersion;
        return result(id, "{\"protocolVersion\":" + quote(pv) + ",\"capabilities\":{\"tools\":{\"listChanged\":false}},\"serverInfo\":{\"name\":" +
                              quote(serverName) + ",\"version\":" + quote(version) +
                              "},\"instructions\":" +
                              quote("OpenD2K map editor: make and change maps, generated terrain and missions for OpenD2K (a Dune 2000 "
                                    "rebuild). Start with map_info / list_maps, or new_map / generate. Every change is one undo step; check_map "
                                    "after edits; save to keep the map as the player's user map. Original game maps are not available to you "
                                    "(the player's copy of copyrighted data). If the player has the game open with the editor and the AI "
                                    "assistant switch on, ask for the code and connect_game so they see every change live.") +
                              "}");
    }
    if (method == "ping") return result(id, "{}");
    if (method == "tools/list") return result(id, "{\"tools\":" + tools_.listJson(linkTools_) + "}");
    if (method == "tools/call") {
        const std::string name = formats::json::str(p, "name");
        const Value* av = formats::json::field(p, "arguments");
        const Value& args = av && av->kind == Value::Object ? *av : kEmpty;
        if (linkCall && (name == "connect_game" || name == "disconnect_game")) return result(id, toolResult(linkCall(name, args)));
        if (!EditorTools::known(name)) return error(id, -32602, "Unknown tool: " + name);
        ToolResult r;
        try {
            r = tools_.call(name, args);
        } catch (const std::exception& e) {
            r = {std::string("Internal error: ") + e.what(), true, {}};
        }
        return result(id, toolResult(r));
    }
    if (method == "resources/list") return result(id, "{\"resources\":[]}");
    if (method == "prompts/list") return result(id, "{\"prompts\":[]}");
    return error(id, -32601, "Method not found: " + method);
}

}  // namespace d2k::editor::mcp
