#pragma once

#include "render/model_sheet.hpp"

#include <algorithm>
#include <unordered_map>
#include <vector>

namespace d2k::render {

struct MachinerySheet : ModelSheet {
    struct Slot {
        int tile = -1, cells = 1;
        float x = 0, y = 0;  // map position of the centre of the tile
        float ground = 0;    // south coordinate before foreshortening
        float iconY = 0;     // projected centre of a workshop for its repair marker
        int host = -1;        // vehicle drawn in its workshop's depth buffer
        int pose = -1;        // unshifted transforms for the current frame
        float alpha = 1;
        // A cloaked vehicle must still depth-test against the bay floor
        // and lintel. Fade the entire tile only when it belongs to the unit.
        float meshAlpha() const { return host >= 0 ? alpha : 1.f; }
        float tileAlpha() const { return host >= 0 ? 1.f : alpha; }
    };
    float project(const Slot& slot, float south, float height = 0) const {
        return slot.y + (south - slot.ground) * sine - height * cosine;
    }
    // At a repair station or a production handoff, the tools and the
    // vehicle need a common projection. Ease back to square map pixels
    // by the edge of the exit cell, before regrouping with other traffic.
    void align(Slot& car, const Slot& bay, float distance) const {
        const float k = std::clamp((16.f - distance) / 12.f, 0.f, 1.f);
        car.y += (project(bay, car.ground) - car.y) * k * k * (3 - 2 * k);
    }
    static int key(int side, int id) { return (side << 16) | id; }
    const Slot* find(int side, int id) const {
        const auto it = slots.find(key(side, id));
        return it == slots.end() ? nullptr : &it->second;
    }
    std::unordered_map<int, Slot> slots;
    MachinerySheet() {
        cellSpan = 80;
        pivot = .5f;
        sine = cosine = .70710678f;
    }
    // On small GPUs reserve space for whole workshops first. A crowded
    // view can fall back to pack frames for some vehicles without making
    // every arm, turret and gate on the screen stop moving.
    bool arrange(float zoom, int limit, float centerX, float centerY) {
        int buildings = 0, vehicles = 0;
        for (const auto& [key, s] : slots) {
            if (s.cells > 1) ++buildings;
            else if (s.host < 0) ++vehicles;
        }
        // A cell occupies 80 map pixels. At ordinary zoom, sampling a
        // 32-texel cell is visibly softer than a neighbouring pack frame.
        // Preserve the work bays even if they alone need a tighter fit.
        const int target = std::clamp(int(std::ceil(zoom * cellSpan)), minPitch, 64);
        const int need = 3 * int(std::ceil(std::sqrt(double(buildings))));
        const int row = std::min(limit / minPitch, std::max(limit / target, need));
        const int blocks = (row / 3) * (row / 3);
        if (buildings > blocks || 9 * buildings + vehicles > row * row) {
            auto trim = [&](bool workshops, int keep) {
                std::vector<std::pair<float, int>> order;
                for (const auto& [key, s] : slots) {
                    if (s.host >= 0 || (s.cells > 1) != workshops) continue;
                    const float x = s.x - centerX, y = s.ground - centerY;
                    order.emplace_back(x * x + y * y, key);
                }
                if (int(order.size()) <= keep) return;
                std::nth_element(order.begin(), order.begin() + keep, order.end());
                for (int i = keep; i < int(order.size()); ++i) slots.erase(order[i].second);
            };
            if (buildings > blocks) {
                trim(true, blocks);
                buildings = blocks;
                std::erase_if(slots, [&](const auto& entry) {
                    return entry.second.host >= 0 && !slots.contains(entry.second.host);
                });
            }
            vehicles = std::min(vehicles, row * row - 9 * buildings);
            trim(false, vehicles);
        }
        if (!layout(buildings, vehicles, zoom, limit)) return false;
        int big = 0, small = buildings;
        for (auto& [key, slot] : slots)
            if (slot.host < 0) slot.tile = firstCell(slot.cells > 1 ? big++ : small++);
        return true;
    }
    bool layout(int buildings, int vehicles, float zoom, int limit) {
        texture = nullptr;
        if (zoom <= 0 || buildings + vehicles <= 0) return false;
        count_ = buildings;
        grid = int(std::ceil(std::sqrt(double(9 * buildings + vehicles))));
        grid = std::max(grid, 3 * int(std::ceil(std::sqrt(double(buildings)))));
        const float ideal = std::clamp(zoom * cellSpan * 1.15f, 64.f, 512.f);
        pitch = std::min(int(std::ceil(ideal / 8)) * 8, (limit / grid) & ~1);
        edge = grid * pitch;
        return pitch >= minPitch;
    }
    // Reserve the first blocks for workshops. Fill the narrow strip to
    // their right with vehicles, then any space below the last workshop.
    int firstCell(int index) const {
        if (!count_) return index;
        const int across = grid / 3;
        if (index < count_) return 3 * ((index / across) * grid + index % across);
        const int rows = 3 * (count_ / across), strip = grid % 3;
        int i = index - count_;
        if (i < rows * strip) return (i / strip + 1) * grid - strip + i % strip;
        i -= rows * strip;
        const int width = grid - 3 * (count_ % across);
        if (i < 3 * width) return (rows + i / width + 1) * grid - width + i % width;
        return (rows + 3) * grid + i - 3 * width;
    }
private:
    static constexpr int minPitch = 32;
    int count_ = 0;
};

}  // namespace d2k::render
