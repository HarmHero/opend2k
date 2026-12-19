#pragma once

// The two renderers use the same markers, the same visibility rules and the
// same simulation clock. No wall time or selection state enters the game.
#include "game/world.hpp"

#include <string>

struct SDL_Renderer;
struct SDL_FRect;

namespace d2k::render {

class UiSkin;

inline constexpr int kPromotionTicks = 48;
struct VeteranMarker {
    int rank = 0;
    int age = kPromotionTicks;
    bool promoting() const { return rank && age < kPromotionTicks; }
};

inline VeteranMarker veteranMarker(const game::World& w, const game::Unit& u, int viewer, bool bar, bool hidden) {
    using namespace game::unit_flags;
    if (!u.experience || hidden || !u.alive || u.health <= 0 || u.state == game::UnitState::Dead ||
        (u.flags & (kExcluded | kNotDrawn | kDrawnBehind))) return {};
    const bool own = u.side == viewer;
    if (!own && (!bar || (u.flags & game::unit_flags::kCloaked))) return {};
    const auto age = w.gameTicks() + 1 - u.promotionTick;
    return {w.veteranRank(u), own && u.promotionTick && age < kPromotionTicks ? int(age) : kPromotionTicks};
}

// When a health bar is present, x is just beyond its right edge. Otherwise
// the small chevrons float directly above the unit.
void drawVeteranMarker(SDL_Renderer* r, VeteranMarker mark, float x, float y, float z, bool bar);

// For a mouse, anchor the card beside the pointer. Touch and gamepad show
// it in a safe area for a single selected unit.
void drawVeteranCard(SDL_Renderer* r, UiSkin& skin, const game::World& w, const game::Unit& u,
                     const std::string& name, const SDL_FRect& area, float x, float y, bool docked);

}  // namespace d2k::render
