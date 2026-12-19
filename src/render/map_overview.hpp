// render::MapOverview: the whole map as one texel per cell, for the minimap, the Original radar window and the
// map previews (docs/large-maps.md "MapOverview"; spec docs/superpowers/specs/2026-12-18-huge-map-storage-design.md
// 6.10). Stage 1 (this file): classic maps, every update repaints everything and compares 64 x 64 blocks.
// Pixels are bytes R, G, B, A in memory (formats::Rgba), alpha 255, not masked by the shroud, no units.
#pragma once

#include <SDL3/SDL_rect.h>

#include <array>
#include <cstdint>
#include <functional>
#include <vector>

namespace d2k::formats { struct MapFile; }
namespace d2k::game {
class World;
}

namespace d2k::render {

class MapOverview {
  public:
    enum class Palette : std::uint8_t { Tiles, OriginalRadar };
    using SideColour = std::function<std::uint32_t(int side)>;  // COLOURS.BIN shade 8 of the side

    static constexpr int kBlock = 64;  // change tracking unit (cells)

    // Before there is a World the lobby needs only one terrain image, with
    // starts in original tile order. No visibility planes or object lists.
    struct Preview {
        int width = 0, height = 0, cellsPerTexel = 1;
        std::vector<std::uint32_t> pixels;
        std::vector<std::array<int, 2>> spawns;
    };
    static Preview preview(const formats::MapFile& map, const std::vector<std::uint32_t>& tileColours);

    // tileColours[tile & 0x0FFF], as Minimap makes them (black past the table).
    // With no side-colour callback the caller draws buildings from the
    // visible/remembered object lists. Never bake hidden structures into that layer.
    MapOverview(std::vector<std::uint32_t> tileColours, SideColour sideColour);

    // Once per frame, BEFORE the session's view swap. By default update every
    // human. A single-view radar can request just its viewer's mask. The other
    // planes then read as unexplored until the next viewer or full update.
    void update(const game::World& w, int viewer = -1);
    // A new or restarted World: the next update starts a new generation (changes() then reports everything).
    void forgetWorld();

    bool ready() const { return ready_; }
    std::uint64_t generation() const { return generation_; }
    int width() const { return w_; }
    int height() const { return h_; }
    int mapWidth() const { return w_; }
    int mapHeight() const { return h_; }
    int cellsPerTexel() const { return 1; }

    const std::uint32_t* pixels(Palette p = Palette::Tiles) const;
    // Per texel: 0 = fully shrouded ((shroud & 0xF) == 1), 255 = shroud byte 0, 128 = anything else. A side without
    // shroud bytes: all 0. Terrain shows where the mask is not 0, a unit dot only where it is 255.
    const std::uint8_t* explored(int side) const;
    std::uint64_t exploredRevision(int side) const;

    // The current counter; appends one rectangle (cells) per 64 x 64 block changed after `since`. since == 0, or a
    // counter from before forgetWorld(), gives one rectangle for the whole map.
    std::uint64_t changes(std::uint64_t since, std::vector<SDL_Rect>& dirty) const;
    // The same, counting only that side's explored mask.
    std::uint64_t exploredChanges(int side, std::uint64_t since, std::vector<SDL_Rect>& dirty) const;

    struct OverviewWindow {
        const std::uint32_t* pixels = nullptr;
        const std::uint8_t* explored = nullptr;
        int originX = 0, originY = 0, cells = 0;
        std::uint64_t revision = 0;
    };
    // cells x cells texels 1:1 around a cell with that side's mask. Origin per axis: clamp(centre - cells / 2, 0,
    // mapSize - cells); a map smaller than cells is centred (-(cells - mapSize) / 2); padding 0xFF000000, mask 0.
    // Pointers stay valid until the next update, forgetWorld or window.
    OverviewWindow window(int side, int cellX, int cellY, int cells, Palette p);

  private:
    static constexpr int kSides = 8;
    void blockRect(int bx, int by, SDL_Rect& r) const;

    std::vector<std::uint32_t> tileColours_;
    SideColour sideColour_;
    int w_ = 0, h_ = 0, bw_ = 0, bh_ = 0;
    std::uint8_t viewers_ = 0;
    bool ready_ = false, newGeneration_ = true;
    std::uint64_t generation_ = 0, counter_ = 0, generationStart_ = 0;
    std::vector<std::uint32_t> tiles_, radar_;
    std::vector<std::uint8_t> unseen_;
    std::array<std::vector<std::uint8_t>, kSides> explored_;
    std::vector<std::uint64_t> blockRev_;                          // pixels or any mask
    std::array<std::vector<std::uint64_t>, kSides> exploredRev_;   // per side mask only
    std::array<std::uint64_t, kSides> exploredSideRev_{};
    std::vector<std::uint32_t> winPx_;
    std::vector<std::uint8_t> winMask_;
};

}  // namespace d2k::render
