#include "render3d/repair_service.hpp"

#include "formats/model3d.hpp"

#include <algorithm>
#include <cmath>

namespace d2k::render3d::repair {
namespace {
constexpr Vec3 up{0, 1, 0};
constexpr float kTip = 5.35f, kGap = .72f, kReach = .88f;

float ease(float x) {
    x = std::clamp(x, 0.f, 1.f);
    return x * x * (3.f - 2.f * x);
}
Vec3 mix(Vec3 a, Vec3 b, float t) { return a + (b - a) * t; }
Vec3 flat(Vec3 v) { return {v.x, 0, v.z}; }

Mat4 frame(Vec3 p, Vec3 dir, Vec3 pin) {
    const Vec3 y = normalize(dir), x = normalize(cross(y, pin)), z = cross(x, y);
    return {{x.x, x.y, x.z, 0, y.x, y.y, y.z, 0, z.x, z.y, z.z, 0, p.x, p.y, p.z, 1}};
}
Mat4 inverseRigid(const Mat4& m) {
    Mat4 inv;
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) inv.at(i, j) = m.at(j, i);
        inv.at(i, 3) = -dot({m.at(0, i), m.at(1, i), m.at(2, i)}, {m.m[12], m.m[13], m.m[14]});
    }
    return inv;
}

}  // namespace

void Cycle::update(Visit car, std::uint32_t tick, float dt) {
    if (tick < seen || (car.index >= 0 && (car.index != last.index || car.born != last.born))) {
        *this = {};
        seen = tick;
        last = car;
    }
    elapsed += dt;
    if (car.index < 0) {
        working = false;
        finishing = true;
    } else if (tick != seen) {
        // Repairing also covers waiting for money. Only observed healing
        // advances the tools. Estimate the time to departure at this game speed.
        const float span = float(tick - seen);
        const float period = elapsed / span;
        if (period > 0) secondsPerTick += (period - secondsPerTick) * (secondsPerTick ? .22f : 1.f);
        const int healed = car.health - last.health;
        if (healed > 0)
            finishing = (car.maximum - car.health) * secondsPerTick * span <= .46f * healed;
        working = healed > 0 && !finishing;
        seen = tick;
        elapsed = 0;
        last = car;
    }
    if (working) {
        stall = 0;
        clock += dt;
        travel = std::min(1.f, travel + dt / .74f);
        lift = std::max(0.f, lift - dt / .18f);
    } else {
        stall += dt;
        lift = std::min(1.f, lift + dt / .16f);
        if (finishing || stall >= .48f) travel = std::max(0.f, travel - dt / .39f);
    }
}

namespace {
const std::array<Vec3, Surface::count>& directions() {
    static const auto axes = [] {
        std::array<Vec3, Surface::count> out;
        for (int i = 0; i < Surface::count; ++i) {
            const float a = 2 * kPi * i / Surface::count;
            out[i] = {std::cos(a), 0, std::sin(a)};
        }
        return out;
    }();
    return axes;
}
}  // namespace

void separate(std::span<Traffic> line) {
    // At a busy pad two adjacent cells are closer than a harvester's
    // length. Give the visitor at the centre priority. As it leaves, both
    // vehicles share the correction, including when their paths cross.
    for (auto& car : line) car.shift = {};
    auto weight = [](const Traffic& car) {
        return ease(length(flat(car.centre)) / 28.f);
    };
    auto move = [](Traffic& car, Vec3 step) {
        car.shift = car.shift + step;
        const float d = length(car.shift);
        if (d > 32) car.shift = car.shift * (32.f / d);
    };
    // Two vehicles need one pass. In a longer line a following vehicle
    // may push its predecessor towards the pad. Bound that work.
    const int passes = line.size() > 2 ? 6 : 1;
    for (int pass = 0; pass < passes; ++pass) {
        bool moved = false;
        for (std::size_t i = 0; i < line.size(); ++i)
            for (std::size_t j = i + 1; j < line.size(); ++j) {
                auto& a = line[i];
                auto& b = line[j];
                const Vec3 delta = flat((a.centre + a.shift) - (b.centre + b.shift));
                const float d = length(delta);
                const float space = a.radius + b.radius + 4.f - d;
                if (d < .1f || space <= .01f) continue;
                const float x = weight(a), y = weight(b);
                if (x + y < .001f) continue;
                const Vec3 shift = delta * (space / (d * (x + y)));
                move(a, shift * x);
                move(b, shift * -y);
                moved = true;
            }
        if (!moved) break;
    }
    // The order can end before either participant clears the rim. Use
    // distance for this handover and ignore old orders away from the pad.
    for (auto& car : line)
        car.shift = car.shift * ease((100 - length(flat(car.centre))) / 36.f);
}

