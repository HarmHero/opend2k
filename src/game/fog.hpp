#pragma once
// Fog of war (not original; docs/fog-of-war.md). Requested by Mihail (Discord, "dynamic fog" in PvP), snowgoos and
// strategyfun (YouTube co-op stream): the original's shroud never closes again, so a versus player keeps seeing the
// whole enemy base once it was scouted. With the rule on, the explored cells that none of the viewer's (or an ally's)
// units and buildings sees right now turn grey; enemy units there are hidden, enemy buildings there show the state the
// viewer last saw (a building put up out of sight stays unseen, one destroyed out of sight stays as a remembered
// "ghost" until the cell is seen again).
//
// Presentation and picking only, per viewer: the simulation never reads it (units still fire at what is in their
// weapon range, as with the original shroud), so it cannot desync a multiplayer game and every peer keeps its own.
// Pure (no SDL): the renderers and the session read it, game_test checks it.
//
// Sight is the original shroud's (re/notes/shroud.md): every unit of the viewer's side and its allies (diplomacy 0)
// with a sight radius, not carried, sees the CIRCLES.BIN circle of its radius around its BlockTo cell; every building
// of those sides sees its template's circle around the centre of its art (FUN_0044e330).

#include "game/world.hpp"

#include <cstdint>
#include <vector>

namespace d2k::game {

class FogOfWar {
public:
    // A new map / a new World: nothing seen, nothing remembered.
    void reset();
    // `viewer`'s sight of the current tick (call once per drawn frame; cheap: one circle per own object). Remembers the
    // enemy buildings it sees and forgets those seen gone.
    void update(const World& w, int viewer);

    bool ready() const { return w_ > 0 && h_ > 0; }
    int viewer() const { return viewer_; }
    int width() const { return w_; }
    int height() const { return h_; }
    // Seen right now (off the map: false).
    bool visible(int x, int y) const {
        return x >= 0 && y >= 0 && x < w_ && y < h_ && seen_[std::size_t(y) * std::size_t(w_) + std::size_t(x)] != 0;
    }
    // Per cell: 1 = explored by the viewer (not fully shrouded) but not seen right now - the grey cells.
    const std::vector<std::uint8_t>& fogCells() const { return fog_; }
    // Changed parts of the presentation mask. The radar can patch the reduced
    // image without a second sweep of the world or of the whole fog plane.
    struct Span { int x0, x1, y; };
    const std::vector<Span>& changes() const { return changes_; }
    std::uint64_t frame() const { return frame_; }
    bool fogged(int x, int y) const {
        return x >= 0 && y >= 0 && x < w_ && y < h_ && fog_[std::size_t(y) * std::size_t(w_) + std::size_t(x)] != 0;
    }

    // An enemy (diplomacy != 0 towards the viewer) unit whose cell is not seen right now.
    bool hidesUnit(const World& w, const Unit& u) const;
    // An enemy building none of whose cells is seen right now and that the viewer never saw as it is now (put up out
    // of sight, or in a slot whose old building it remembers): not drawn, not picked.
    bool hidesBuilding(const World& w, const Building& b) const;
    // The last seen state of a live enemy building that is out of sight now (null: seen now, or never seen).
    const Building* remembered(const World& w, const Building& b) const;
    // Remembered enemy buildings that are no longer there (destroyed, sold, or their slot reused) while out of sight:
    // drawn as they were last seen until one of their cells is seen again.
    const std::vector<Building>& ghosts() const { return ghosts_; }
    // The side of the remembered (live or ghost) enemy building covering cell (x, y), -1 = none (the minimap of a
    // fogged cell).
    int rememberedSideAt(int x, int y) const;

    // Render-time edits of the World (as the drawn motion: applied for the draw, undone right after, before any tick or
    // input): hidden units get kNotDrawn, enemy buildings out of sight show their remembered state. restore() puts every
    // changed byte back, so the simulation (and the sync hash) never sees them.
    void apply(World& w);
    void restore(World& w);
    bool applied() const { return applied_; }
    // The last apply() hid this enemy unit (out of sight; it was not already kNotDrawn). Kept after restore() until the
    // next apply(), for the render-only fades (render/fog_fade.hpp).
    bool hidUnit(int side, int index) const {
        const std::size_t k = std::size_t(side & 7) * kHidStride + std::size_t(index);
        return index >= 0 && std::size_t(index) < kHidStride && k < hid_.size() && hid_[k] != 0;
    }

private:
    struct Memory {
        Building b;          // the state last seen
        bool live = true;    // the slot still holds that building
    };
    static bool same(const Building& a, const Building& b) {
        return a.alive && b.alive && a.type == b.type && a.tileX == b.tileX && a.tileY == b.tileY && a.timeAdded == b.timeAdded;
    }
    bool footprintSeen(const World& w, const Building& b) const;
    bool enemy(const World& w, int side) const;
    const Memory* memoryOf(int side, int index) const;
    void stamp(const World& w, int cx, int cy, int radius);

    int w_ = 0, h_ = 0, viewer_ = 0;
    std::vector<std::uint8_t> seen_, fog_;
    std::vector<Span> changes_;
    std::uint64_t frame_ = 0;
    std::vector<Memory> memory_;  // enemy buildings seen (any side but the viewer's and its allies')
    std::vector<Building> ghosts_;

    struct UnitEdit {
        int side, index;
        std::uint32_t flags;
    };
    struct BuildingEdit {
        int side, index;
        Building live;
    };
    static constexpr std::size_t kHidStride = 4096;  // (pool slots per side in hid_: more than any pool holds)
    std::vector<std::uint8_t> hid_;                  // hidUnit, per side * kHidStride + slot
    std::vector<UnitEdit> unitEdits_;
    std::vector<BuildingEdit> buildingEdits_;
    bool applied_ = false;
};

}  // namespace d2k::game
