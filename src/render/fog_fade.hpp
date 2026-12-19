#pragma once
// Fog of war fades (docs/fog-of-war.md "Fades"). Render only; Enhanced 2D and every 3D preset (Graphics: Original keeps
// the instant switch). Asked by the owner: with the fog of war, enemy units and buildings popped in and out of sight while
// the grey fog itself fades over SoftShroud's 0.3 s.
//
// Once per drawn frame, after FogOfWar::apply (its hidden units carry kNotDrawn, FogOfWar::hidUnit) and after the drawn
// motion (the positions as drawn), on wall time (frame-rate independent):
// - an enemy unit the fog hid last frame and shows now fades in over kFade at its real position;
// - an enemy unit shown last frame and hidden by the fog now leaves a ghost: a copy of its Unit as last drawn (FROZEN
//   there: it never follows the real unit, which would show where it went) that fades out over kFade. Ghosts are only
//   drawn: never in the World, never picked, not on the minimap, never selected;
// - an enemy building the fog hid last frame (never seen as it is) and shows now fades in;
// - a remembered building ghost (FogOfWar::ghosts) dropped because its ground was seen gone dissolves over kFade.
// A unit or building that appears or disappears for any other reason (built, killed, entering a refinery, the first frame
// of a game or a load) switches at once, as without the fog. Nothing here is saved or hashed. Keys: side << 16 | pool slot,
// with the type and Unit::bornTick / Building::timeAdded as the identity guard against reused slots.
// The same plumbing as FlyerFade (render/flyer_fade.hpp): an alpha per drawn unit, ghost Unit copies with an index
// (kGhostIndex + n) that is never a pool slot. The renderers read the frame's fade through FogFadeScope / currentFogFade().

#include "game/fog.hpp"
#include "game/world.hpp"

#include <algorithm>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace d2k::render {

class FogFade {
public:
    static constexpr double kFade = 0.3;     // seconds (SoftShroud's kFogFadeSeconds)
    static constexpr int kGhostIndex = 4000;  // ghost Unit::index = kGhostIndex + n (FlyerFade: 3000+, FlyerGhosts: 2000+)
    static constexpr std::size_t kMaxGhosts = 256;

    struct FadingBuilding {
        game::Building b;  // as it was last drawn (a remembered ghost)
        float alpha = 1;
    };