Rail rail(float obstruction) {
    // A visitor can be waiting where the boom is working. Fold the
    // arm first, then sink its carriage. Reverse this sequence as it leaves.
    return {1 - ease(obstruction / .44f), ease((obstruction - .44f) / .56f)};
}

// Inside the occupied cells the low outer plates carry traffic at the same
// level as the centre. Outside them the unit eases onto the foundation.
float approach(Vec3 relative) {
    return ease((63.75f - length(flat(relative))) / 18.75f);
}

void Surface::ride(Mat4& body, const Apron& pad, float deck) const {
    // Smooth support round the pad, including the projecting signals and
    // copper comb. A vehicle approaches on its leading wheels, not its centre.
    if (!valid || pad.scale <= 0) return;
    const Vec3 delta{body.m[12] - pad.origin.x, 0, body.m[14] - pad.origin.z};
    const float ground = body.m[13] - deck;
    const float height = pad.origin.y + 2.98f * pad.scale;
    const float rise = height - ground;
    auto weight = [&](Vec3 p) {
        const float u = (p.x + delta.x) / (48 * pad.scale);
        const float v = (p.z + delta.z) / (57 * pad.scale);
        const float radius = std::sqrt(std::sqrt(u*u*u*u + v*v*v*v));
        return ease((1.32f - radius) / .32f);
    };
    const Vec3 forward{body.m[8], 0, body.m[10]};
    const float front = feet[12].z, rear = feet[4].z;
    const float slope = (weight(forward * rear) - weight(forward * front)) * rise / std::max(rear - front, 1.f);
    const float a = std::clamp(slope, -.18f, .18f);
    const float c = std::cos(a), s = std::sin(a);
    const auto tilted = body * Mat4{{1, 0, 0, 0, 0, c, -s, 0, 0, s, c, 0, 0, 0, 0, 1}};
    float lift = 0, contact = 0, lowest = 0;
    auto support = [&](Vec3 v) {
        const auto p = tilted * Vec4{v.x, v.y, v.z, 0};
        const float k = weight({p.x, 0, p.z});
        lift = std::max(lift, k * (rise - p.y));
        lowest = std::min(lowest, p.y);
        contact = std::max(contact, k);
    };
    for (Vec3 v : feet) support(v);
    for (Vec3 v : sole) if (v.y < 1e9f) support(v);
    if (contact == 0) return;
    body = tilted;
    body.m[13] = ground + std::max(lift, -lowest * ease(contact * 3));
}

float Surface::retract(const Mat4& body, Vec3 fixture, float radius) const {
    const Vec3 origin{body.m[12], 0, body.m[14]};
    const auto offset = flat(fixture) - origin;
    const Vec3 local{dot(offset, {body.m[0], 0, body.m[2]}), 0,
                     dot(offset, {body.m[8], 0, body.m[10]})};
    // The projected hull is deliberately conservative between sample angles.
    // The lead-in shrinks near the centre, where even a harvester must leave
    // both arms free to work. At rest on a post it stays down indefinitely.
    float gap = -1e9f;
    for (int i = 0; i < count; ++i) gap = std::max(gap, dot(local, directions()[i]) - extent[i]);
    return 1 - ease((gap - radius - 1.5f) / std::min(17.f, 2.f + length(origin)));
}

