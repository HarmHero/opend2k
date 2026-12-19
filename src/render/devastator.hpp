#pragma once
// Self-destruct choreography shared by the Enhanced sprites and the two 3D views.
// A pose is sampled in world pixels from the same clock, including after a camera turn.
#include "game/world.hpp"
#include "render/effects_internal.hpp"

#include <array>
#include <cmath>

namespace d2k::render::devastator {
// A regular vehicle death, a mission effect or a building blast on the same cell must not
// tear apart a live unit. The self-destruct animation and the corpse coexist for ten ticks.
inline const game::Unit* source(const game::World& w, const game::Explosion& e) {
    if (!e.alive || e.side < 0 || e.side >= int(w.sides().size()) || e.posZ != 0 ||
        e.type != w.rules().templates->bin.groupIds[84]) return nullptr;
    const auto& side = w.sides()[e.side];
    for (int i = side.firstUnit; i >= 0; i = side.nextObject(i)) {
        const auto& u = side.units[i];
        if (u.alive && u.state == game::UnitState::Dead && u.posX / 65536 == e.posX / 65536 &&
            u.posY / 65536 == e.posY / 65536 && w.unitTemplate(u).specialBehavior == game::behaviour::kDevastator)
            return &u;
    }
    return nullptr;
}

enum Piece { Hull, LeftTread, RightTread, Roof, Nose, LeftCap, RightCap, LeftBow, RightBow, LeftStern, RightStern, kParts };
constexpr float kLife = 12.0f;

struct Section {
    float x, y;  // centre relative to a north-facing hull
    float angle, reach, flight, turns;
};

// Break both track loops across two slanted seams. One belt's middle remains
// attached to the collapsed belly. Another section may be ripped away late.
constexpr std::array<Section, kParts> kSections{{
    {0, 1, 2.4f, 4, 0.53f, 0},
    {-10, 1, 3.46f, 58, 1.65f, -1}, {10, 1, 0.20f, 62, 1.83f, 1},
    {0, 1, 1.96f, 53, 2.43f, -1}, {0, -11, -1.32f, 49, 1.69f, 1},
    {-5, 9, 2.51f, 72, 2.21f, 2}, {5, 8, 0.94f, 68, 2.09f, -2},
    {-10, -9, -2.35f, 56, 1.31f, -2}, {10, -9, -0.5f, 52, 1.56f, 2},
    {-10, 12, 2.88f, 37, 1.82f, 1}, {10, 12, 1.55f, 33, 1.28f, -1},
}};

struct Blast {
    float x = 0, y = 0, facing = 0, age = 0;
    int side = 0, index = -1, type = 0, colour = 0;
    std::uint32_t seed = 0;
    std::array<float, kParts> vanish{};  // debris settles under another unit or in the shroud
};

struct Pose {
    float x, y, z, spin, roll, contact;
};

// Split the two sides differently. This is a visual hash of the event identity,
// separate from the simulation RNG and independent of the order of the draws.
inline bool attached(const Blast& b, int i) {
    const bool left = fx::hashf(b.seed, 73) < 0.5f;
    if (i == Hull || i == (left ? LeftTread : RightTread)) return true;
    if (i == (left ? LeftStern : RightStern)) return fx::hashf(b.seed, 75) < 0.7f;
    if (i == (left ? LeftBow : RightBow)) return fx::hashf(b.seed, 76) < 0.42f;
    return i == Roof && fx::hashf(b.seed, 77) < 0.22f;
}

// Only a few big silhouettes break clear. The rest tumble low in the dust.
inline bool launched(const Blast& b, int i) {
    if (i == LeftTread || i == RightTread) return !attached(b, i);
    if (i == Roof) return !attached(b, Roof);
    if (i == Nose) return attached(b, Roof) || fx::hashf(b.seed, 79) < 0.38f;
    if (i == LeftCap || i == RightCap) return i == (fx::hashf(b.seed, 80) < 0.5f ? LeftCap : RightCap);
    return i == (attached(b, LeftTread) ? RightBow : LeftBow) && fx::hashf(b.seed, 78) < 0.56f;
}

inline Pose pose(const Blast& b, int i, float t) {
    const auto& s = kSections[std::size_t(i)];
    const float yaw = b.facing * (fx::kPi / 16);
    const auto r = [key = b.seed + std::uint32_t(i) * 47](unsigned lane) { return fx::hashf(key, lane) - 0.5f; };
    const bool fixed = attached(b, i);
    const float drift = (fx::hashf(b.seed, 91) - 0.5f) * 1.8f;
    const float angle = yaw + s.angle + 1.07f * r(1) + drift;
    const bool high = launched(b, i);
    const float length = fixed ? 2 + r(2) * 3 : high ? s.reach * (1.05f + 0.58f * r(2)) : 21 + 20 * r(2);
    const float flight = fixed ? 0.43f : high ? std::max(1.53f, s.flight * (1 + 0.39f * r(3))) : 0.93f + 0.42f * r(3);
    const float start = fixed ? 0 : 0.17f * (r(5) + 0.5f);
    const float f = std::clamp((t - start) / flight, 0.0f, 1.0f);
    const float bounce = std::clamp((t - start - flight) / (0.28f * flight), 0.0f, 1.0f);
    const float slide = fx::smooth01(1.28f * flight, 1.47f * flight, t - start);
    const float reach = length * (f * (1.34f - 0.46f * f) + 0.09f * bounce + 0.03f * slide);
    const float z = 41.0f * flight * flight * (f * (1 - f) + 0.0784f * bounce * (1 - bounce));
    const float turns = s.turns * (r(6) > 0 ? 1 : -1);
    const float spin = (fixed ? r(4) * 0.75f : turns * 3.6f + r(4) * 5.2f) * (0.82f * f + 0.15f * bounce + 0.03f * slide);
    const float roll = ((fixed ? 0 : turns * fx::kPi) + r(7) * 0.98f) * (0.87f * f + 0.13f * bounce);
    return {b.x + std::cos(yaw) * s.x - std::sin(yaw) * s.y + std::cos(angle) * reach,
            b.y + std::sin(yaw) * s.x + std::cos(yaw) * s.y + std::sin(angle) * reach, z, spin, roll, start + flight};
}

// A torn seam can burn in the belly, beside the surviving track or at both
// spots. Split a single fire's particle and light budget between them.
struct FireBed {
    float share, life;
};

inline FireBed fireBed(const Blast& b, int i) {
    if (i != Hull && ((i != LeftTread && i != RightTread) || !attached(b, i))) return {};
    const float edge = fx::smooth01(0.13f, 0.87f, fx::hashf(b.seed, 239));
    const float share = i == Hull ? 1 - edge : edge;
    return {share, (0.66f + 0.34f * share) * (3.4f + 7.1f * fx::hashf(b.seed, 240 + i))};
}

// Irregular pulses follow the opening in the hull. A steep column and a low
// lateral plume have different silhouettes, even at the same camera angle.
struct Flare {
    float x, y, z, delay, scale;
};

inline int flareCount(const Blast& b) { return 1 + int(b.seed % 3); }

inline Flare flare(const Blast& b, int i) {
    const float lift = fx::hashf(b.seed, 226);
    const float side = attached(b, LeftTread) ? 0 : fx::kPi;
    const float angle = b.facing * (fx::kPi / 16) + side + 3.2f * (fx::hashf(b.seed, 227) - 0.5f) +
                        0.9f * (fx::hashf(b.seed, 228 + i) - 0.5f);
    const float radius = (15 + 10 * i) * (1 - 0.83f * lift);
    const float delay = 0.24f + 0.13f * fx::hashf(b.seed, 231) + i * (0.18f + 0.21f * fx::hashf(b.seed, 232));
    return {b.x + std::cos(angle) * radius, b.y + std::sin(angle) * radius, 10 + lift * (22 + 12 * i),
            delay, 0.76f + 0.48f * fx::hashf(b.seed, 233 + i) - 0.09f * i};
}

// Clip each face to the nearest section. Distance to the bisecting plane
// is linear, so a cut vertex can keep the interpolated texture coordinates.
struct Point { float x, y, h = 0; };

template<class V> struct Polygon {
    std::array<V, kParts + 4> points{};
    int count = 0;
    Point pivot{};
};
using Cells = std::array<Polygon<Point>, kParts>;

template<class V, class Position, class Mix>
void clip(Polygon<V>& poly, Point keep, Point drop, Position position, Mix mix) {
    if (poly.count == 0) return;
    const auto dist = [&](const V& v) {
        const Point p = position(v);
        return (2 * p.x - keep.x - drop.x) * (drop.x - keep.x) +
               (2 * p.y - keep.y - drop.y) * (drop.y - keep.y) +
               (2 * p.h - keep.h - drop.h) * (drop.h - keep.h);
    };
    Polygon<V> out;
    out.pivot = poly.pivot;
    // A convex polygon gains at most one vertex per plane. Also bound writes
    // for a nearly coplanar face whose distances alternate sign from round-off.
    auto append = [&](const V& v) {
        if (out.count < int(out.points.size())) out.points[out.count++] = v;
    };
    auto prev = poly.count - 1;
    float d = dist(poly.points[prev]);
    for (int i = 0; i < poly.count; ++i) {
        const float e = dist(poly.points[i]);
        if ((d < 0 && e > 0) || (d > 0 && e < 0))
            append(mix(poly.points[prev], poly.points[i], d / (d - e)));
        if (e <= 0) append(poly.points[i]);
        prev = i;
        d = e;
    }
    poly = out;
}

constexpr float kHeight[kParts] = {2, 4, 4, 9.5f, 6, 12, 14, 3, 5, 6, 4};

inline Cells cut(const Blast& b, float ox, float oy, float width, float height) {
    Cells result;
    for (int i = 0; i < kParts; ++i) {
        const auto p = pose(b, i, 0);
        result[i].pivot = {p.x - b.x, p.y - b.y - kHeight[i]};
    }
    for (int i = 0; i < kParts; ++i) {
        auto& p = result[i];
        p.points = {{{-ox, -oy}, {width - ox, -oy}, {width - ox, height - oy}, {-ox, height - oy}}};
        p.count = 4;
        for (int j = 0; j < kParts; ++j)
            if (j != i)
                clip(p, p.pivot, result[j].pivot, [](Point a) { return a; },
                     [](Point a, Point b, float t) { return Point{a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t}; });
    }
    return result;
}

}  // namespace d2k::render::devastator
