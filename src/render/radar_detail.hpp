#pragma once
// Shared radar visibility, and the optional rendering treatment. No SDL or
// simulation writes here. See Minimap::rebuild for the 1998 radar rules.
#include "game/world.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <span>

namespace d2k::render::radar {

// Half-open tile bounds. Several scouts can reveal opposite corners of the
// map at once. Keep disjoint areas separate, with a bound on upload calls.
struct Region {
    int x0, y0, x1, y1;
    bool operator==(const Region&) const = default;
};

class Changes {
public:
    Changes(int w, int h) : all_{0, 0, w, h} {}
    std::span<const Region> regions() const { return {areas_.data(), count_}; }
    void full() { areas_[0] = all_; count_ = 1; }
    void add(int x, int y, int border) {
        if (count_ == 1 && areas_[0] == all_) return;
        Region area{std::max(0, x - border), std::max(0, y - border),
                    std::min(all_.x1, x + border + 1), std::min(all_.y1, y + border + 1)};
        for (std::size_t i = 0; i < count_;) {
            const auto& a = areas_[i];
            if (area.x1 < a.x0 || area.x0 > a.x1 || area.y1 < a.y0 || area.y0 > a.y1) {
                ++i;
                continue;
            }
            area = {std::min(area.x0, a.x0), std::min(area.y0, a.y0),
                    std::max(area.x1, a.x1), std::max(area.y1, a.y1)};
            areas_[i] = areas_[--count_];
            i = 0;  // the union can now touch another area
        }
        if (count_ == areas_.size()) full();
        else areas_[count_++] = area;
    }

private:
    Region all_;
    std::array<Region, 8> areas_;
    std::size_t count_ = 0;
};

enum class Mark { None, Infantry, Vehicle, Worm };

inline bool visible(int shroud) { return (shroud & 15) != 1; }

inline Mark mark(int shroud, std::uint32_t flags, int behaviour, bool infantry, bool mine) {
    // A unit needs the entire shroud byte clear, even if its tile is visible.
    if (shroud != 0 || (!mine && (flags & game::unit_flags::kCloaked))) return Mark::None;
    if (behaviour == game::behaviour::kSandworm) return Mark::Worm;
    if ((flags & game::unit_flags::kFlying) && behaviour != game::behaviour::kOrnithopter) return Mark::None;
    return infantry ? Mark::Infantry : Mark::Vehicle;
}

inline bool flash(int lastAttacked, std::uint32_t ticks) {
    return lastAttacked < 3 && ticks % 8 < 4;  // lastAttacked advances every eight ticks
}

enum Edge { West = 1, East = 2, North = 4, South = 8, NW = 16, NE = 32, SW = 64, SE = 128 };

// Darken only the *known* side of the shroud. Even the outermost texels in
// that cell go black, so linear filtering never samples hidden ground.
inline std::uint8_t fog(int x, int y, int n, int edges) {
    if (!edges) return 0;
    const int r = n - x - 1, b = n - y - 1;
    int d = n * n;
    if (edges & West)  d = std::min(d, x * x);
    if (edges & East)  d = std::min(d, r * r);
    if (edges & North) d = std::min(d, y * y);
    if (edges & South) d = std::min(d, b * b);
    if (edges & NW) d = std::min(d, x * x + y * y);
    if (edges & NE) d = std::min(d, r * r + y * y);
    if (edges & SW) d = std::min(d, x * x + b * b);
    if (edges & SE) d = std::min(d, r * r + b * b);
    const float t = std::min(1.0f, std::sqrt(float(d)) / (.87f * n));
    return std::uint8_t(std::round(255 * (1 - t * t * (3 - 2 * t))));
}

}  // namespace d2k::render::radar
