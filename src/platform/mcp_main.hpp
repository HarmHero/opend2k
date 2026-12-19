#pragma once
// `d2k --mcp`: the map editor's MCP server for AI assistants (docs/editor-mcp.md).

#include <string>

namespace d2k::platform {

struct Options;
struct Settings;

int runMcp(const Options& opt, const Settings& settings);
// <prefPath>/editor-link.txt: the running game's live-link port while its "AI assistant" switch is on.
std::string editorLinkFile();

}  // namespace d2k::platform