    // Once per drawn frame (the fog applied to `w`). now: seconds, monotonic. demo > 0 (D2K_FOG_FADE_DEMO, checks only):
    // every alpha is `demo` and every enemy unit the fog hides gets a ghost where it is (one frame shows a fade).
    void update(const game::World& w, const game::FogOfWar& fog, double now, float demo = 0) {
        if (&w != world_ || w.gameTicks() < lastTick_ || fog.viewer() != viewer_ || !fog.ready()) clear();
        world_ = &w;
        lastTick_ = w.gameTicks();
        viewer_ = fog.viewer();
        if (!fog.ready()) return;
        const bool first = frame_ == 0;
        ++frame_;
        const auto& sides = w.sides();
        for (int s = 0; s < int(sides.size()); ++s) {
            if (w.diplomacy(s & 7, viewer_ & 7) == 0) continue;  // (own and allied: never hidden)
            const game::Side& sd = sides[std::size_t(s)];
            for (int i = sd.firstUnit; i >= 0; i = sd.nextObject(i)) {
                const game::Unit& u = sd.units[std::size_t(i)];
                if (!u.alive) continue;
                const bool hid = fog.hidUnit(s, i);
                if (!hid && (u.flags & game::unit_flags::kNotDrawn)) continue;  // (not drawn anyway: no track, no fade)
                const auto [it, added] = units_.try_emplace(key(s, i));
                UnitTrack& t = it->second;
                const bool known = !added && t.frame + 1 == frame_ && t.u.type == u.type && t.u.bornTick == u.bornTick;
                if (hid) {
                    if (known && t.shown && t.alpha > 0) addGhost(t, now);  // went out of sight: frozen where last drawn
                    t.shown = false;
                    t.u = u;
                } else {
                    if (!known) t.born = now - kFade;  // (new in sight, or the first frame: no fade)
                    else if (!t.shown) t.born = now;  // came into sight
                    t.shown = true;
                    t.u = u;
                    t.alpha = float(std::clamp((now - t.born) / kFade, 0.0, 1.0));
                    if (demo > 0) t.alpha = demo;
                }
                t.frame = frame_;
            }
            for (int i = sd.firstBuilding; i >= 0; i = sd.nextObject(i)) {
                const game::Building& b = sd.buildings[std::size_t(i)];
                if (!b.alive) continue;
                const bool shown = !fog.hidesBuilding(w, b);
                const auto [it, added] = buildings_.try_emplace(key(s, i));
                BuildingTrack& t = it->second;
                const bool known = !added && t.frame + 1 == frame_ && t.type == b.type && t.tileX == b.tileX && t.tileY == b.tileY &&
                                   t.timeAdded == b.timeAdded;
                if (!known) t.born = now - kFade;
                else if (shown && !t.shown) t.born = now;
                t.shown = shown;
                t.type = b.type;
                t.tileX = b.tileX;
                t.tileY = b.tileY;
                t.timeAdded = b.timeAdded;
                t.alpha = shown ? float(std::clamp((now - t.born) / kFade, 0.0, 1.0)) : 0.0f;
                if (shown && demo > 0) t.alpha = demo;
                t.frame = frame_;
            }
        }
        std::erase_if(units_, [&](const auto& kv) { return kv.second.frame != frame_; });
        std::erase_if(buildings_, [&](const auto& kv) { return kv.second.frame != frame_; });
        if (demo > 0)
            for (const auto& kv : units_)
                if (!kv.second.shown) addGhost(kv.second, now - kFade * (1.0 - demo), true);
        // Remembered ghosts the fog dropped this frame because their ground was seen (one seen dying, state 17, was
        // destroyed in sight: it goes as without the fog).
        if (!first)
            for (const game::Building& g : lastGhosts_) {
                const bool still = std::any_of(fog.ghosts().begin(), fog.ghosts().end(), [&](const game::Building& h) {
                    return h.side == g.side && h.index == g.index && h.type == g.type && h.tileX == g.tileX && h.tileY == g.tileY &&
                           h.timeAdded == g.timeAdded;
                });
                if (!still && g.state != 17 && dissolving_.size() < kMaxGhosts) dissolving_.push_back({g, now});
            }
        lastGhosts_ = fog.ghosts();
        if (demo > 0)
            for (const game::Building& g : fog.ghosts()) dissolving_.push_back({g, now - kFade * (1.0 - demo), true});
        std::erase_if(dissolving_, [&](const Dissolve& d) { return now - d.start >= kFade; });
        fading_.clear();
        for (const Dissolve& d : dissolving_) fading_.push_back({d.b, ghostAlpha(d.start, now)});
        std::erase_if(dissolving_, [](const Dissolve& d) { return d.demo; });  // (demo copies: this frame only)
        std::erase_if(ghosts_, [&](const Ghost& g) { return now - g.start >= kFade; });
        ghostUnits_.clear();
        for (Ghost& g : ghosts_) {
            g.alpha = g.a0 * ghostAlpha(g.start, now);
            ghostUnits_.push_back(g.u);
        }
        drawn_ = ghosts_;
        std::erase_if(ghosts_, [](const Ghost& g) { return g.demo; });
    }

    // The alpha of a drawn unit (a pool slot or a ghost, kGhostIndex + n); 1 when not fading.
    float unitAlpha(int side, int index) const {
        if (index >= kGhostIndex) {
            for (const Ghost& g : drawn_)
                if (g.u.index == index && g.u.side == side) return g.alpha;
            return 1.0f;
        }
        const auto it = units_.find(key(side, index));
        return it == units_.end() || !it->second.shown ? 1.0f : it->second.alpha;
    }
    float unitAlpha(const game::Unit& u) const { return unitAlpha(u.side, u.index); }
    // The fade-in of a drawn enemy building (1 when not fading; a remembered ghost's copy: 1).
    float buildingAlpha(const game::Building& b) const {
        const auto it = buildings_.find(key(b.side, b.index));
        if (it == buildings_.end()) return 1.0f;
        const BuildingTrack& t = it->second;
        if (t.type != b.type || t.tileX != b.tileX || t.tileY != b.tileY || t.timeAdded != b.timeAdded || !b.alive) return 1.0f;
        return t.shown ? t.alpha : 1.0f;
    }
    // The ghosts to draw this frame: units gone out of sight (frozen, fading out) and remembered buildings seen gone.
    const std::vector<game::Unit>& ghosts() const { return ghostUnits_; }
    const std::vector<FadingBuilding>& fadingBuildings() const { return fading_; }

