#pragma once
// Flights on large maps fade in and out (docs/large-maps.md "Flights on large maps"). Render only.
//
// Above 255 cells delivery carryalls, starport frigates, cheat reinforcements and ornithopter strikes start and end on
// the map, kLargeFlightDistance cells from their drop / target tile, and the Death Hand comes down from that far north
// of its target: without this they popped into existence there and vanished when leaving. FlyerFade watches those
// flyers once per drawn frame (on wall time, so frame-rate independent) and gives each drawn flyer an alpha:
// - a flyer that appears (a new unit in its pool slot, or the Death Hand's jump over the target) fades in over kFadeIn;
// - a leaving delivery flyer the simulation removes (and the Death Hand's climb before its jump) becomes a ghost: a copy
//   of its Unit that flies on with its last measured velocity and fades out over kFadeOut.
// Ghosts are only drawn (never in the World, never pickable). Original-size maps (up to 255) keep the original edge
// flights: nothing is tracked there and every alpha is 1. Keys: side << 16 | pool slot, with the unit type and the
// position (a jump of more than kJumpPx) as the identity guard against reused slots. The simulation is not touched.

#include "game/world.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace d2k::render {

class FlyerFade {
public:
    static constexpr double kFadeIn = 0.6, kFadeOut = 0.6;  // seconds
    static constexpr float kJumpPx = 96.0f;                // a move longer than this between two frames: a new flyer
    static constexpr int kGhostIndex = 3000;               // ghost Unit::index = kGhostIndex + n (never a pool slot)

    // Which flyers fade: delivery-style flyers (carryall deliveries, frigates, reinforcements, ornithopter strikes) and
    // the Death Hand.
    static bool tracked(const game::Unit& u) {
        return u.alive && (u.flags & 0x140) && !(u.flags & 0x200000) &&
               ((u.flags & 0x800) || (u.flags & game::unit_flags::kDeathHand));
    }

    // Once per drawn frame, with the positions as drawn (after the motion interpolation). now: seconds, monotonic.
    void update(const game::World& w, double now) {
        if (&w != world_ || w.gameTicks() < lastTick_ || !w.coords().large()) clear();
        world_ = &w;
        lastTick_ = w.gameTicks();
        if (!w.coords().large()) return;
        const bool first = frame_ == 0;
        const double dt = frame_ ? std::clamp(now - lastNow_, 0.0, 0.25) : 0.0;
        lastNow_ = now;
        ++frame_;
        for (const auto& side : w.sides())
            for (int i = side.firstUnit; i >= 0; i = side.nextObject(i)) {
                const game::Unit& u = side.units[std::size_t(i)];
                if (!tracked(u)) continue;
                const float x = float(u.posX) / 65536.0f, y = float(u.posY) / 65536.0f;
                Track& t = tracks_[key(u.side, i)];
                const bool seen = t.frame + 1 == frame_ && t.u.type == u.type;
                const bool jump = seen && std::hypot(x - t.x, y - t.y) > kJumpPx;
                if (jump && (t.u.flags & game::unit_flags::kDeathHand)) addGhost(t);  // the Death Hand's climb fades out
                if (!seen || jump) {
                    t = Track{};
                    t.born = first ? now - kFadeIn : now;  // (flyers already there at the start / a load: no fade)
                    t.x = x;
                    t.y = y;
                }
                t.acc += dt;
                if ((x != t.x || y != t.y) && t.acc > 0) {  // velocity in px per second (smoothed)
                    const float vx = float((x - t.x) / t.acc), vy = float((y - t.y) / t.acc);
                    t.vx = t.have ? t.vx + (vx - t.vx) * 0.4f : vx;
                    t.vy = t.have ? t.vy + (vy - t.vy) * 0.4f : vy;
                    t.have = true;
                    t.x = x;
                    t.y = y;
                    t.acc = 0;
                }
                t.frame = frame_;
                t.u = u;
                t.alpha = float(std::clamp((now - t.born) / kFadeIn, 0.0, 1.0));
            }
        // Flyers gone this frame: a leaving delivery flyer still in one piece (the simulation removes it at its exit tile
        // through state Dead with its health; one shot down has none) becomes a ghost.
        for (auto it = tracks_.begin(); it != tracks_.end();) {
            if (it->second.frame == frame_) {
                ++it;
                continue;
            }
            const Track& t = it->second;
            if (t.frame + 1 == frame_ && (t.u.flags & 0x800) && (t.u.flags & 0x4000) && t.u.health > 0) addGhost(t);
            it = tracks_.erase(it);
        }
        for (std::size_t k = 0; k < ghosts_.size();) {
            Ghost& g = ghosts_[k];
            g.x += g.vx * float(dt);
            g.y += g.vy * float(dt);
            g.age += dt;
            if (g.age >= kFadeOut) {
                ghosts_.erase(ghosts_.begin() + std::ptrdiff_t(k));
                continue;
            }
            g.u.posX = std::int32_t(std::lround(double(g.x) * 65536.0));
            g.u.posY = std::int32_t(std::lround(double(g.y) * 65536.0));
            ++k;
        }
        units_.clear();
        for (const Ghost& g : ghosts_) units_.push_back(g.u);
    }

    // The alpha of a drawn flyer: a world unit (pool slot) or a ghost (index kGhostIndex + n); 1 when not fading.
    float alpha(int side, int index) const {
        if (index >= kGhostIndex) {
            for (const Ghost& g : ghosts_)
                if (g.u.index == index) return float(std::clamp(1.0 - g.age / kFadeOut, 0.0, 1.0));
            return 1.0f;
        }
        const auto it = tracks_.find(key(side, index));
        return it == tracks_.end() || it->second.frame != frame_ ? 1.0f : it->second.alpha;
    }
    float alpha(const game::Unit& u) const { return alpha(u.side, u.index); }

    // The ghosts to draw this frame (Unit copies, index kGhostIndex + n) and the pool slot each came from.
    const std::vector<game::Unit>& ghosts() const { return units_; }
    int origIndex(std::size_t k) const { return ghosts_[k].orig; }

    void clear() {
        tracks_.clear();
        ghosts_.clear();
        units_.clear();
        frame_ = 0;
    }

private:
    struct Track {
        game::Unit u;
        double born = 0, acc = 0;
        float x = 0, y = 0, vx = 0, vy = 0, alpha = 1;
        bool have = false;
        std::uint64_t frame = 0;
    };
    struct Ghost {
        game::Unit u;
        float x = 0, y = 0, vx = 0, vy = 0;
        double age = 0;
        int orig = -1;
    };
    static std::uint32_t key(int side, int index) { return std::uint32_t(side & 7) << 16 | std::uint32_t(index & 0xffff); }
    void addGhost(const Track& t) {
        if (!t.have || ghosts_.size() >= 32) return;
        Ghost g;
        g.u = t.u;
        g.u.flags &= ~0x20000000u;  // (no cargo: delivered)
        g.u.selected = false;
        g.orig = t.u.index;
        g.u.index = kGhostIndex + nextSlot_++ % 1000;
        g.x = float(t.u.posX) / 65536.0f;
        g.y = float(t.u.posY) / 65536.0f;
        g.vx = t.vx;
        g.vy = t.vy;
        ghosts_.push_back(g);
    }

    const game::World* world_ = nullptr;
    std::uint32_t lastTick_ = 0;
    std::uint64_t frame_ = 0;
    double lastNow_ = 0;
    int nextSlot_ = 0;
    std::unordered_map<std::uint32_t, Track> tracks_;
    std::vector<Ghost> ghosts_;
    std::vector<game::Unit> units_;
};

}  // namespace d2k::render
