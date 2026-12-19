#pragma once
// The fog of war of the frame being drawn (game/fog.hpp, docs/fog-of-war.md). The session updates its FogOfWar,
// applies it to the World (hidden enemy units get kNotDrawn, enemy buildings out of sight their remembered state) and
// opens a FogScope around the whole frame; the renderers read it here, so it needs no new parameter through their
// interfaces:
//   - SoftShroud (Enhanced 2D soft shroud and the 3D mask) keeps explored ground in its own mask channel for dust,
//   - MapRenderer draws classic edges and the remembered ghosts,
//   - the renderers skip an enemy building the viewer has never seen as it is (fogHidesBuilding),
//   - the minimap shades the fogged cells and leaves out what is hidden.
// No fog (rule off, Original without the rule, no battle): null, and every renderer draws exactly as before.

#include "game/fog.hpp"
#include "game/shroud_edge.hpp"

namespace d2k::render {

inline const game::FogOfWar*& fogSlot() {
    static const game::FogOfWar* fog = nullptr;
    return fog;
}
// The frame's fog of war (null = none).
inline const game::FogOfWar* currentFog() { return fogSlot(); }

class FogScope {
public:
    explicit FogScope(const game::FogOfWar* fog) : prev_(fogSlot()) { fogSlot() = fog && fog->ready() ? fog : nullptr; }
    ~FogScope() { fogSlot() = prev_; }
    FogScope(const FogScope&) = delete;
    FogScope& operator=(const FogScope&) = delete;

private:
    const game::FogOfWar* prev_;
};

// An enemy building the viewer never saw as it is now, out of sight: not drawn, not picked.
inline bool fogHidesBuilding(const game::World& w, const game::Building& b) {
    const game::FogOfWar* f = currentFog();
    return f && f->hidesBuilding(w, b);
}

// The darkness the fog adds over a fogged cell (the shroud's black at this alpha: the grey of the explored ground).
inline constexpr float kFogDarkness = 0.5f;

inline constexpr std::uint32_t fogTexel(std::uint32_t field, float amount, bool sandstorm) {
    // ABGR8888. Only the storm shader and its 2D fallback see the red
    // channel. Keeping full shroud in alpha lets all depth, lighting and
    // raised dust passes continue to sample the undisturbed coverage.
    if (sandstorm) return (field & 0xff000000u) | std::uint32_t(amount * 255.f + .5f);
    const float alpha = float(field >> 24) / 255.0f;
    const float combined = 1.f - (1.f - alpha) * (1.f - amount * kFogDarkness);
    return std::uint32_t(combined * 255.f + .5f) << 24;
}

// A still, low-contrast wash on the detailed radar. Blending a fixed
// colour into memory leaves moving marks readable and keeps cached map
// patches valid when only the battlefield wind changes.
inline constexpr std::uint32_t radarDust(int x, int y) {
    auto band = [](unsigned a) {
        const unsigned p = a & 31u;
        return p < 16 ? p : 32 - p;
    };
    const unsigned shade = (band(x + 2 * y) + band(3 * y - x)) / 2;
    return 0x78000000u | ((24 + shade) << 16) | ((36 + shade) << 8) | (48 + shade);
}

// The same eight neighbours and frame variants as the classic shroud.
// Hidden and off-map neighbours count as covered. Only explored cells get
// this translucent layer, and a visible cell never gets an edge.
inline int classicFogFrame(const game::FogOfWar& fog, int x, int y) {
    if (!fog.fogged(x, y)) return 0;
    unsigned covered = 0, bit = 1;
    for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx) {
            if (!dx && !dy) continue;
            if (!fog.visible(x + dx, y + dy)) covered |= bit;
            bit <<= 1;
        }
    return game::shroudEdgeFrame(x, y, static_cast<std::uint8_t>(covered));
}

// Treat the edge intensity as coverage. Subtracting a scaled shroud piece
// would turn dark terrain black and leave a seam against a half-black tile.
inline constexpr std::uint8_t classicFogAlpha(unsigned level) {
    return static_cast<std::uint8_t>((level > 31 ? 31 : level) * (255.f * kFogDarkness / 31.f) + .5f);
}

}  // namespace d2k::render
