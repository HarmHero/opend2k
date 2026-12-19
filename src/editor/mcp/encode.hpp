#pragma once
// Small encoders for the editor's MCP server (docs/editor-mcp.md): JSON text out (the reader is formats/json.hpp),
// base64, and a PNG writer for the schematic previews (8-bit palette images; zlib through formats/compress when the
// build has it, stored blocks otherwise). Pure: no OS calls.

#include "formats/json.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace d2k::editor::mcp {

// "text" with JSON escapes, quotes included.
std::string quote(std::string_view s);
// A parsed value back as compact JSON text (ids, forwarded arguments).
std::string dump(const formats::json::Value& v);
std::string base64(const std::vector<std::uint8_t>& bytes);

// An indexed image: `pixels` = w * h palette indices, `palette` = RGB triples (at most 256).
std::vector<std::uint8_t> encodePng(int w, int h, const std::vector<std::uint8_t>& pixels, const std::vector<std::array<std::uint8_t, 3>>& palette);

}  // namespace d2k::editor::mcp