    void clear() {
        units_.clear();
        buildings_.clear();
        ghosts_.clear();
        ghostUnits_.clear();
        drawn_.clear();
        dissolving_.clear();
        fading_.clear();
        lastGhosts_.clear();
        frame_ = 0;
        world_ = nullptr;
    }

private:
    struct UnitTrack {
        game::Unit u;
        double born = 0;
        float alpha = 1;
        bool shown = false;
        std::uint64_t frame = 0;
    };
    struct BuildingTrack {
        int type = -1, tileX = 0, tileY = 0;
        std::uint32_t timeAdded = 0;
        double born = 0;
        float alpha = 1;
        bool shown = false;
        std::uint64_t frame = 0;
    };
    struct Ghost {
        game::Unit u;
        double start = 0;
        float a0 = 1, alpha = 1;
        bool demo = false;
    };
    struct Dissolve {
        game::Building b;
        double start = 0;
        bool demo = false;
    };
    static std::uint32_t key(int side, int index) { return std::uint32_t(side & 7) << 16 | std::uint32_t(index & 0xffff); }
    static float ghostAlpha(double start, double now) { return float(std::clamp(1.0 - (now - start) / kFade, 0.0, 1.0)); }
    void addGhost(const UnitTrack& t, double now, bool demo = false) {
        if (ghosts_.size() >= kMaxGhosts) return;
        Ghost g;
        g.u = t.u;
        g.u.flags &= ~(game::unit_flags::kNotDrawn | 0x1000000u);  // (drawn in the sorted list, not behind a vehicle)
        g.u.selected = false;
        g.u.flicker = 0;
        g.u.index = kGhostIndex + int(nextSlot_++ % 1000);
        g.start = now;
        g.a0 = demo ? 1.0f : t.alpha;  // (one still fading in fades out from where it got)
        g.demo = demo;
        ghosts_.push_back(g);
    }

    const game::World* world_ = nullptr;
    std::uint32_t lastTick_ = 0;
    int viewer_ = -1;
    std::uint64_t frame_ = 0;
    unsigned nextSlot_ = 0;
    std::unordered_map<std::uint32_t, UnitTrack> units_;
    std::unordered_map<std::uint32_t, BuildingTrack> buildings_;
    std::vector<Ghost> ghosts_, drawn_;
    std::vector<game::Unit> ghostUnits_;
    std::vector<Dissolve> dissolving_;
    std::vector<FadingBuilding> fading_;
    std::vector<game::Building> lastGhosts_;
};

// The frame's fog fade (null = none: no fog of war, Graphics: Original). Set by the session around its draw.
inline const FogFade*& fogFadeSlot() {
    static const FogFade* fade = nullptr;
    return fade;
}
inline const FogFade* currentFogFade() { return fogFadeSlot(); }

class FogFadeScope {
public:
    explicit FogFadeScope(const FogFade* f) : prev_(fogFadeSlot()) { fogFadeSlot() = f; }
    ~FogFadeScope() { fogFadeSlot() = prev_; }
    FogFadeScope(const FogFadeScope&) = delete;
    FogFadeScope& operator=(const FogFadeScope&) = delete;

private:
    const FogFade* prev_;
};

// The frame's fog fade alphas (1 without one).
inline float fogUnitAlpha(const game::Unit& u) {
    const FogFade* f = currentFogFade();
    return f ? f->unitAlpha(u) : 1.0f;
}
inline float fogBuildingAlpha(const game::Building& b) {
    const FogFade* f = currentFogFade();
    return f ? f->buildingAlpha(b) : 1.0f;
}

}  // namespace d2k::render
