#include "game/fog.hpp"

#include <algorithm>

namespace d2k::game {

void FogOfWar::reset() {
    w_ = h_ = 0;
    viewer_ = 0;
    seen_.clear();
    fog_.clear();
    changes_.clear();
    ++frame_;
    memory_.clear();
    ghosts_.clear();
    unitEdits_.clear();
    buildingEdits_.clear();
    hid_.clear();
    applied_ = false;
}

bool FogOfWar::enemy(const World& w, int side) const { return w.diplomacy(side & 7, viewer_ & 7) != 0; }

// The circle of `radius` (0..7) around (cx, cy), as RevealCircle 0x44e3b0 draws it on the shroud.
void FogOfWar::stamp(const World& w, int cx, int cy, int radius) {
    const int r = std::clamp(radius, 0, 7), n = 2 * r + 1;
    for (int row = 0; row < n; ++row) {
        const int y = cy - r + row;
        if (y < 0 || y >= h_) continue;
        for (int col = 0; col < n; ++col) {
            const int x = cx - r + col;
            if (x < 0 || x >= w_ || w.sightCircle(r, row, col) != 0) continue;
            seen_[std::size_t(y) * std::size_t(w_) + std::size_t(x)] = 1;
        }
    }
}

bool FogOfWar::footprintSeen(const World& w, const Building& b) const {
    const auto& t = w.buildingTemplate(b);
    const int fw = std::max(1, int(t.artWidth) / 32), fh = std::max(1, int(t.artHeight) / 32);
    for (int y = 0; y < fh; ++y)
        for (int x = 0; x < fw; ++x)
            if (visible(b.tileX + x, b.tileY + y)) return true;
    return false;
}

const FogOfWar::Memory* FogOfWar::memoryOf(int side, int index) const {
    for (const Memory& m : memory_)
        if (m.b.side == side && m.b.index == index && m.live) return &m;
    return nullptr;
}

void FogOfWar::update(const World& w, int viewer) {
    const int cw = w.width(), ch = w.height();
    if (cw != w_ || ch != h_ || (viewer & 7) != viewer_) {
        reset();
        w_ = cw;
        h_ = ch;
        viewer_ = viewer & 7;
    }
    const std::size_t n = std::size_t(std::max(w_, 0)) * std::size_t(std::max(h_, 0));
    seen_.assign(n, 0);
    fog_.resize(n, 0);
    changes_.clear();
    ++frame_;
    if (n == 0) return;
    // Sight: the viewer's side and its allies (as the shroud: revealUnitsSliceOf, revealBuildingType).
    const auto& sides = w.sides();
    for (int s = 0; s < int(sides.size()); ++s) {
        if (enemy(w, s)) continue;
        const Side& sd = sides[std::size_t(s)];
        for (int i = sd.firstUnit; i != -1; i = sd.nextObject(i)) {
            const Unit& u = sd.units[std::size_t(i)];
            const int sight = w.unitTemplate(u).sightRadius;
            if (!u.alive || sight == 0 || (u.flags & unit_flags::kCarried)) continue;
            stamp(w, w.coords().t8(u.blockToX), w.coords().t8(u.blockToY), sight);  // (bytes up to 255, as the shroud)
        }
        for (int i = sd.firstBuilding; i != -1; i = sd.nextObject(i)) {
            const Building& b = sd.buildings[std::size_t(i)];
            if (!b.alive) continue;
            const auto& t = w.buildingTemplate(b);
            stamp(w, (t.artWidth >> 6) + w.coords().t8(b.tileX), (t.artHeight >> 6) + w.coords().t8(b.tileY), t.sightRadius);
        }
    }
    for (int y = 0; y < h_; ++y) {
        int begin = -1;
        for (int x = 0; x < w_; ++x) {
            const std::size_t i = std::size_t(y) * std::size_t(w_) + std::size_t(x);
            const auto value = std::uint8_t(!seen_[i] && (w.shroudOf(viewer_, x, y) & 0xF) != 1);
            if (value != fog_[i]) {
                fog_[i] = value;
                if (begin < 0) begin = x;
            } else if (begin >= 0) {
                changes_.push_back({begin, x, y});
                begin = -1;
            }
        }
        if (begin >= 0) changes_.push_back({begin, w_, y});
    }
    // Memory: what is seen now replaces what was remembered of that slot; a remembered building whose slot no longer
    // holds it is forgotten once a cell of it is seen (it is gone), otherwise it stays as a ghost.
    for (Memory& m : memory_) {
        const Side& sd = sides[std::size_t(m.b.side & 7)];
        const bool inPool = m.b.index >= 0 && std::size_t(m.b.index) < sd.buildings.size();
        m.live = inPool && same(m.b, sd.buildings[std::size_t(m.b.index)]);
    }
    for (int s = 0; s < int(sides.size()); ++s) {
        if (!enemy(w, s)) continue;
        const Side& sd = sides[std::size_t(s)];
        for (int i = sd.firstBuilding; i != -1; i = sd.nextObject(i)) {
            const Building& b = sd.buildings[std::size_t(i)];
            if (!b.alive || !footprintSeen(w, b)) continue;
            auto it = std::find_if(memory_.begin(), memory_.end(),
                                   [&](const Memory& m) { return m.live && m.b.side == b.side && m.b.index == b.index; });
            if (it != memory_.end()) it->b = b;
            else memory_.push_back({b, true});
        }
    }
    // Forget: gone and seen gone, or gone while it was dying (state 17: the viewer saw it destroyed).
    memory_.erase(std::remove_if(memory_.begin(), memory_.end(),
                                 [&](const Memory& m) { return !m.live && (footprintSeen(w, m.b) || m.b.state == 17); }),
                  memory_.end());
    ghosts_.clear();
    for (const Memory& m : memory_)
        if (!m.live) ghosts_.push_back(m.b);
}

bool FogOfWar::hidesUnit(const World& w, const Unit& u) const {
    if (!ready() || !enemy(w, u.side)) return false;
    return !visible(u.tileX(), u.tileY());
}

bool FogOfWar::hidesBuilding(const World& w, const Building& b) const {
    if (!ready() || !b.alive || !enemy(w, b.side) || footprintSeen(w, b)) return false;
    const Memory* m = memoryOf(b.side, b.index);
    return !(m && same(m->b, b));
}

const Building* FogOfWar::remembered(const World& w, const Building& b) const {
    if (!ready() || !b.alive || !enemy(w, b.side) || footprintSeen(w, b)) return nullptr;
    const Memory* m = memoryOf(b.side, b.index);
    return m && same(m->b, b) ? &m->b : nullptr;
}

int FogOfWar::rememberedSideAt(int x, int y) const {
    // (The cells it occupied: MinX..MaxX, MinY..MaxY.)
    for (const Memory& m : memory_)
        if (x >= m.b.tileX && y >= m.b.tileY && x <= std::max(m.b.maxX, m.b.tileX) && y <= std::max(m.b.maxY, m.b.tileY))
            return m.b.side;
    return -1;
}

void FogOfWar::apply(World& w) {
    if (applied_ || !ready()) return;
    applied_ = true;
    unitEdits_.clear();
    buildingEdits_.clear();
    hid_.assign(8 * kHidStride, 0);  // (32 KB once per frame)
    auto& sides = w.sides();
    for (int s = 0; s < int(sides.size()); ++s) {
        if (!enemy(w, s)) continue;
        Side& sd = sides[std::size_t(s)];
        for (int i = sd.firstUnit; i != -1; i = sd.nextObject(i)) {
            Unit& u = sd.units[std::size_t(i)];
            if (!u.alive || (u.flags & unit_flags::kNotDrawn) || !hidesUnit(w, u)) continue;
            unitEdits_.push_back({s, i, u.flags});
            u.flags |= unit_flags::kNotDrawn;
            if (std::size_t(i) < kHidStride) hid_[std::size_t(s & 7) * kHidStride + std::size_t(i)] = 1;
        }
        for (int i = sd.firstBuilding; i != -1; i = sd.nextObject(i)) {
            Building& b = sd.buildings[std::size_t(i)];
            const Building* m = remembered(w, b);
            if (!m) continue;
            buildingEdits_.push_back({s, i, b});
            const bool selected = b.selected;
            b = *m;
            b.selected = selected;  // (the selection is the viewer's own)
        }
    }
}

void FogOfWar::restore(World& w) {
    if (!applied_) return;
    applied_ = false;
    auto& sides = w.sides();
    for (auto it = buildingEdits_.rbegin(); it != buildingEdits_.rend(); ++it)
        sides[std::size_t(it->side)].buildings[std::size_t(it->index)] = it->live;
    for (auto it = unitEdits_.rbegin(); it != unitEdits_.rend(); ++it)
        sides[std::size_t(it->side)].units[std::size_t(it->index)].flags = it->flags;
    unitEdits_.clear();
    buildingEdits_.clear();
}

}  // namespace d2k::game
