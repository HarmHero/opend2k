#include "render/worm_sand.hpp"
#include "game/world.hpp"

#include <algorithm>
#include <cmath>

namespace d2k::render::wormsign {
namespace {
constexpr float kSpacing = 4;
// The effects clock runs at 20 simulation ticks per second. A worm
// advances roughly twelve world pixels in that time on open sand.
constexpr float kSettle = 5.85f;
float sq(float x) { return x * x; }
float lobe(float r2) { return sq(std::max(0.0f, 1 - r2)); }
float smooth(float x) {
    x = std::clamp(x, 0.f, 1.f);
    return x * x * (3 - 2 * x);
}
// Sand slips down a steep face. Two passes propagate the limit from
// either side without raising a single vertex (especially a masked one).
// This also keeps the overhead projection from folding over itself.
void limitSlopes(Sand& sand) {
    auto& h = sand.heights;
    const float rise = 1.65f * sand.step;
    const int w = sand.width;
    for (int j = 1; j + 1 < sand.rows; ++j) {
        for (int i = 1, n = j * w + 1; i + 1 < w; ++i, ++n)
            h[n] = std::min(h[n], std::min(h[n - 1], h[n - w]) + rise);
    }
    for (int j = sand.rows - 2; j > 0; --j) {
        for (int i = w - 2, n = j * w + i; i > 0; --i, --n)
            h[n] = std::min(h[n], std::min(h[n + 1], h[n + w]) + rise);
    }
}

bool loose(const game::World& w, bool shroud, int x, int y) {
    using namespace game::cell_flags;
    if (!w.inBounds(x, y)) return false;
    const auto& cell = w.cell(x, y);
    return (cell.flags & (kSand | kConcrete | kBuilding | kWall)) == kSand && (!shroud || (cell.shroud & 15) != 1);
}
}  // namespace

void Track::advance(float px, float py, float angle, float dt) {
    if (valid && dt <= 0) return;
    const float dx = px - x, dy = py - y, d = std::hypot(dx, dy);
    if (!valid || d > 20) {
        count = 0;
        distance = phase = 0;
        valid = true;
    } else {
        for (int i = 0; i < count; ++i) banks[i].age += dt;
        while (count && banks[count - 1].age >= kSettle) --count;
        if (d > 0) {
            // Count crossings and retain the remainder from the same
            // rounded sum, including a step that just reaches a bank.
            const float length = distance + d;
            const int crossings = int(length / kSpacing);
            for (int i = 1; i <= crossings; ++i) {
                const float f = std::min(1.0f, (i * kSpacing - distance) / d);
                const float yaw = heading + std::remainder(angle - heading, 6.2831853f) * f;
                if (count < int(banks.size())) ++count;
                std::move_backward(banks.begin(), banks.begin() + count - 1, banks.begin() + count);
                phase = std::fmod(phase + 0.63f, 6.2831853f);
                banks[0] = {x + f * dx, y + f * dy, -std::sin(yaw), std::cos(yaw), dt * (1 - f), phase};
            }
            distance = length - crossings * kSpacing;
        }
    }
    x = px;
    y = py;
    heading = angle;
}

void Sand::build(const game::World& w, bool shroud, const Track& t, float lift, float time, std::uint32_t seed, int spacing) {
    headX = t.x;
    headY = t.y;
    settling = 0;
    step = std::clamp(spacing, 1, 4);
    // Register the grid to the map. A travelling or paused crest must not
    // cause the fine relief or the edge of a rock shelf to swim.
    float left = t.x, right = t.x, top = t.y, bottom = t.y;
    for (int i = 0; i < t.count; ++i) {
        left = std::min(left, t.banks[i].x);
        right = std::max(right, t.banks[i].x);
        top = std::min(top, t.banks[i].y);
        bottom = std::max(bottom, t.banks[i].y);
    }
    constexpr float border = 40;
    x0 = int(std::floor((left - border) / step)) * step;
    y0 = int(std::floor((top - border) / step)) * step;
    width = 1 + int(std::ceil((right + border - x0) / step));
    rows = 1 + int(std::ceil((bottom + border - y0) / step));
    heights.assign(std::size_t(width * rows), 0);
    if (lift <= 0 || !t.valid) return;
    const auto patch = [&](float cx, float cy, int r, auto stamp) {
        const int ax = int(cx - x0) / step, ay = int(cy - y0) / step;
        const int n = (r + step - 1) / step;
        for (int j = std::max(1, ay - n); j <= std::min(rows - 2, ay + n + 1); ++j)
            for (int i = std::max(1, ax - n); i <= std::min(width - 2, ax + n + 1); ++i)
                stamp(heights[std::size_t(j * width + i)], x0 + i * step - cx, y0 + j * step - cy);
    };
    // Two slip faces break off the bow. Their toes spread as the ridges
    // subside. A string of overlapping compact kernels follows the true path.
    for (int i = 0; i < t.count; ++i) {
        const auto& b = t.banks[i];
        const float k = b.age / kSettle;
        const float wake = smooth((i * kSpacing + t.distance) / 15) * (1 - smooth((k - 0.22f) / 0.78f)) *
                           (1 - smooth((i - 16.f) / 7));
        for (int s : {-1, 1}) {
            const float beat = std::sin(b.phase + 1.27f * s + 0.06f * (seed & 63));
            const float off = (9 + 12.5f * std::sqrt(k) + 2.4f * beat) * s;
            const float depth = (2.33f + 0.88f * beat + 0.32f * std::sin(b.phase * 3 - k * 14)) * wake;
            const float inv = 1 / (7.7f + 5.9f * k);
            patch(b.x + b.nx * off, b.y + b.ny * off, 15, [&](float& h, float x, float y) {
                const float across = (x * b.nx + y * b.ny) * inv;
                const float along = x * b.ny - y * b.nx;
                h += depth * lobe(sq(along / 11) + sq(across));
                h += depth * 0.30f * lobe(sq(along / 8) + sq(2 * across - 1.45f * s));
            });
        }
    }
    // A broad rising back breaks into a steeper scalloped lip. Smaller
    // collapses travel along the shoulders with a different period.
    const float phase = time * 1.96f + float(seed & 63);
    const float c = std::cos(t.heading), s = std::sin(t.heading);
    const float push = 3.1f + 1.7f * std::sin(phase);
    const float amplitude = 7.6f + 1.35f * std::sin(phase - 1.12f);
    patch(t.x, t.y, 38, [&](float& h, float x, float y) {
        const float u = c * x + s * y, v = c * y - s * x;
        const float fold = std::sin(0.21f * v + phase);
        const float crest = u + 0.016f * v * v - push + 2.7f * fold + 0.81f * std::sin(0.53f * v - phase);
        const float sleeve = v - 2.4f * std::sin(0.15f * u - 0.61f * phase);
        const float mound = lobe(sq(crest / (crest > 0 ? 21 : 30)) + sq(sleeve / 28));
        const float lip = lobe(sq((crest - 4.5f) / 8) + sq(v / 29));
        const float curl = lobe(sq((std::abs(v) - 13 + 0.24f * u) / 9) + sq((u + 4) / 22));
        const float shoulder = 2.1f * std::sin(0.23f * u + 0.12f * v - phase * 1.4f);
        const float ruffle = std::sin(0.37f * v + 0.27f * u + phase) +
                             0.37f * std::sin(0.89f * v - 0.53f * u - phase);
        // Low secondary ripples run out ahead and fall back under the bow wave.
        const float front = lobe(sq((crest - 16 + shoulder) / 7.2f) + sq(v / 28));
        const float roll = lobe(sq((crest + 11 + shoulder) / 7.8f) + sq(sleeve / 22));
        h += (amplitude + 1.09f * ruffle) * mound + (3.85f + 1.01f * ruffle) * lip +
             (4.38f + shoulder) * curl + (2.67f + fold) * front + (3.24f - 1.2f * fold) * roll;
    });

    const auto sand = [&](int x, int y) { return loose(w, shroud, x, y); };
    for (int j = 1; j < rows - 1; ++j) {
        for (int i = 1; i < width - 1; ++i) {
            auto& h = heights[std::size_t(j * width + i)];
            if (!h) continue;
            const int x = x0 + step * i, y = y0 + step * j, tx = x >> 5, ty = y >> 5;
            if (!sand(tx, ty)) {
                h = 0;
                continue;
            }
            // Taper into rock and foundations.
            const int a = x & 31, b = y & 31;
            const int dx = std::min(a, 32 - a), dy = std::min(b, 32 - b);
            const int nx = tx + (a < 16 ? -1 : 1), ny = ty + (b < 16 ? -1 : 1);
            float edge = 12;
            if (dx < 12 && !sand(nx, ty)) edge = float(dx);
            if (dy < edge && !sand(tx, ny)) edge = float(dy);
            // The nearest solid cell may touch just the corner. Use distance
            // to that corner for a smooth transition across both tile edges.
            if (dx * dx + dy * dy < edge * edge && !sand(nx, ny))
                edge = std::sqrt(float(dx * dx + dy * dy));
            h = std::min(16.0f, h) * smooth(edge / 12) * lift;
        }
    }
    // Keep feet and wheels clear of the sand. A hollow must not disclose
    // a cloaked enemy. Run the cursor hit test once per occupied tile.
    const int lastX = (x0 + (width - 1) * step) >> 5, lastY = (y0 + (rows - 1) * step) >> 5;
    for (int ty = std::max(0, y0 >> 5); ty <= lastY; ++ty) {
        for (int tx = std::max(0, x0 >> 5); tx <= lastX; ++tx) {
            if (!sand(tx, ty)) continue;
            const auto flags = w.cell(tx, ty).flags;
            if (!(flags & game::cell_flags::kAnyUnit)) continue;
            const int x = tx * 32 + 16, y = ty * 32 + 16;
            int side, index;
            const bool hideCloaked = int(flags & game::cell_flags::kOwnerMask) != w.viewSide();
            const auto* u = w.unitAt(x, y, side, index, hideCloaked);
            if (!u || (u->flags & game::unit_flags::kNotDrawn)) continue;
            patch(x, y, 16, [](float& h, float dx, float dy) {
                h *= 0.085f + 0.915f * smooth((std::max(std::abs(dx), std::abs(dy)) - 8) / 8);
            });
        }
    }
    limitSlopes(*this);
}

// The last visible surface stays where it was deposited. Do not rebuild it
// over a disappearing vehicle, or follow a hidden worm to its next target.
void Sand::settle(const game::World& w, bool shroud, float dt) {
    if (heights.empty()) return;
    const float before = settling;
    settling += dt;
    if (settling >= 2.25f) {
        heights.clear();
        return;
    }
    for (int j = 1; j < rows - 1; ++j) {
        for (int i = 1; i < width - 1; ++i) {
            float& h = heights[std::size_t(j * width + i)];
            if (!h) continue;
            const int x = x0 + step * i, y = y0 + step * j;
            const float fall = std::min(2.25f, 0.58f + 0.0012f * (sq(x - headX) + sq(y - headY)));
            if (settling >= fall || !loose(w, shroud, x >> 5, y >> 5)) {
                h = 0;
            } else if (dt > 0) {
                h *= smooth(1 - settling / fall) / smooth(1 - before / fall);
            }
        }
    }
    limitSlopes(*this);
}

float Sand::height(float x, float y) const {
    if (heights.empty()) return 0;
    const float u = (x - x0) / step, v = (y - y0) / step;
    if (u < 0 || v < 0 || u >= width - 1 || v >= rows - 1) return 0;
    const int i = int(u), j = int(v);
    const float f = u - i, g = v - j;
    return (at(i, j) * (1 - f) + at(i + 1, j) * f) * (1 - g) +
           (at(i, j + 1) * (1 - f) + at(i + 1, j + 1) * f) * g;
}

}  // namespace d2k::render::wormsign
