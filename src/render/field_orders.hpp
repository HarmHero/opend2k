#pragma once
// Field orders. Keep the ability hit areas exactly as last rendered, and
// leave the gaps, empty slots and the area below the radar to the map.

#include "game/world.hpp"

#include <SDL3/SDL_rect.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace d2k::render {

struct FieldSlot {
    int type = -1, behaviour = -1, icon = -1;
    SDL_FRect rc{};
    bool building() const { return behaviour < 0; }

    bool valid(const game::World& w, int side) const {
        if (building()) {
            const auto q = w.buildingQueue(side);
            return q.active && q.type == type;
        }
        const auto& icons = w.sides()[side].unitIcons;
        return std::find(icons.begin(), icons.end(), type) != icons.end() &&
               w.rules().templates->bin.units[type].specialBehavior == behaviour;
    }
    game::QueueState progress(const game::World& w, int side) const {
        return building() ? w.buildingQueue(side) : w.unitQueueFor(side, type);
    }
};

struct FieldStrip {
    std::vector<FieldSlot> slots;

    void layout(SDL_FRect credits, const game::World& w, int side) {
        slots.clear();
        // Two portraits fill the width of the credits readout. A captured
        // palace extends the row to the left. Construction gets its own
        // space below power so starting a building never moves an ability.
        const float gap = std::max(2.f, std::round(credits.w / 28));
        const float width = std::floor((credits.w - gap) * .5f);
        const float height = std::round(width * 47 / 60);
        const float right = credits.x + credits.w;
        auto rect = [&](int n) {
            return SDL_FRect{right - width - n * (width + gap), credits.y + credits.h + gap, width, height};
        };
        const auto& t = *w.rules().templates;
        for (const auto& opt : w.buildableUnits(side)) {
            const int behaviour = t.bin.units[opt.type].specialBehavior;
            if (!game::isPalacePower(behaviour)) continue;
            // Captures or modded data may list two templates for one power.
            // Launch orders identify a power by behaviour.
            if (std::any_of(slots.begin(), slots.end(), [&](const auto& s) { return s.behaviour == behaviour; })) continue;
            slots.push_back({opt.type, behaviour, opt.iconFrame, rect(int(slots.size()))});
        }
        const auto q = w.buildingQueue(side);
        if (q.active && q.type >= 0) {
            auto box = rect(std::max(2, int(slots.size())));
            box.x -= gap;
            slots.push_back({q.type, -1, t.firstBuildingIconFrame + q.type, box});
        }
    }

    const FieldSlot* hit(float x, float y) const {
        const SDL_FPoint point{x, y};
        for (const auto& it : slots)
            if (SDL_PointInRectFloat(&point, &it.rc)) return &it;
        return nullptr;
    }
    float bottom() const { return slots.empty() ? 0.f : slots.front().rc.y + slots.front().rc.h; }
};

}  // namespace d2k::render
