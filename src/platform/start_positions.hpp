#pragma once
// Shared by the solo and network map pickers. A location number follows
// the game's row-major flag order. Capacity is a separate map property.
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <vector>

namespace d2k::platform {

struct StartPicks {
    std::array<int, 8> at{};
    int count = 0;
    bool shared = false;
    StartPicks() { at.fill(-1); }

    void normalize() {
        std::array<bool, 8> used{};
        for (auto& i : at) {
            if (i < 0 || i >= count || i >= int(used.size()) || (!shared && used[std::size_t(i)])) i = -1;
            else used[std::size_t(i)] = true;
        }
    }
    bool available(int row, int i) const {
        if (row < 0 || row >= int(at.size()) || i < -1 || i >= count) return false;
        if (i == -1 || shared) return true;
        for (int j = 0; j < int(at.size()); ++j)
            if (j != row && at[std::size_t(j)] == i) return false;
        return true;
    }
    bool pick(int row, int i) {
        if (!available(row, i)) return false;
        int& current = at[std::size_t(row)];
        current = current == i ? -1 : i;
        return true;
    }
    int cycle(int row) {
        if (row < 0 || row >= int(at.size())) return -1;
        int next = at[std::size_t(row)];
        do {
            next = next + 1 >= count ? -1 : next + 1;
        } while (!available(row, next));
        return at[std::size_t(row)] = next;
    }
};

struct StartMarker {
    float x, y, radius;  // centre and half-size of its hit box
    float flagX, flagY;  // draw a leader back to the tile when a label had to move
};

inline std::vector<StartMarker> startMarkers(const std::vector<std::array<int, 2>>& points, int mapW, int mapH, float w, float h,
                                             float preferredSize, float marginX = 0, float marginY = 0) {
    std::vector<StartMarker> pins;
    if (w <= 0 || h <= 0 || mapW <= 0 || mapH <= 0) return pins;
    if (points.empty() || preferredSize <= 0) return pins;
    // On a thin map place the labels in the empty bands alongside the
    // terrain. Sort each band along the long axis so leader lines do not
    // double back over earlier labels. Keep the original indices for picking.
    const bool tall = h > w;
    const float margin = tall ? marginX : marginY, across = std::min(w, h), along = std::max(w, h);
    if (margin > preferredSize && across < 4 * preferredSize) {
        const int n = int(std::min<std::size_t>(8, points.size()));
        const float size = std::min(preferredSize, along / ((n + 1) / 2));
        const int capacity = std::max((n + 1) / 2, int(along / size));
        const float r = size * .5f, offset = std::min(margin - r, size * .8f);
        std::array<int, 8> order{};
        int near = 0;
        for (int i = 0; i < n; ++i) {
            const float x = (points[i][0] + .5f) * w / mapW, y = (points[i][1] + .5f) * h / mapH;
            order[i] = i;
            pins.push_back({x, y, r, x, y});
            if ((tall ? x : y) < across * .5f) ++near;
        }
        near = std::clamp(near, n - capacity, capacity);
        std::sort(order.begin(), order.begin() + n, [&](int a, int b) {
            return tall ? pins[a].flagX < pins[b].flagX : pins[a].flagY < pins[b].flagY;
        });
        auto band = [&](int start, int end, float edge) {
            std::sort(order.begin() + start, order.begin() + end, [&](int a, int b) {
                return tall ? pins[a].flagY < pins[b].flagY : pins[a].flagX < pins[b].flagX;
            });
            float next = r;
            for (int i = start; i < end; ++i) {
                auto& p = pins[order[i]];
                const float last = along - r - (end - 1 - i) * size;
                const float centre = std::min(last, std::max(next, tall ? p.flagY : p.flagX));
                p.x = tall ? edge : centre;
                p.y = tall ? centre : edge;
                next = centre + size;
            }
        };
        band(0, near, -offset);
        band(near, n, across + offset);
        return pins;
    }
    // A clamped point, the margin or the edge of a previous box is always
    // a candidate for the closest free centre. Shrink only for crowded maps.
    float d = std::min({w, h, preferredSize});
    for (int attempt = 0; attempt < 12; ++attempt, d *= .85f) {
        const float r = d / 2;
        pins.clear();
        for (const auto& cell : points) {
            if (pins.size() == 8) break;
            const float ox = (cell[0] + .5f) * w / mapW, oy = (cell[1] + .5f) * h / mapH;
            std::array<float, 19> xs{std::clamp(ox, r, w - r), r, w - r}, ys{std::clamp(oy, r, h - r), r, h - r};
            int n = 3;
            for (const auto& p : pins) {
                for (float step : {-d, d}) {
                    xs[n] = p.x + step;
                    ys[n++] = p.y + step;
                }
            }
            StartMarker best{0, 0, r, ox, oy};
            float cost = std::numeric_limits<float>::max();
            for (int ix = 0; ix < n; ++ix) {
                for (int iy = 0; iy < n; ++iy) {
                    const float x = xs[ix], y = ys[iy];
                    if (x < r || x > w - r || y < r || y > h - r) continue;
                    const float dist = (ox - x) * (ox - x) + (oy - y) * (oy - y);
                    if (dist >= cost) continue;
                    const bool taken = std::any_of(pins.begin(), pins.end(), [&](const StartMarker& p) {
                        return std::max(std::abs(x - p.x), std::abs(y - p.y)) < d - .001f;
                    });
                    if (!taken) {
                        best.x = x;
                        best.y = y;
                        cost = dist;
                    }
                }
            }
            if (cost == std::numeric_limits<float>::max()) break;
            pins.push_back(best);
        }
        if (pins.size() == std::min<std::size_t>(points.size(), 8)) return pins;
    }
    return {};
}
}  // namespace d2k::platform
