#pragma once
// The headless ToolHost (`d2k --mcp` with no game running): an EditorCore of its own with the services the game gives
// the editor (the tileset kit from the player's TILEATRn.BIN, the special-value table from TILEDATA.BIN, Templates.bin,
// TECHPOS.BIN, the generator), files only under the user maps folder through the editor's WriteGate. Pure C++ (no SDL,
// no sockets); the platform passes the folders.

#include "editor/mapgen_backend.hpp"
#include "editor/mcp/tools.hpp"
#include "editor/package.hpp"
#include "formats/bintables.hpp"
#include "formats/techpos.hpp"
#include "formats/templates.hpp"

#include <map>
#include <memory>
#include <string>

namespace d2k::editor::mcp {

class HeadlessHost final : public ToolHost {
public:
    // `dataDir` = the game's data folder ("" = none: only synthetic services through setTestServices),
    // `userMaps` = the user maps folder (the only place written), `maxSide` = the build's size limit.
    HeadlessHost(std::string dataDir, std::string userMaps, int maxSide);
    ~HeadlessHost() override;

    EditorCore& core() override { return core_; }
    std::vector<MapEntry> listMaps() override;
    bool openUserMap(const std::string& stem, std::string& err) override;
    bool newMap(int w, int h, const std::string& tileset, bool mission, std::string& err) override;
    bool save(const std::string& title, bool copy, std::string& stem, std::string& err) override;
    bool live() const override { return false; }
    bool test(std::string& err) override {
        err = "headless";
        return false;
    }
    void finishGenerator() override;

    // Tests without game data: a fixed kit / specials (the editor tests' synthetic tables). The tileset name only.
    void setTestServices(const TilesetKit* kit, const SpecialTable* specials, const formats::Templates* templates,
                         const formats::TileAtr* attributes);
    const std::string& userMapsDir() const { return gate_.root(); }
    // Stems in the data folder (originals): refused by open / never written.
    bool originalStem(const std::string& stem) const;

private:
    bool prepare(const std::string& tileset, const std::string& atr, std::string& err);
    const formats::TileAtr* attributesFor(const std::string& tilesetFile);
    void installServices();

    std::string dataDir_;
    WriteGate gate_;
    int maxSide_;
    EditorCore core_;
    std::string stem_;  // the user package open ("" = not saved yet)
    // Game data (loaded once; the attribute tables per tileset).
    bool baseLoaded_ = false;
    formats::Templates templates_;
    formats::TileData tileData_{};
    formats::TechPos techPos_{};
    bool haveTechPos_ = false;
    SpecialTable specials_;
    std::map<std::string, formats::TileAtr> attributes_;
    std::unique_ptr<TilesetKit> kit_;
    std::string kitFor_;
    const formats::TileAtr* currentAtr_ = nullptr;
    MapgenBackend* mapgen_ = nullptr;
    // Test services.
    bool test_ = false;
    const TilesetKit* testKit_ = nullptr;
    const SpecialTable* testSpecials_ = nullptr;
    const formats::Templates* testTemplates_ = nullptr;
    const formats::TileAtr* testAtr_ = nullptr;
};

// The data folder's tilesets with their attribute tables ("BLOXBGBS:TILEATR3" ...), those present only.
std::vector<std::string> tilesetsIn(const std::string& dataDir);
// The attribute table name of a tileset ("BLOXBGBS" -> "TILEATR3"), "" when unknown.
std::string attributeTableOf(const std::string& tileset);

}  // namespace d2k::editor::mcp
