#pragma once
// Pixel budgets for the optional desktop production panel. Both layout and input
// use the measured content height. The map below a short list stays interactive.
#include <algorithm>
#include <array>
#include <cmath>

namespace d2k::render {

// Keep independent row positions in the two production lists. Accumulate
// fractional trackpad steps, but draw and hit-test complete portraits.
struct ProductionColumns {
    void layout(int buildings, int units, int visible) {
        rows = std::max(1, visible);
        limit = {std::max(0, buildings - rows), std::max(0, units - rows)};
        for (int i = 0; i < 2; ++i) move(i, 0);
    }

    int first(int column) const { return int(std::round(offset_[column])); }
    bool atVehicles(int infantry, bool selected) const {
        // A short second section can start below the top even at the
        // last scroll position. If the entire list fits, follow the tab.
        const int row = first(1);
        if (row >= infantry) return true;
        if (row + rows <= infantry) return false;
        return limit[1] ? row == limit[1] : selected;
    }
    void move(int column, float delta) {
        offset_[column] = std::clamp(offset_[column] + delta, 0.f, float(limit[column]));
    }
    void jump(int column, int index) { offset_[column] = float(std::clamp(index, 0, limit[column])); }
    void reveal(int column, int index) {
        if (index < first(column)) jump(column, index);
        if (index >= first(column) + rows) jump(column, index - rows + 1);
    }

    std::array<int, 2> limit{};
    int rows = 1;
private:
    std::array<float, 2> offset_{};
};

struct CompactHud {
    float scale = 1;
    int width = 116;

    static CompactHud layout(int outputWidth, int outputHeight, float requested) {
        // Leave space for the radar, all three command rows in co-op, the tabs,
        // at least one full portrait row and both scroll controls at large scales.
        const float k = std::min({requested, outputWidth / 372.0f, outputHeight / 286.0f});
        return {k, int(std::round(116 * k))};
    }

    int px(float n) const { return int(std::round(scale * n)); }
    static constexpr int transferHeight = 22;
    int blockBottom(bool coop) const { return px(161 + (coop ? transferHeight : 0)); }

    // At large UI scales the centred clock could land on top of the power
    // meter. Keep the two separate with room for Options on the left.
    int timerLeft(int field, int power) const {
        return std::min(int(std::round(field * 0.5f)) - px(27), power - px(54) - px(4));
    }

    // A row of three fits only when the prices, queue badges and portraits
    // remain legible. Stock + price + ordered count need the wider format.
    static int gridColumns(int width, int gap, bool special) {
        return !special && width >= 3 * 52 + 2 * gap ? 3 : 2;
    }

    // Two independent lists only make sense while both have entries.
    // Section jumps and ready markers use the row in the current layout.
    struct ProductionGrid {
        bool split;
        int across;
        int originRow(int index) const { return split ? index : index / across; }
    };
    static ProductionGrid productionGrid(int buildings, int units, int width, int gap) {
        const bool split = buildings > 0 && units > 0;
        return {split, split ? 2 : gridColumns(width, gap, false)};
    }

    struct Tray {
        int visible;
        int footer;
        int maxScroll;
    };

    // Normal tabs have a uniform pitch. Special has variable-height headings,
    // pictures and order controls, so let it use the remaining height exactly.
    Tray tray(int available, int content, int pitch, int gap, bool uniform) const {
        available = std::max(0, available);
        if (content <= available) return {content, 0, 0};
        const int footer = std::min(px(21), available);
        int height = available - footer;
        if (uniform && pitch > 0 && height >= pitch - gap)
            height = ((height + gap) / pitch) * pitch - gap;
        return {height, footer, content - height};
    }
};

}  // namespace d2k::render