Surface sample(const formats::MeshPart& body, const formats::MeshPart* paint) {
    Surface surface;
    if (body.tris.empty()) return surface;
    auto vertices = [&](auto visit) {
        for (const auto* mesh : {&body, paint}) {
            if (!mesh) continue;
            for (const auto& v : mesh->tris) visit(Vec3{v.pos[0], v.pos[1], v.pos[2]});
        }
    };
    float radius = 0;
    surface.feet.back().y = 1e9f;
    vertices([&](Vec3 p) {
        radius = std::max(radius, dot(flat(p), p));
        if (p.y < surface.feet.back().y) surface.feet.back() = p;
    });
    if (radius < 1.f) return surface;
    surface.radius = std::sqrt(radius);
    const float step = surface.radius * 0.29f;
    for (int i = 0; i < int(surface.sides.size()); ++i) {
        const Vec3 dir = directions()[i], along = cross(dir, up);
        float low = 1e9f;
        float best[3] = {-1e9f, -1e9f, -1e9f};
        vertices([&](Vec3 p) {
            const float depth = dot(p, dir);
            surface.extent[i] = std::max(surface.extent[i], depth);
            const float foot = p.y - .16f * depth;
            if (foot < low) {
                low = foot;
                surface.feet[i] = p;
            }
            const float edge = depth + .12f * std::min(p.y, 7.f) - .16f * std::max(p.y - 7.f, 0.f)
                                     - .95f * std::max(3.2f - p.y, 0.f);
            const float offset = dot(p, along);
            for (int j = 0; j < 3; ++j) {
                const float score = edge - 0.29f * std::abs(offset - (j - 1) * step);
                if (score <= best[j]) continue;
                best[j] = score;
                surface.sides[i][j] = p;
            }
        });
    }
    // A long track can meet the break in slope between its two ends.
    for (auto& v : surface.sole) v.y = 1e9f;
    const auto& d = surface.extent;
    vertices([&](Vec3 v) {
        if (v.y > surface.feet.back().y + 3.f) return;
        const int x = std::clamp(int(4 * (v.x + d[8]) / std::max(1.f, d[0] + d[8])), 0, 3);
        const int z = std::clamp(int(12 * (v.z + d[12]) / std::max(1.f, d[4] + d[12])), 0, 11);
        auto& low = surface.sole[z * 4 + x];
        if (v.y < low.y) low = v;
    });
    surface.valid = true;
    return surface;
}

Points Surface::targets(const Mat4& body, Vec3 base, float scale) const {
    const Vec3 d = base - Vec3{body.m[12], body.m[13], body.m[14]};
    const float x = dot(d, {body.m[0], body.m[1], body.m[2]});
    const float z = dot(d, {body.m[8], body.m[9], body.m[10]});
    const int n = int(sides.size());
    const int i = int(std::round(std::atan2(z, x) * n / (2 * kPi)));
    auto world = [&](Vec3 v) {
        const auto p = body * Vec4{v.x, v.y, v.z, 1};
        return Vec3{p.x, p.y, p.z};
    };
    auto reachable = [&](Vec3 v) {
        const float h = length(flat(v - base)) - scale * kReach * (kTip + kGap);
        const float y = v.y - base.y + scale * std::sqrt(1 - kReach * kReach) * (kTip + kGap);
        return h*h + y*y < (36.5f * scale) * (36.5f * scale);
    };
    Points result = sides[(i + n) % n];
    for (auto& v : result) v = world(v);
    // A diagonal approach to a narrow vehicle can put the middle of
    // the flank beyond the two links. Stay on nearby exposed points.
    for (const int j : {1, 0, 2}) {
        auto near = [&](Vec3 v) { return j == 1 || length(v - result[1]) <= 12 * scale; };
        if (near(result[j]) && reachable(result[j])) continue;
        Vec3 best = result[j];
        float cost = 1e9f;
        for (int k : {0, 1, -1, 2, -2}) {
            for (auto vertex : sides[(i + n + k) % n]) {
                const auto p = world(vertex);
                if (!near(p) || !reachable(p)) continue;
                const float score = length(p - result[j]) + 3 * std::abs(k);
                if (score < cost) {
                    cost = score;
                    best = p;
                }
            }
        }
        result[j] = best;
    }
    return result;
}

