#pragma once
// Minimap (Enhanced mode): average tiles or a detailed top-down view with the objects the
// original radar shows (Radar_Rebuild 0x462140 rules, as in ClassicSidebar::drawRadar: shrouded
// cells black, buildings by the cell's owner, units only on fully revealed cells, enemy cloaked
// units hidden, flyers only when ornithopters, worms in their own colour; COLOURS.BIN shade 8).
// Like the original it is only on with an outpost and power >= 100 % (World::radarActive);
// otherwise the session shows the house logo (or, Minimap without radar: Navigate, a black box with
// only the camera rectangle, rebuild(blank)). Drawn crisp (nearest, integer factor when it fits).

#include "formats/bintables.hpp"
#include "formats/r16.hpp"
#include "game/world.hpp"
#include "render/map_renderer.hpp"

#include <memory>
#include <vector>

struct SDL_Renderer;
struct SDL_Texture;
#include <SDL3/SDL_rect.h>

namespace d2k::render {

namespace radar { class Large; }

class Minimap {
public:
    Minimap(SDL_Renderer* r, const formats::R16File& tiles, const formats::HouseColours& colours);
    ~Minimap();
    Minimap(const Minimap&) = delete;
    Minimap& operator=(const Minimap&) = delete;

    // Optional source for the Detailed look. The game owns these textures.
    // 3D supplies a top-down pass, 2D its baked chunks or the active tile atlas.
    struct Ground {
        const TileAtlas* atlas = nullptr;
        const TerrainLayer* layer = nullptr;
        SDL_Texture* overhead = nullptr;
        std::uint64_t revision = 0;
        bool operator==(const Ground&) const = default;
    };
    // Call on a new world, reload or change of viewer, even at the same size.
    void reset(const game::World& w, int side);
    radar::Large* large() const { return large_.get(); }
    // Navigate without radar is blank, including in Detailed mode.
    void rebuild(const game::World& w, int side = 0, bool blank = false, const Ground* ground = nullptr);
    // Draws into `area` (screen pixels), preserving aspect ratio, with the camera rectangle.
    // alpha < 1: the phone layout's see-through radar (background, map and view box faded).
    // fitArea: the compact map uses all available space even between integer zoom levels.
    // footprint (Graphics: 3D): the camera's ground footprint, a polygon in world pixels already
    // clipped to the map, drawn instead of the 2D rectangle (empty: no frame at all).
    void draw(const SDL_FRect& area, const Camera& cam, int viewW, int viewH, float alpha = 1.0f, bool background = true,
              const std::vector<SDL_FPoint>* footprint = nullptr, bool fitArea = false);
    // Choose the frame before rebuilding. The previous frame's power and detail
    // state must not affect layout. fitArea uses the exact fractional scale.
    SDL_FRect placement(const SDL_FRect& area, bool fitArea) const;
    // World pixels -> screen pixels in the last drawn placement (false before the first draw).
    bool worldToScreen(float wx, float wy, float& sx, float& sy) const;
    // Converts a screen point inside the last drawn area to world pixels; false if outside.
    bool screenToWorld(float sx, float sy, float& wx, float& wy) const;

private:
    struct Detail;
    std::unique_ptr<Detail> detail_;
    std::unique_ptr<radar::Large> large_;
    void drawLarge(const SDL_FRect& area, const Camera& cam, int viewW, int viewH, float alpha, bool background,
                   const std::vector<SDL_FPoint>* footprint);
    bool detailed_ = false;
    SDL_Renderer* r_;
    std::vector<formats::Rgba> tileColour_;
    const formats::HouseColours& colours_;
    SDL_Texture* tex_ = nullptr;
    std::vector<formats::Rgba> px_;
    // Fog of war (render/fog_view.hpp): the grey of the fogged cells over the map image, under the unit marks.
    SDL_Texture* fogTex_ = nullptr;
    std::vector<formats::Rgba> fogPx_;
    bool fogShown_ = false;
    int w_ = 0, h_ = 0;
    float dx_ = 0, dy_ = 0, scale_ = 1;  // last drawn placement
};

}  // namespace d2k::render
