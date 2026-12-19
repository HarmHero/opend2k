#include "render3d/sandworm.hpp"
#include "render/cloak.hpp"

#include <algorithm>
#include <cmath>

namespace d2k::render3d::sandworm {
namespace {
constexpr float kDiveRate = 2.2f;
constexpr float kSubmerged = 2.76f;
constexpr float kRadius = 68.0f;  // larger than the hide radius, even on the inside of a bend

float ease(float a, float b, float t) {
    const float k = std::clamp((t - a) / (b - a), 0.0f, 1.0f);
    return k * k * (3 - 2 * k);
}

bool matches(const game::WormMeal& m, const game::Explosion& e) {
    return m.maw >= 0 && e.alive && e.side == m.wormSide && e.index == m.maw && m.x == (e.posX >> 16) && m.y == (e.posY >> 16);
}
}  // namespace

void Sequence::update(const game::World& w, int viewer, bool enabled, bool shroud, Vec3 right, float dt) {
    const auto now = w.gameTicks();
    const auto since = viewer_ == -1 ? game::kShotEventTicks + 1 : now - lastTick_;
    lastTick_ = now;
    const bool reset = viewer_ != -1 && (viewer != viewer_ || since > 0x7fffffffu);
    viewer_ = viewer;
    if (!enabled || reset) {
        strikes_.clear();
        return;
    }
    auto hidden = [&](int x, int z) {
        return !w.inBounds(x >> 5, z >> 5) || (shroud && (w.cell(x >> 5, z >> 5).shroud & 15) == 1);
    };
    std::erase_if(strikes_, [&](Strike& a) {
        a.age += dt * (a.retreating ? kDiveRate : 1);
        const auto& m = a.meal;
        if (hidden(m.x, m.y)) return true;
        if (a.age < kDuration) return false;
        // The original animation advances in ticks. At 8 Hz the jaws can
        // outlast even the settling dust. Keep masking just that slot.
        const auto& slots = w.sides()[m.wormSide].explosions;
        return m.maw < 0 || std::size_t(m.maw) >= slots.size() || !matches(m, slots[m.maw]);
    });
    if (!since) return;
    for (const auto& m : w.wormMeals()) {
        if (now - m.tick >= since || hidden(m.x, m.y)) continue;
        // Limit the cost of crowded custom missions. Other mouths retain their sprite.
        if (strikes_.size() == 6) continue;
        // An adjacent meal at high speed can arrive before this worm has dived.
        // Let it finish the arc, keep the next victim on the ground and start
        // the next sand heave just before the last ring slips out of sight.
        float delay = 0;
        for (auto& a : strikes_) {
            if (a.meal.wormSide != m.wormSide || a.meal.wormIndex != m.wormIndex || a.age >= kSubmerged) continue;
            a.retreating = true;
            delay = std::max(delay, (kSubmerged - a.age) / kDiveRate - 0.1f);
        }
        const auto seed = m.tick * 0x9e3779b9u + unsigned(m.x) * 0x85ebca6bu + unsigned(m.y) * 0x7f4a7c15u;
        // Roll the head out of the incoming path and into three-quarter view. Never
        // billboard it afterwards. A stereo pair shares this decision and the same pose.
        const float yaw = float(m.facing) * 0.19634954f;
        const Vec3 incoming{std::sin(yaw), 0, -std::cos(yaw)};
        const Vec3 toward{-right.z, 0, right.x};
        const float bank = dot(incoming, right) > 0.08f ? -1.0f : 1.0f;
        const Vec3 dir = normalize(toward + right * (bank * (1.271f + (seed & 255) * 0.00094f)) + incoming * 0.10f);
        const auto& u = m.victim;
        const bool seen = !hidden(u.posX >> 16, u.posY >> 16) && !(u.flags & game::unit_flags::kNotDrawn) &&
                          !render::cloakedFrom(u, viewer);
        strikes_.push_back({m, dir, -delay, seed, seen, -bank});
    }
}

bool Sequence::surfaced(int side, int index) const {
    for (const auto& a : strikes_)
        if (a.meal.wormSide == side && a.meal.wormIndex == index && a.age < kSubmerged) return true;
    return false;
}

bool Sequence::replaces(const game::Explosion& e) const {
    for (const auto& a : strikes_)
        if (matches(a.meal, e)) return true;
    return false;
}

bool Sequence::replaces(const game::Unit& u, std::uint32_t tick) const {
    if (u.state != game::UnitState::Dead) return false;
    for (const auto& a : strikes_) {
        const auto& v = a.meal.victim;
        if (tick - a.meal.tick <= 10 && v.side == u.side && v.index == u.index && v.type == u.type &&
            v.bornTick == u.bornTick && v.posX == u.posX && v.posY == u.posY) return true;
    }
    return false;
}

Section Pose::section(float s) const {
    // An arc joined tangentially to the buried column. Changing the angle moves
    // the join along the spine. The distance between plates stays constant.
    // The short rigid hood projects beyond the curved neck.
    const float hood = 36 * ease(0.54f, 1.24f, age);
    const float extension = std::max(0.0f, hood - s);
    s = std::max(0.0f, s - hood);
    const float theta = std::max(0.0f, bend - s / kRadius);
    const float c = std::cos(theta), h = std::sin(theta);
    const Vec3 up{0, 1, 0};
    const Vec3 p = dir * (kRadius * (1 - c)) + up * (shoulder + kRadius * h - std::max(0.0f, s - kRadius * bend));
    const Vec3 axis = dir * h + up * c;
    return {p + axis * extension, axis, {dir.z, 0, -dir.x}, up * h - dir * c};
}

namespace {
constexpr float kRelease = 0.765f;

Pose motion(Vec3 dir, float t, bool seen) {
    // Build pressure before breaking through. A brief recoil meets the load,
    // the bolus travels down the neck, then the head pitches past horizontal.
    const float lift = ease(0.15f, 0.98f, t);
    const float bend = 1.17f * ease(0.31f, 1.22f, t) + 0.50f * ease(1.11f, 1.39f, t)
                       - 0.195f * ease(1.38f, 1.78f, t) + 1.044f * ease(1.81f, 2.85f, t);
    const float shoulder = -11 + 12 * ease(0.02f, 0.26f, t) + 29 * ease(0.16f, 0.93f, t)
                           - 7 * ease(1.06f, 1.39f, t) + 5 * ease(1.39f, 1.70f, t) - 165 * ease(1.88f, 3.03f, t);
    const float gape = (0.41f + 0.59f * ease(0.02f, 0.39f, t) - 0.17f * ease(1.06f, 1.28f, t)
                        + 0.17f * ease(1.28f, 1.54f, t)) * (1 - ease(1.76f, 2.24f, t));
    const float swallow = ease(1.075f, 1.56f, t);
    // The second whorl supports the load from below, lets it rise free
    // under its own momentum and receives it on the return stroke.
    const float grip = ease(0.13f, 0.39f, t) * (1 - ease(0.63f, 0.86f, t))
                       + ease(1.04f, 1.225f, t) * (1 - ease(1.235f, 1.46f, t));
    return {dir, t, bend, shoulder, gape, lift, ease(kImpact, 1.355f, t), swallow, grip, seen && t < 1.58f};
}

Vec3 supported(const Pose& p, float halfHeight) {
    const auto h = p.section(0);
    return h.p + h.axis * (2 + 0.75f * halfHeight) - h.crown * (3 * p.lift);
}
}  // namespace

Pose pose(const Strike& strike, float t) {
    auto p = motion(strike.dir, t, strike.visibleVictim);
    p.twist = 0.32f + (strike.seed & 7) * 0.052f;
    return p;
}

Vec3 Pose::carry(Vec3 from, float halfHeight) const {
    return prey(halfHeight) + from * (1 - ease(0.03f, 0.41f, age));
}

Vec3 Pose::prey(float halfHeight) const {
    if (age <= kRelease) {
        const float k = ease(0.075f, 0.27f, age);
        const float tug = 3 * ease(0.06f, 0.22f, age);
        return Vec3{0, (halfHeight + tug) * (1 - k), 0} + supported(*this, halfHeight) * k;
    }
    // The lip decelerates. The vehicle leaves it along the tangent, then falls
    // under gravity while the worm is still rising. Sample at the release time,
    // never from previous frames (pause, stereo and low frame rates).
    const float contact = ease(1.015f, 1.13f, age);
    const auto throat = section(6 + swallow * 51);
    const auto inside = throat.p - throat.crown * (9 * (1 - ease(kImpact, 1.39f, age)));
    if (contact >= 1) return inside;
    const auto hold = [&](float t) { return supported(motion(dir, t, true), halfHeight); };
    constexpr float step = 0.002f;
    const Vec3 v = (hold(kRelease + step) - hold(kRelease - step)) * (0.5f / step);
    const float dt = age - kRelease;
    const auto free = hold(kRelease) + v * dt - Vec3{0, 439 * dt * dt, 0};
    return free + (inside - free) * contact;
}

float Pose::lampPower(const game::Unit& victim) const {
    // Same exclusions as the ground vehicle in SceneLights::addModelUnit.
    using namespace game::unit_flags;
    if (!caught || !victim.alive || victim.state == game::UnitState::Dead || victim.stealthTimer ||
        (victim.flags & (kNotDrawn | kFlying | kCarried | kDrawnBehind | kCloaked))) return 0;
    return 1 - ease(kImpact, kImpact + 0.045f, age);
}

Mat4 Pose::hull(Vec3 centre, float mid, float yaw, float scale, bool infantry) const {
    // Roll off one row of hooks. The free end pitches ahead of the other
    // before contact, independently of the changing angle of the neck.
    const float fall = ease(0.54f, 1.18f, age);
    const float pitch = infantry ? bend * 0.48f + 0.19f * lift + 1.34f * swallow
                                 : 0.24f * lift + 0.42f * fall + 0.80f * swallow;
    yaw += twist * (infantry ? lift : 0.49f * lift + 0.34f * fall) + 1.29f * swallow;
    const float roll = infantry ? -0.43f * lift + 1.5f * swallow : -0.24f * lift + 0.83f * fall + 0.61f * swallow;
    const Vec3 right{std::cos(yaw), 0, std::sin(yaw)}, up{0, 1, 0}, back{-right.z, 0, right.x};
    const Vec3 side{dir.z, 0, -dir.x};
    const float c = std::cos(pitch), s = std::sin(pitch);
    auto tip = [&](Vec3 v) { return v * c + cross(side, v) * s + side * ((1 - c) * dot(side, v)); };
    const float nose = infantry ? 0 : 1.34f * fall + 0.53f * swallow;
    const Vec3 raised = up * std::cos(nose) + back * std::sin(nose);
    const Vec3 longAxis = back * std::cos(nose) - up * std::sin(nose);
    const Vec3 x = tip(right * std::cos(roll) - raised * std::sin(roll));
    const Vec3 y = tip(right * std::sin(roll) + raised * std::cos(roll));
    const float k = infantry ? 0 : crush;
    Mat4 m;
    auto column = [&](int i, Vec3 v) {
        m.at(0, i) = v.x;
        m.at(1, i) = v.y;
        m.at(2, i) = v.z;
    };
    column(0, x * (scale * (1 - 0.21f * k)));
    column(1, y * (scale * (1 - 0.49f * k)));
    column(2, (tip(longAxis) * (1 - 0.37f * k) - y * (0.23f * k)) * scale);
    column(3, centre - y * (mid * (1 - 0.49f * k)));
    return m;
}

}  // namespace d2k::render3d::sandworm
