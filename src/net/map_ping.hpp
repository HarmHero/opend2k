#pragma once
// Allied map annotations. Coordinates are map pixels. Nothing here enters
// the game order stream, saves, AI or replay hashes.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace d2k::net {

enum class PingKind : std::uint8_t { Point, Attack, Defend, Danger, Look, Build, Retreat, Route };

struct PingPoint {
    std::int16_t x = 0, y = 0;
    bool operator==(const PingPoint&) const = default;
};

inline constexpr std::size_t kMaxRoutePoints = 24;  // points after the initial ping position
inline constexpr std::size_t kMaxMarkedPings = 4;   // burst of three and one refill in the resend window

struct PingMark {
    PingKind kind = PingKind::Point;
    std::vector<PingPoint> trail{};
    bool valid() const {
        return kind == PingKind::Route ? !trail.empty() && trail.size() <= kMaxRoutePoints : kind < PingKind::Route && trail.empty();
    }
    bool operator==(const PingMark&) const = default;
};

// Wall time only. Preserve fractional refill time between successive uses.
// A delayed datagram can contain the sender's burst plus a refill.
class PingBudget {
public:
    bool take(bool marked, std::uint64_t now, bool receiving = false) {
        // Quick marks retain the rapid map marking requested by the owner.
        return marked ? calls_.take(now, receiving ? 4 : 3, 1000) : points_.take(now, receiving ? 50 : 30, 50);
    }

private:
    struct Bucket {
        int tokens = -1;
        std::uint64_t at = 0;
        bool take(std::uint64_t now, int limit, std::uint64_t interval) {
            if (tokens < 0) tokens = limit;
            const auto ticks = now > at ? (now - at) / interval : 0;
            if (ticks >= static_cast<std::uint64_t>(limit - tokens)) {
                tokens = limit;
                at = now;
            } else {
                tokens += static_cast<int>(ticks);
                at += ticks * interval;
            }
            if (!tokens) return false;
            --tokens;
            return true;
        }
    };
    Bucket points_, calls_;
};

}  // namespace d2k::net