std::optional<Mount> mount(Vec3 base, Vec3 elbow, Vec3 wrist) {
    const float scale = (wrist.y - base.y) / 8.f;
    const float span = length(elbow - base);
    if (!(scale > .1f && scale < 10.f && length(flat(wrist - base)) < .02f &&
          std::abs(span / scale - 18.3f) < .02f && std::abs(length(wrist - elbow) - span) < .02f))
        return std::nullopt;
    const auto t = normalize(flat(elbow - base)), pin = cross(t, up);
    const auto aim = t * -.8f - up * .6f;
    return Mount{base, t, span, scale, {
        inverseRigid(frame(base, up, pin)),
        inverseRigid(frame(base, elbow - base, pin)),
        inverseRigid(frame(elbow, wrist - elbow, pin)),
        inverseRigid(frame(wrist, aim, pin))
    }};
}

Pose pose(const Mount& arm, const Cycle& cycle, const Points& targets, int side) {
    Pose p;
    const float s = arm.scale, t = ease((cycle.travel - .08f * side) / (1.f - .08f * side));
    if (t <= 0) return p;
    const float beat = .83f * cycle.clock + .47f * side;
    const int stroke = int(beat);
    const float phase = beat - stroke;
    const float shift = ease(phase / .36f);
    const float hover = 4 * shift * (1 - shift);
    // Work in both directions. Lift clear before passing to the next panel.
    auto lane = [](int i) { return 2 - std::abs(i % 4 - 2); };
    p.contact = mix(targets[lane(stroke)], targets[lane(stroke + 1)], shift);
    p.outward = normalize(flat(arm.base - p.contact));
    const auto ahead = normalize(mix(arm.tangent, p.outward, ease(t * 1.33f))) * -1;
    const auto pin = cross(up, ahead);
    const Vec3 aim = ahead * (.8f + (kReach - .8f) * t);
    const Vec3 tool = aim - up * std::sqrt(1 - dot(aim, aim));
    const float hoverHeight = 3.4f * hover + 2.85f * ease(cycle.lift);
    const Vec3 at = p.contact - tool * (s * (kTip + kGap + hoverHeight));
    const float forward = length(flat(at - arm.base)) * t;
    const float raise = 8.f * s * (1 - t) + (at.y - arm.base.y) * t + 39.f * s * t * (1 - t);
    const Vec3 goal = ahead * forward + up * raise;
    // Both pins stay horizontal, including at the vertical, folded pose.
    // The wrist follows a raised arc over the deck. Never stretch a link.
    const float reach = std::min(length(goal), 2.f * arm.length - .02f);
    const Vec3 n = normalize(goal);
    const float half = .5f * reach;
    const Vec3 elbow = arm.base + n * half + cross(n, pin) * std::sqrt(arm.length * arm.length - half * half);
    const Vec3 wrist = arm.base + n * reach;
    const Mat4 probe = frame(wrist, tool, pin);
    p.transforms[0] = frame(arm.base, up, pin) * arm.inverse[0];
    p.transforms[1] = frame(arm.base, elbow - arm.base, pin) * arm.inverse[1];
    p.transforms[2] = frame(elbow, wrist - elbow, pin) * arm.inverse[2];
    p.transforms[3] = probe * arm.inverse[3];
    for (int j = 0; j < 2; ++j) {
        Mat4 finger = probe;
        const float gap = (.68f * hover + .42f * cycle.lift + .46f * (1 - t)) * s * t;
        for (int i = 0; i < 3; ++i) finger.at(i, 3) += probe.at(i, 0) * gap * (j ? 1 : -1);
        p.transforms[4 + j] = finger * arm.inverse[3];
    }
    p.tip = wrist + tool * (kTip * s);
    if (cycle.working && cycle.travel >= 1 && cycle.lift == 0 && length(p.tip - p.contact) < (kGap + .09f) * s)
        p.arc = ease((phase - .38f) / .084f) * ease((.95f - phase) / .13f);
    return p;
}

}  // namespace d2k::render3d::repair
