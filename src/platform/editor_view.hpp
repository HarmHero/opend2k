#pragma once
// The map editor's view (spec 6.8): a paused preview World built from the document's export and drawn by the game's
// own MapRenderer (what the editor shows is what the game shows), in the player's 2D look (Original: 1x art;
// Enhanced and the 3D presets: the upscaled 2D art). Overlays drawn by the core's state: grid, passability, the brush
// ghost, the selection, symmetry axes, start numbers, validation marks. Plus the drawing services the chrome asks
// for: tool / tile / piece / object icons and the whole-map overview.

#include "editor/codec.hpp"
#include "editor/editor_core.hpp"
#include "editor/kit.hpp"
#include "platform/game_data.hpp"
#include "render/map_renderer.hpp"

#include <SDL3/SDL.h>

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace d2k::game {
class World;
}
namespace d2k::render {
class MapPreview;
class TileAtlas;
class SpriteCache;
class MapRenderer;
}

namespace d2k::platform {

class Ui;

class EditorView {
public:
    EditorView(SDL_Renderer* r, std::string dataDir, bool enhanced);
    ~EditorView();

    // The game data for the document's tileset (loaded once per tileset): the kit, the specials, the templates.
    // False + err when the data is missing.
    bool prepare(const std::string& tileset, const std::string& tileAtr, std::string& err);
    const editor::TilesetKit& kit() const { return *kit_; }
    const editor::SpecialTable& specials() const { return specials_; }
    const formats::Templates& templates() const { return data_->templates; }
    const GameData* data() const { return data_.get(); }
    bool ready() const { return data_ != nullptr && world_ != nullptr; }
    const std::string& loadedTileset() const { return loadedTileset_; }

    // Rebuilds the preview world from the document (after an edit: the preview is simply built again; at 128 x 128
    // that is one setup pass, spec 6.8).
    void rebuild(const editor::MapDocument& doc);
    int refusedObjects() const { return refused_; }  // objects the game's setup did not place (a check)

    // Draws the map and the overlays into `vp` (output pixels) with the camera (world pixels at the view's top-left,
    // zoom).
    void draw(const SDL_FRect& vp, const render::Camera& cam, const editor::EditorCore& core, Ui& ui, std::vector<editor::MapLabel>* labels);
    // Services for the chrome (spec 6.16).
    void drawIcon(const editor::IconRef& icon, const SDL_FRect& r, Ui& ui);
    void drawOverview(const SDL_FRect& r, const SDL_FRect& camCells);
    bool overviewToCell(const SDL_FRect& r, float sx, float sy, float& cx, float& cy) const;
    // Pictures for IconRef::Picture (thumbnails of copied parts, the browser's and the generator's previews).
    void setPicture(std::uint32_t id, int w, int h, const std::vector<std::uint32_t>& abgr);
    // A cell grid drawn with the loaded tileset's colours (one texel per cell, as the overview).
    void setCellPicture(std::uint32_t id, int w, int h, const std::vector<editor::CellData>& cells, const std::vector<std::uint8_t>* mask = nullptr);
    // A map drawn with its own tileset's art (render::MapPreview: terrain, spice, starts).
    void setMapPicture(std::uint32_t id, const formats::MapFile& map, const std::string& tilesetPath);
    bool hasPicture(std::uint32_t id) const { return pictures_.count(id) != 0 || (id == mapPictureId_ && mapPicture_); }
    void dropPicture(std::uint32_t id);
    // Frees the art and the preview (before a Test game: two sets of game art are never alive together, 4.1).
    void release();
    bool released() const { return !atlas_; }

private:
    void buildOverview(const editor::MapDocument& doc);
    SDL_Renderer* r_;
    std::string dataDir_;
    bool enhanced_;
    std::string loadedTileset_;
    std::unique_ptr<GameData> data_;
    std::unique_ptr<editor::TilesetKit> kit_;
    editor::SpecialTable specials_{};
    std::unique_ptr<render::TileAtlas> atlas_;
    std::unique_ptr<render::SpriteCache> sprites_;
    std::unique_ptr<render::MapRenderer> map_;
    std::unique_ptr<game::World> world_;
    game::Scenario scenario_;
    int refused_ = 0;
    std::map<std::uint32_t, SDL_Texture*> pictures_;
    std::unique_ptr<render::MapPreview> mapPicture_;
    std::uint32_t mapPictureId_ = 0;
    SDL_Texture* overview_ = nullptr;
    int overviewW_ = 0, overviewH_ = 0;
};

}  // namespace d2k::platform
