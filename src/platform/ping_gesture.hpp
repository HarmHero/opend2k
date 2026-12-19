#pragma once
// Screen-space directions are shared by the mouse, touch and command ring.
// Strokes are stored in map pixels so a long minimap drag costs the same on the wire.
#include "net/map_ping.hpp"

#include <array>
#include <cmath>
#include <utility>

namespace d2k::platform::ping {
using net::PingKind;
using net::PingPoint;

inline constexpr std::array sectors{PingKind::Attack, PingKind::Danger, PingKind::Look, PingKind::Retreat, PingKind::Build, PingKind::Defend};
inline constexpr float turn = 6.28318530718f;
inline constexpr std::uint64_t holdMs = 180, lifeMs = 7000;
inline PingKind slice(float x, float y, float dead) {
    if (std::hypot(x, y) < dead) return PingKind::Point;
    const int index = int(std::round(std::atan2(x, -y) * 6 / turn));
    return sectors[std::size_t((index + 6) % 6)];
}

class Stroke {
public:
    void begin(PingPoint p) { points_.assign(1, p); }
    void add(PingPoint p) {
        if (points_.empty() || p == points_.back()) return;
        points_.push_back(p);
        if (points_.size() > 192) points_ = reduced(96);
    }
    const std::vector<PingPoint>& points() const { return points_; }
    net::PingMark mark() const {
        if (points_.size() <= 1) return {};
        auto trail = reduced(net::kMaxRoutePoints + 1);
        trail.erase(trail.begin());  // the packet already has the start
        return {PingKind::Route, std::move(trail)};
    }

private:
    std::vector<PingPoint> points_;

    // Split the worst remaining chord first. Keep both ends even at the
    // packet budget and discard deviations smaller than two map pixels.
    std::vector<PingPoint> reduced(std::size_t limit) const {
        std::vector<std::size_t> keep{0, points_.size() - 1};
        while (keep.size() < limit) {
            double worst = 4;
            std::size_t split = 0, pos = 0;
            for (std::size_t k = 1; k < keep.size(); ++k) {
                const auto a = points_[keep[k - 1]], b = points_[keep[k]];
                const double dx = b.x - a.x, dy = b.y - a.y, len2 = dx * dx + dy * dy;
                for (std::size_t i = keep[k - 1] + 1; i < keep[k]; ++i) {
                    const double x = points_[i].x - a.x, y = points_[i].y - a.y;
                    const double u = len2 ? std::clamp((x * dx + y * dy) / len2, 0.0, 1.0) : 0;
                    const double ex = x - u * dx, ey = y - u * dy, err = ex * ex + ey * ey;
                    if (err > worst) {
                        worst = err;
                        split = i;
                        pos = k;
                    }
                }
            }
            if (!split) break;
            keep.insert(keep.begin() + std::ptrdiff_t(pos), split);
        }
        std::vector<PingPoint> out;
        for (auto i : keep) out.push_back(points_[i]);
        return out;
    }
};
}  // namespace d2k::platform::ping
