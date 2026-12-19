#pragma once
// The editor's MCP tools (docs/editor-mcp.md, spec docs/superpowers/specs/2026-12-19-editor-mcp-design.md): what an AI
// assistant may do with the map editor, the generator and the mission layer. Every write goes through the editor
// core's own actions and history (one undo step per call), so in the live link (the running game) each change shows
// at once and Ctrl+Z takes it back. Pure: no SDL, no sockets; files only through the ToolHost.
//
// IP rule (owner 2026-12-19): whatever the AI reads goes to the AI company's servers. Original maps and missions are
// the player's copy of copyrighted game data: list_maps marks them, open_map refuses them (the player saves a copy in
// the editor first), and nothing here ever sends original tile art (previews are schematic colours).

#include "editor/editor_core.hpp"
#include "formats/json.hpp"

#include <string>
#include <vector>

namespace d2k::editor::mcp {

struct MapEntry {
    std::string name;      // what open_map takes (a user map's stem)
    std::string title;     // the map's own name
    std::string source;    // "user map" | "original game data" | "OpenD2K mission"
    int width = 0, height = 0, players = 0;
    bool mission = false, original = false, playable = false;
};

// What the tools need from where they run (the headless server or the running game's editor screen).
class ToolHost {
public:
    virtual ~ToolHost() = default;
    virtual EditorCore& core() = 0;
    virtual std::vector<MapEntry> listMaps() = 0;
    // A user map by stem. Originals are refused by the tools before this is called.
    virtual bool openUserMap(const std::string& stem, std::string& err) = 0;
    // A new empty map (tileset "BLOXBGBS" ...), mission or skirmish. Replaces the open document (no undo across it).
    virtual bool newMap(int w, int h, const std::string& tileset, bool mission, std::string& err) = 0;
    // Saves the document under the user maps folder: `title` "" = the current user map (or "MAP" for a new one);
    // `copy` = always a new package. `stem` = the package name written.
    virtual bool save(const std::string& title, bool copy, std::string& stem, std::string& err) = 0;
    // The running game only: starts the editor's Test game. Headless: false + a message.
    virtual bool live() const = 0;
    virtual bool test(std::string& err) = 0;
    // After a tool changed something (the game shows it: a status line, the Mission tab for mission tools).
    virtual void changed(const std::string& tool, const std::string& summary, bool mission) {
        (void)tool, (void)summary, (void)mission;
    }
    // Waits for the generator's background run (headless: blocks; the game: also blocks, it is short).
    virtual void finishGenerator() = 0;
};

struct ToolResult {
    std::string text;              // the summary for the AI
    bool error = false;
    std::vector<std::uint8_t> png;  // preview: an image content block
};

class EditorTools {
public:
    explicit EditorTools(ToolHost& host) : host_(host) {}
    // The "tools" array of tools/list (JSON text). `linkTools` adds connect_game / disconnect_game (the stdio server).
    std::string listJson(bool linkTools) const;
    ToolResult call(const std::string& name, const formats::json::Value& args);
    static bool known(const std::string& name);

private:
    ToolHost& host_;
};

// Shared with tests: the schematic preview (palette indices per pixel, cell size `scale`).
std::vector<std::uint8_t> schematicPng(const EditorCore& core, int scale, int* outW = nullptr, int* outH = nullptr);
// The terrain-class letter of a cell (get_region): '.' sand, '#' rock, '~' dunes, '^' cliff, '%' other / rough,
// 's' / 'S' thin / thick spice on sand.
char cellLetter(const EditorCore& core, int x, int y);

}  // namespace d2k::editor::mcp
