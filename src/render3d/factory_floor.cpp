#include "render3d/factory_floor.hpp"

#include "formats/model3d.hpp"

#include <algorithm>
#include <limits>
#include <unordered_map>
#include <cmath>

namespace d2k::render3d::factory {

void Line::update(Order order, float dt, bool shuttered) {
    order.progress = std::clamp(order.progress, 0.f, 1.f);
    dt = std::clamp(dt, 0.f, .1f);
    welding = false;
    clearance = std::max(0.f, clearance - dt);
    bool closing = false;
    if (order.released) {
        type = -1;
        progress = 0;
        dismantling = false;
        clearance = .58f;
    }
    if (!dismantling && type >= 0 && (order.type != type || order.progress + .00001f < progress)) {
        // Only a missing/replaced order with no vehicle leaving runs the line backwards.
        // Small orders take less time. An immediately queued replacement can start paying
        // while the preceding shell is coming apart.
        dismantling = true;
        returnRate = progress / (.30f + 1.42f * progress);
    }
    if (dismantling) {
        const float rush = order.type >= 0 ? std::clamp(1 + 6 * order.progress, 1.f, 5.f) : 1.f;
        progress = std::max(0.f, progress - dt * returnRate * rush);
        if (progress <= .00001f || (!shuttered && order.type >= 0 && order.progress > .75f)) {
            progress = 0;
            // A zero-progress assembly still carries its turret overhead. Stow
            // it behind the closed gate unless the next order reuses it.
            closing = shuttered && order.type != type;
            if (!closing) {
                dismantling = false;
                type = -1;
            }
        }
    }
    if (!dismantling && order.type >= 0) {
        if (type != order.type) {
            type = order.type;
            progress = 0;
            clock = 0;
        }
        // Render frames between simulation ticks must not switch the tools off.
        still = order.progress > progress ? 0.f : still + dt;
        progress = order.progress;
        welding = !order.held && progress > 0 && progress < 1 && still < .12f;
        if (welding) clock += dt;
    }
    const bool clear = order.occupied || clearance > 0;
    if (clear || (fresh && type >= 0 && progress > .01f)) open = 1;
    else if (closing) {
        // The simulation is already paying for a replacement. Exchange the
        // assembly behind the doors and pick up live progress next frame.
        open = std::max(0.f, open - dt * (order.type >= 0 ? 2.4f : .895f));
        if (open == 0) {
            type = -1;
            dismantling = false;
        }
    } else if (type >= 0) open = std::min(1.f, open + dt * 1.04f);
    else open = std::max(0.f, open - dt * .895f);
    fresh = false;
}

void WorkLight::update(std::optional<float> position, bool dim, float dt) {
    dt = std::clamp(dt, 0.f, .1f);
    const float target = position ? (dim ? .4f : 1.f) : 0.f;
    // Keep the spot at the last occupied station as it fades. A second
    // chassis may first fit near the rear wall while the lamp is still lit.
    if (position) {
        const float reach = 24.f * dt;
        if (power <= .001f) depth = *position;
        else depth += std::clamp(*position - depth, -reach, reach);
    }
    if (fresh) power = target;
    else power += std::clamp(target - power, -2.45f * dt, 3.8f * dt);
    fresh = false;
}

Shutter fold(Vec3 fixed, Vec3 folded, Vec3 track, float travel) {
    // At rest both leaves sit in front of the building, folded back to back.
    // The second pivot supplies the length and direction of the open leaf, so
    // both house variants and scaled models keep the hinge exactly connected.
    const Vec3 arm = folded - fixed;
    const Vec3 out = normalize(arm);
    const Vec3 axis = normalize(cross(out, track));
    const float t = std::clamp(travel, 0.f, 1.f);
    const float angle = 1.570796327f * (1 - t * t * (3 - 2 * t));
    const float s = std::sin(angle), c = std::cos(angle);
    auto hinge = [&](Vec3 p, float sign) {
        auto turn = [&](Vec3 v) {
            return v * c + cross(axis, v) * (s * sign) + axis * (dot(axis, v) * (1 - c));
        };
        Vec3 x = turn({1, 0, 0}), y = turn({0, 1, 0}), z = turn({0, 0, 1});
        return Mat4{{x.x, x.y, x.z, 0, y.x, y.y, y.z, 0, z.x, z.y, z.z, 0, p.x, p.y, p.z, 1}};
    };
    return {hinge(fixed, 1), hinge(fixed + arm * c + track * (length(arm) * s), -1)};
}

float lead(float offset, float distance, float laneLength) {
    if (!offset || laneLength <= 0 || distance >= laneLength) return 0;
    const float s = std::max(0.f, distance / laneLength);
    if (offset < 0) return offset * (1 - s) * (1 - s);
    offset = std::min(offset, .78f * laneLength);
    return offset * std::pow(1.f - s, std::min(2.f, .9f * laneLength / offset));
}

namespace {
float smooth(float t) {
    t = std::clamp(t, 0.f, 1.f);
    return t * t * (3 - 2 * t);
}

constexpr float bayBack(bool heavy) { return heavy ? 25.f : 13.f; }

// Highest contact under a rectangular hoist pad. Clip the triangle in XZ
// first. A rib crossing the pad can have all its vertices outside the pad.
float padHeight(Vec3 a, Vec3 b, Vec3 c, float halfWidth, float halfDepth) {
    if (std::min({a.x, b.x, c.x}) > halfWidth || std::max({a.x, b.x, c.x}) < -halfWidth ||
        std::min({a.z, b.z, c.z}) > halfDepth || std::max({a.z, b.z, c.z}) < -halfDepth) return 0;
    // Clipping a convex triangle against four planes adds at most four corners.
    std::array<Vec3, 7> points{a, b, c};
    int count = 3;
    auto clip = [&](Vec3 normal, float extent) {
        if (!count) return;
        std::array<Vec3, 7> next{};
        int n = 0;
        Vec3 prev = points[count - 1];
        float d = dot(prev, normal) - extent;
        for (int j = 0; j < count; ++j) {
            const Vec3 cur = points[j];
            const float e = dot(cur, normal) - extent;
            if ((d > 0 && e < 0) || (d < 0 && e > 0)) next[n++] = prev + (cur - prev) * (d / (d - e));
            if (e <= 0) next[n++] = cur;
            prev = cur;
            d = e;
        }
        points = next;
        count = n;
    };
    clip({1, 0, 0}, halfWidth);
    clip({-1, 0, 0}, halfWidth);
    clip({0, 0, 1}, halfDepth);
    clip({0, 0, -1}, halfDepth);
    float height = 0;
    for (int i = 0; i < count; ++i) height = std::max(height, points[i].y);
    return height;
}

struct Island {
    Vec3 lo{999, 999, 999}, hi{-999, -999, -999};
    void add(Vec3 v) {
        lo = {std::min(v.x, lo.x), std::min(v.y, lo.y), std::min(v.z, lo.z)};
        hi = {std::max(v.x, hi.x), std::max(v.y, hi.y), std::max(v.z, hi.z)};
    }
    Module module(const Plan& plan, bool upper, bool splitFloor) const {
        const Vec3 size = hi - lo, mid = (lo + hi) * .5f;
        const float h = plan.height, w = plan.width, d = plan.nose + plan.rear;
        const float radial = std::abs(mid.x);
        const bool pin = std::max({size.x, size.y, size.z}) < .085f * d;
        if (upper) return pin && !splitFloor ? Fixtures : Top;
        // Never split a wheel, a link or a continuous shell into slices. Centreline
        // wheels on the three-wheelers come up on the same lift as the chassis.
        if (radial > w * .39f && (lo.y < .65f || mid.y < .31f * h))
            return mid.x > 0 ? LeftDrive : RightDrive;
        // Keep low detached aprons with their mounting and the rear axle with
        // the rear frame. Neither should float on the working floor by itself.
        if (mid.z < -.62f * plan.nose && size.z < .46f * plan.nose && mid.y < .46f * h) return Nose;
        if (mid.z > .53f * plan.rear && size.z < .39f * plan.rear && mid.y < .46f * h) return Rear;
        if (lo.y < .9f || (mid.y < .43f * h && (size.z > d * .48f || size.x > w * .9f))) return Frame;
        if (splitFloor) {
            // Fit attached trim on the same carrier. In particular a tiny
            // fastener must not drop from the roof after the beam has left.
            if (radial > w * .51f && mid.y < .85f * h)
                return mid.x > 0 ? LeftDrive : RightDrive;
            if (lo.y >= .48f * h && (mid.y > .48f * h || pin)) return Cabin;
            if (mid.z < -.36f * plan.nose) return Nose;
            if (mid.z > .29f * plan.rear) return Rear;
            return Frame;
        }
        if (pin && mid.y > .43f * h) return Fixtures;
        if (mid.y > .73f * h) return Top;
        if (radial > w * .51f) return mid.x > 0 ? LeftCover : RightCover;
        if (mid.y > .48f * h) return Cabin;
        if (mid.z < -.36f * plan.nose) return Nose;
        if (mid.z > .29f * plan.rear) return Rear;
        return Frame;
    }
};
Vec3 corner(const formats::MeshPart& m, std::size_t k) {
    const auto* v = m.tris[k].pos;
    return {v[0], v[1], v[2]};
}

// A common position connects the runs on the two sides of a normal or UV seam.
// Work in triangles, so even faceted and textured panels stay rigid.
using Groups = std::array<std::vector<std::array<Module, 2>>, 3>;
void islands(const Plan& plan, const Mesh& mesh, std::vector<std::array<Module, 2>>& modules) {
    const auto& m = *mesh.part;
    const auto count = m.tris.size() / 3;
    std::vector<std::size_t> group(count);
    auto root = [&](std::size_t n) {
        while (group[n] != n) {
            group[n] = group[group[n]];
            n = group[n];
        }
        return n;
    };
    std::unordered_map<std::uint64_t, std::size_t> shared;
    shared.reserve(count);
    auto q = [](float x) { return std::uint64_t(std::lround(128 * x)) & 0x1FFFFF; };
    for (std::size_t t = 0; t < count; ++t) {
        group[t] = t;
        for (auto k = 3 * t; k < 3 * t + 3; ++k) {
            const auto v = corner(m, k);
            const auto [it, added] = shared.try_emplace(q(v.x) | (q(v.y) << 21) | (q(v.z) << 42), t);
            if (!added) group[root(t)] = root(it->second);
        }
    }
    std::vector<Island> bounds(count);
    modules.resize(count);
    for (std::size_t t = 0; t < count; ++t) {
        group[t] = root(t);
        for (auto k = 3 * t; k < 3 * t + 3; ++k) bounds[group[t]].add(corner(m, k));
    }
    for (std::size_t t = 0; t < count; ++t) {
        const auto& island = bounds[group[t]];
        modules[t] = {island.module(plan, mesh.upper, false), island.module(plan, mesh.upper, true)};
    }
}
}  // namespace

Vec3 apronTurn(float x, float z, float halfWidth) {
    // At 1.25x the harvester overhangs its cell on both sides. Ease out to
    // the apron, blend between the west and south faces as it turns, then
    // return to the simulated centre beyond the end of the three-tile wall.
    if (halfWidth <= 16) return {};
    const float west = -x, south = z;
    const float outer = std::max(west, south), inner = std::min(west, south);
    const float ramp = smooth((outer - 7) / 31) * smooth((96 - outer) / 26) * smooth((inner + 91) / 37);
    const Vec3 direction{-smooth((west - south + 32) / 36), 0, smooth((south - west + 32) / 36)};
    return normalize(direction) * (ramp * std::min(10.1f, halfWidth - 14));
}

float Part::seat(float progress) const {
    return end > start ? smooth((progress - start) / (end - start)) : 0;
}
Vec3 Plan::travel(const Part& part, float k, float offset, bool heavy) const {
    const Vec3 shift = part.shift;
    const float gap = std::max(0.f, (heavy ? 25.27f : 11.31f) - width);
    const float headroom = splitFloor ? std::max(0.f, 13.04f - height) : 2.4f;
    float rise = heavy ? shift.y : std::min(headroom, shift.y);
    if (heavy && splitFloor && shift.y > 0) {
        // Keep both the highest detail and the hoist over the pickup point
        // below the lowest lintel, even with a tall, scaled vehicle.
        const float clearance = std::min(30.72f - height, 28.19f - crown);
        rise = std::min(rise, std::max(0.f, clearance));
    }
    // A repeat order can start with the vehicle further back on the lift.
    // Shorten the approach before easing so the part never crosses the rear wall.
    const float room = std::max(0.f, bayBack(heavy) + offset - rear);
    // The top waits inside the building while the bifold door opens.
    // On the wide carrier even the cab overhangs its support considerably.
    float back = shift.z;
    if (splitFloor && shift.y > 0) {
        if (heavy) back = std::max(back, offset + nose - 25.42f);
        // The small hangar has no deep lintel. Its two arms sweep the
        // front of the rail while lifting the wheels, so park the loaded
        // trolley further inside until the transfer to the chassis.
        else if (hoisted >= 0 && part.first == parts[hoisted].first && part.count == parts[hoisted].count)
            back = std::max(back, offset - 14.5f);
    }
    const Vec3 entry{std::clamp(shift.x, -gap, gap), rise, std::min(back, room)};
    if (!splitFloor) return entry * (1 - k);
    if (entry.y < 0 && (entry.x != 0 || entry.z != 0)) {
        // Lift each rack through its own opening before turning it into the
        // lane. Leave the final short traverse to the two clamps.
        const float slide = 1 - smooth((k - .49f) / .51f);
        const float up = smooth(k / .626f);
        return {entry.x * slide, entry.y * (1 - up), entry.z * slide};
    }
    if (entry.y > 0) {
        // The beam runs forward before paying out its cables.
        return {0, entry.y * (1 - smooth((k - .24f) / .76f)), entry.z * (1 - smooth(k / .56f))};
    }
    return entry * (1 - k);
}
int Plan::seated(float progress) const {
    int result = -1;
    for (int i = 0; i < Count; ++i)
        if (parts[i].count && progress >= parts[i].end) result = i;
    return result;
}

namespace {
Plan assemble(const std::array<Mesh, 3>& meshes, std::vector<std::uint32_t>& indices,
              bool splitFloor, Groups& islandsByMesh) {
    Plan out;
    out.splitFloor = splitFloor;
    std::size_t count = 0;
    for (const Mesh& mesh : meshes) {
        if (!mesh.part) continue;
        const auto n = mesh.part->tris.size();
        if (n % 3 || mesh.first + n > indices.size() || n + count > 900000) return {};
        count += n;
        for (std::size_t i = 0; i < n; ++i) {
            const Vec3 v = corner(*mesh.part, i);
            if (!(std::abs(v.x) < 128 && std::abs(v.y) < 128 && std::abs(v.z) < 128)) return {};
            out.width = std::max(out.width, std::abs(v.x));
            out.height = std::max(out.height, v.y);
            out.nose = std::max(out.nose, -v.z);
            out.rear = std::max(out.rear, v.z);
        }
    }
    if (out.width < 1 || out.height < 1 || out.nose + out.rear < 2) return {};
    // Installed order and entry paths. Running gear slides in from the two
    // service pits. The cowl and upper fittings descend from the overhead rail.
    const float h = out.height, gap = out.width > 18 ? 1.12f : std::min(out.width * .59f, 6.f);
    // Wide covers pass below the side beams while the chassis is still raised.
    const float coverRise = out.width > 18 ? 1.f : 2.f;
    const float drop = out.width > 18 ? 2.25f : std::min(std::max(0.f, 30.65f - h), std::clamp(.78f * h, 3.f, 14.8f));
    out.parts = {{
        {0, 0, {0, -.54f*h, 0},       .050f, .192f},
        {0, 0, {gap, -.48f*h, 0},     .144f, .284f},
        {0, 0, {-gap, -.48f*h, 0},    .211f, .351f},
        {0, 0, {0, 2, out.rear*.71f}, .307f, .425f},
        {0, 0, {0, -std::min(drop, 6.f), -3}, .365f, .487f},
        {0, 0, {gap, coverRise, 1},   .452f, .556f},
        {0, 0, {-gap, coverRise, 1},  .519f, .623f},
        {0, 0, {0, drop, 4},          .586f, .714f},
        {0, 0, {0, drop, 5},          .690f, .842f},
        {0, 0, {0, drop*.29f, 0},     .817f, .902f}
    }};
    if (splitFloor) {
        out.parts[Frame].start = .082f;
        out.parts[Frame].end = .211f;
        out.parts[LeftDrive].start = .213f;
        out.parts[LeftDrive].end = .377f;
        out.parts[RightDrive].start = .273f;
        out.parts[RightDrive].end = .442f;
        out.parts[Rear].start = .488f;
        out.parts[Rear].end = .591f;
        out.parts[Nose].start = .556f;
        out.parts[Nose].end = .661f;
        out.parts[Top].start = .662f;
        out.parts[Top].end = .844f;
        out.parts[Cabin].start = .662f;
        out.parts[Cabin].end = .844f;
    }
    std::array<std::vector<std::uint32_t>, Count> runs;
    using Scores = std::array<std::array<float, Plan::kSeams>, 2>;
    std::array<Scores, Count> best{};
    for (auto& row : best) for (auto& side : row) side.fill(-std::numeric_limits<float>::max());
    std::array<std::array<float, 2>, Count> mounting{};
    for (auto& side : mounting) side.fill(-std::numeric_limits<float>::max());
    float belly = std::numeric_limits<float>::max();
    std::array<float, Count> top{}, support{}, highest{};
    const bool separateTop = std::any_of(meshes.begin(), meshes.end(), [](const auto& m) {
        return m.part && m.upper && !m.part->tris.empty();
    });
    auto touch = [&](Module mod, Vec3 point, Vec3 b, Vec3 c) {
        // The vehicle faces out of the bay (-z in the vehicle, +z in the bay).
        const Vec3 p{-point.x, point.y, -point.z};
        const int side = p.x < 0 ? 0 : 1;
        if (splitFloor) {
            auto& profile = out.guards[mod][side];
            for (std::size_t j = 0; j < profile.size(); ++j)
                profile[j] = std::max(profile[j], std::abs(p.x) + Plan::slopes[j] * p.y);
        }
        // Grip high enough to meet a moving panel before it reaches its seat.
        const bool rack = splitFloor && (mod == LeftDrive || mod == RightDrive);
        const float purchase = rack ? std::abs(p.x) + 4.21f * p.y - std::abs(p.z) * .18f
                                    : std::abs(p.x) + 1.4f * std::min(p.y, h * .69f)
                                          - std::abs(p.z - out.nose * .12f) * .67f;
        if (purchase > mounting[mod][side]) {
            mounting[mod][side] = purchase;
            out.handles[mod][side] = p;
        }
        // Aim for the outside shoulder along each of seven cross-sections.
        const float x = .5f + ((p.z + .42f * out.rear) / (.42f * out.rear + .84f * out.nose)) * (Plan::kSeams - 1);
        for (int i = 0; i < Plan::kSeams; ++i) {
            const float distance = (x - (i + .5f)) * (out.nose + out.rear) * .095f;
            // Inside the high rail the arm approaches from over the wheel.
            // Choose an exposed upper edge rather than the outside face.
            const float outboard = splitFloor ? std::max(0.f, std::abs(p.x) - 18.45f) : 0;
            const float score = std::abs(p.x) + .64f * p.y - std::abs(distance) * 1.26f - 2.45f * outboard;
            if (score <= best[mod][side][i]) continue;
            best[mod][side][i] = score;
            // Follow an edge of this same triangle. Limit the travel towards
            // the interior so both the arc and the fingers remain exposed.
            auto edge = [&](Vec3 q) {
                Vec3 t{point.x - q.x, q.y - point.y, point.z - q.z};
                const float len = std::max(.0001f, length(t));
                const float h = std::clamp(out.width * .16f, .8f, 2.4f);
                const float inward = std::max(0.f, (side ? -t.x : t.x)) + std::max(0.f, -t.y);
                return t * std::min({1.f, h / len, .42f / (.001f + inward)});
            };
            const Vec3 v = edge(b), w = edge(c);
            const Vec3 step = std::abs(v.z) + .4f * length(v) > std::abs(w.z) + .4f * length(w) ? v : w;
            out.seams[mod].strokes[side][i] = {p, p + step};
        }
    };
    for (std::size_t i = 0; i < meshes.size(); ++i) {
        const auto& mesh = meshes[i];
        if (!mesh.part) continue;
        auto& groups = islandsByMesh[i];
        if (groups.empty()) islands(out, mesh, groups);
        for (std::size_t t = 0; t < groups.size(); ++t) {
            Module mod = groups[t][splitFloor];
            if (splitFloor && mod == Cabin && separateTop) mod = Frame;
            if (splitFloor && mod == Top && !separateTop) mod = Cabin;
            const auto pos = indices.begin() + mesh.first + t * 3;
            runs[mod].insert(runs[mod].end(), pos, pos + 3);
            const auto a = corner(*mesh.part, t * 3), b = corner(*mesh.part, t * 3 + 1), c = corner(*mesh.part, t * 3 + 2);
            highest[mod] = std::max({highest[mod], a.y, b.y, c.y});
            if (splitFloor && mod == Frame) {
                // Look up at the entire platen footprint. A rib beside
                // the centreline can hang below the central frame.
                const float scale = out.width > 18 ? 1.f : .51f;
                auto invert = [h](Vec3 v) { return Vec3{v.x, h - v.y, v.z}; };
                const float underside = padHeight(invert(a), invert(b), invert(c), 4.72f * scale, 6.16f * scale);
                if (underside > 0) belly = std::min(belly, h - underside);
            }
            if (mod == Cabin || mod == Top) {
                // The rubber shoe and the wider beam above it have different footprints.
                support[mod] = std::max({support[mod], padHeight(a, b, c, 2.54f, 1.68f),
                                         padHeight(a, b, c, 3.91f, 1.21f) - (splitFloor ? .415f : .43f)});
            }
            if (mod == Frame || mod == Cabin || mod == Top) {
                // Pick the contacts of the floor lift and the overhead beam
                // by intersecting the vertical through the centre with the mesh.
                const Vec3 v = b - a, w = c - a;
                const float det = v.x * w.z - w.x * v.z;
                if (std::abs(det) > 1.e-6f) {
                    const float u = (a.z * w.x - a.x * w.z) / det;
                    const float t0 = (a.x * v.z - a.z * v.x) / det;
                    if (u >= -.0001f && t0 >= -.0001f && u + t0 <= 1.0001f) {
                        const float height = a.y + v.y * u + w.y * t0;
                        if (mod == Frame) belly = std::min(belly, height);
                        else top[mod] = std::max(top[mod], height);
                    }
                }
            }
            touch(mod, a, b, c);
            touch(mod, b, c, a);
            touch(mod, c, a, b);
            touch(mod, (a + b + c) * (1.f / 3.f), a, b);
        }
    }
    out.belly = belly <= h ? belly : .15f * h;
    out.fender = std::max(highest[LeftDrive], highest[RightDrive]);
    indices.reserve(indices.size() + count);
    for (int m = 0; m < Count; ++m) {
        auto& p = out.parts[m];
        // The entire envelope must clear the floor at the start of the
        // stroke, including the raised deck and any low point below zero.
        if (splitFloor && m <= Nose) p.shift.y = -highest[m] - 4.77f;
        p.first = std::uint32_t(indices.size());
        p.count = std::uint32_t(runs[m].size());
        indices.insert(indices.end(), runs[m].begin(), runs[m].end());
        if (!m) continue;
        for (int s = 0; s < 2; ++s) for (int j = 0; j < Plan::kSeams; ++j) {
            if (best[m][s][j] > best[m - 1][s][j]) continue;
            best[m][s][j] = best[m - 1][s][j];
            out.seams[m].strokes[s][j] = out.seams[m - 1].strokes[s][j];
        }
    }
    for (int i : {Top, Cabin}) {
        // A two-piece roof can leave the centreline open. The shoe is
        // wide enough to lift it by both edges of the opening.
        const float contact = std::max(top[i], support[i]);
        if ((splitFloor ? contact : top[i]) < .34f * h) continue;
        out.crown = contact;
        out.hoisted = i;
        break;
    }
    return out;
}

}  // namespace

Plan partition(const std::array<Mesh, 3>& meshes, std::vector<std::uint32_t>& indices, bool splitFloor) {
    Groups groups;
    return assemble(meshes, indices, splitFloor, groups);
}

Layouts layouts(const std::array<Mesh, 3>& meshes, std::vector<std::uint32_t>& indices) {
    // Share connected-component analysis and all vertex/material storage.
    // The second layout costs only one extra index per triangle corner.
    Groups groups;
    return {assemble(meshes, indices, false, groups), assemble(meshes, indices, true, groups)};
}

void matchDelivery(Plan& full, Plan& distant) {
    if (!full.splitFloor || !distant.splitFloor || full.width <= 0 || distant.width <= 0) return;
    // The hoist, arms and platform have one pose. A simplified vehicle
    // can be slightly shorter overall yet taller where the pad meets it.
    full.width = distant.width = std::max(full.width, distant.width);
    full.height = distant.height = std::max(full.height, distant.height);
    full.nose = distant.nose = std::max(full.nose, distant.nose);
    full.rear = distant.rear = std::max(full.rear, distant.rear);
    full.crown = distant.crown = std::max(full.crown, distant.crown);
    full.fender = distant.fender = std::max(full.fender, distant.fender);
    full.belly = distant.belly = std::min(full.belly, distant.belly);
    for (int i = 0; i < Count; ++i) {
        auto& near = full.parts[i].shift;
        auto& far = distant.parts[i].shift;
        near.y = std::min(near.y, far.y);
        far = near;
        for (int s : {0, 1}) {
            auto& a = full.guards[i][s];
            auto& b = distant.guards[i][s];
            for (std::size_t j = 0; j < a.size(); ++j) a[j] = b[j] = std::max(a[j], b[j]);
        }
    }
}

Hoist hoist(const Plan* plan, float progress, float offset, float deck, bool heavy, bool sliding) {
    Hoist beam = heavy ? Hoist{} : Hoist{27.7f, 14.15f};
    // Include the pulley radius below the ceiling when parking the shoe.
    if (heavy && (plan ? plan->splitFloor : sliding)) beam.height = 29.79f;
    if (!plan || plan->hoisted < 0) return beam;
    const auto& panel = plan->parts[plan->hoisted];
    const Vec3 v = plan->travel(panel, panel.seat(progress), offset, heavy);
    const float lower = plan->splitFloor ? 1.f : smooth((progress - panel.start + .063f) / .063f);
    const float raise = smooth((progress - panel.end - .008f) / .067f);
    const float grip = lower * (1 - raise);
    beam.depth += (offset - v.z - beam.depth) * grip;
    beam.height += (deck + plan->crown + v.y - beam.height) * grip;
    return beam;
}

std::optional<float> staging(const Plan& plan, float space, bool heavy) {
    // Measured clearances of the two workshops, checked on the exported mesh.
    const float back = bayBack(heavy);
    const float target = heavy ? (plan.width > 18 ? 12.5f : 17.7f) : 31.7f;
    const float offset = std::min(target, space - plan.nose);
    if (offset < std::min(0.f, plan.rear - back)) return std::nullopt;
    return offset;
}

std::optional<Mat4> wellView(const Mat4& camera, float eyeY, float rim) {
    // Clip z = a*w + b. Replacing b by b*(eyeY-y)/(eyeY-rim)
    // gives exactly the depth of the point where this ray meets the rim.
    // Retain 6% of the original depth to keep surfaces ordered inside the
    // well. At 4 px down this leaves room above the guide lights at .317.
    // x, y, w and the model's actual world position are unchanged.
    const Vec3 w{camera.at(3, 0), camera.at(3, 1), camera.at(3, 2)};
    const Vec3 z{camera.at(2, 0), camera.at(2, 1), camera.at(2, 2)};
    if (eyeY <= rim + 1.f) return std::nullopt;
    if (dot(w, w) == 0.f && camera.at(3, 3) == 1.f) {
        // Enhanced sprites use a north-facing orthographic camera. Keep
        // screen Y fixed while moving along a parallel ray to the rim.
        const float dz = camera.at(1, 2);
        if (std::abs(dz) < 1e-7f || camera.at(0, 1) != 0 || camera.at(0, 2) != 0) return std::nullopt;
        const float slope = z.y - z.z * camera.at(1, 1) / dz;
        if (slope >= 0) return std::nullopt;
        Mat4 view = camera;
        view.at(2, 1) -= .94f * slope;
        view.at(2, 3) += .94f * slope * rim;
        return view;
    }
    if (dot(w, w) < .99f) return std::nullopt;
    const float b = camera.at(2, 3) - dot(z, w) / dot(w, w) * camera.at(3, 3);
    if (b >= 0.f) return std::nullopt;
    const float k = -.94f * b / (eyeY - rim);
    Mat4 view = camera;
    view.at(2, 1) += k;
    view.at(2, 3) -= k * rim;
    return view;
}

Shutters shutters(const Line& line, const Plan* plan, bool heavy) {
    // All poses depend on the displayed order, including a cancelled order
    // running in reverse. A waiting vehicle keeps the extension deployed.
    const float p = plan ? line.progress : 0;
    Shutters pose;
    const float extended = std::max(smooth(line.open), smooth(p / .071f));
    pose.retract = heavy ? 0 : 1 - extended;
    // The top of the lift must be below the floor before it can close again.
    pose.floor = smooth((p - .012f) / .052f) * (1 - smooth((p - .726f) / .101f));
    pose.racks = smooth((p - .065f) / .045f) * (1 - smooth((p - .664f) / .061f));
    return pose;
}

Mat4 Shutters::plate(Vec3 outward, bool heavy, bool outer) const {
    // A leaf slides under the side hatch before both lower into the well.
    // Tip the inner edge down first, then level the pair below the guide
    // lights. The whole opening stays clear until the last lower part seats.
    const float half = heavy ? 10.77f : 5.51f;
    const float edge = heavy ? 24.36f : 11.28f;
    const float height = heavy ? .87f : .71f;
    const Vec3 up{0, 1, 0};
    const Vec3 slide = outer ? Vec3{} : outward * (half * smooth((floor - .19f) / .81f))
                                     - up * (.178f * smooth(floor / .19f));
    const float s = (.49f / (edge - half)) * 4 * racks * (1 - racks);
    const float c = std::sqrt(1 - s * s);
    auto turn = [&](Vec3 v) {
        const float u = dot(outward, v);
        return v + outward * ((c - 1) * u - s * v.y) + up * (s * u + (c - 1) * v.y);
    };
    const Vec3 hinge = outward * edge + up * height;
    const Vec3 t = turn(slide - hinge) + hinge - up * ((height - .12f) * racks);
    const Vec3 x = turn({1, 0, 0}), y = turn({0, 1, 0}), z = turn({0, 0, 1});
    return Mat4{{x.x, x.y, x.z, 0, y.x, y.y, y.z, 0, z.x, z.y, z.z, 0, t.x, t.y, t.z, 1}};
}

Lift platform(const Plan* plan, float progress, float deck, bool heavy) {
    const float floor = heavy ? .87f : .76f;
    if (!plan || !plan->parts[Frame].count) return {0, floor};
    const Part& base = plan->parts[Frame];
    const float k = base.seat(progress);
    const float stroke = heavy ? (plan->width > 18 ? 1.12f : 2.72f) : 1.43f;
    const float landing = plan->splitFloor ? smooth((progress - .355f) / .1f)
                                            : smooth((progress - .38f) / .16f);
    const float raise = stroke * k * (1 - landing);
    // On the split deck two raised bronze skids top the modelled platen.
    const float contact = deck + raise + plan->belly + base.shift.y * (1 - k)
                        + (plan->splitFloor ? -.032f : .062f);
    if (plan->splitFloor) {
        // Keep the platen out of the sliding leaves, then follow the
        // underside of the actual body until the running gear is down.
        const float reach = 1 - smooth((progress - .455f) / .062f);
        const float span = heavy && plan->width <= 18 ? .5f : 1.f;
        return {raise, .12f + std::max(0.f, contact - .12f) * reach, span};
    }
    const float retract = smooth((progress - .54f) / .125f);
    return {raise, floor + std::max(0.f, contact - floor) * (1 - retract) * k};
}

namespace {
Mat4 frame(Vec3 pos, Vec3 y) {
    // All tool links point up at bind time. Keep their pin axes close to the
    // direction of the door so that the bearing faces stay readable.
    y = normalize(y);
    const Vec3 x = normalize(cross(y, {0, 0, 1}));
    const Vec3 z = cross(x, y);
    return {{x.x, x.y, x.z, 0, y.x, y.y, y.z, 0, z.x, z.y, z.z, 0, pos.x, pos.y, pos.z, 1}};
}
Vec3 mix(Vec3 a, Vec3 b, float t) { return a + (b - a) * t; }
}  // namespace

Mat4 Arm::base() const { return frame(shoulder, {0, 1, 0}); }
Mat4 Arm::upper() const { return frame(shoulder, elbow - shoulder); }
Mat4 Arm::forearm() const { return frame(elbow, wrist - elbow); }
Mat4 Arm::tool(float spread) const {
    Mat4 m = frame(wrist, tip - wrist);
    for (int i = 0; i < 3; ++i) m.at(i, 3) += m.at(i, 0) * spread * grip * scale;
    return m;
}

Arm pose(const Line& line, const Plan* plan, int side, float offset, float deck, bool heavy, bool sliding) {
    Arm arm;
    const float h = heavy ? 1.f : .55f;
    const bool highRail = heavy && (plan ? plan->splitFloor : sliding);
    arm.scale = h;
    const float sign = side ? 1.f : -1.f;
    const float p = line.progress;
    // The machines alternate. Even a very slow order gets multiple passes
    // along the same panel, with no tool movement paid for by a stalled queue.
    const float t = line.clock * .68f + p * 3.91f + .47f * side;
    const int cycle = int(t);
    const float phase = t - cycle;
    const float swing = smooth(phase / .36f);
    const float lift = 4 * swing * (1 - swing);
    const float leave = smooth((p - .873f) / .097f);
    const float reach = plan ? smooth((p - .032f - side * .026f) / .161f) * (1 - leave)
                              * smooth((line.open - .32f) / .6f) : 0;
    const float width = highRail ? 19.8f : heavy ? 25.72f : 11.84f;
    const Vec3 park = highRail ? Vec3{sign * 18.42f, 16.9f, 20.86f}
                               : Vec3{sign * (width + 1.94f * h), 5.86f * h, heavy ? 21.f : 23.f};
    Vec3 point = park;
    const int seated = plan ? plan->seated(p) : -1;
    float closing = 1, clamped = 0, tack = 0;
    if (plan && reach > 0) {
        // Contact positions were sampled on the original textured triangles.
        // Move to the next outer surface only after the module has seated.
        int station = std::max(0, seated);
        while (station < Count - 1 && !plan->parts[station].count) ++station;
        int previous = station - 1;
        while (previous >= 0 && !plan->parts[previous].count) --previous;
        const float meet = smooth((p - plan->parts[station].end) / .031f);
        closing = previous < 0 ? 1 : meet;
        auto aim = [&](int pass) {
            static const int sweep[] = {4, 2, 5, 3, 1, 4, 6, 3, 5};
            const int j = sweep[(pass + 4 * side + 9) % 9];
            const float drift = pass < cycle ? 1 : smooth((phase - .38f) / .52f);
            auto along = [&](int i) {
                const auto& edge = plan->seams[i].strokes[side][j];
                return mix(edge.from, edge.to, drift);
            };
            return previous < 0 ? along(station) : mix(along(previous), along(station), closing);
        };
        point = mix(aim(cycle - 1), aim(cycle), swing);
        // The carriage on the incoming side guides the panel in. This is the
        // same path and easing used for the rigid draw, also on cancellation.
        // Both machines guide a wide upper section as it descends. Neither
        // should be finishing the previous seam beneath the new panel.
        constexpr int work[2][4] = {{LeftDrive, LeftCover, Cabin, Top}, {RightDrive, RightCover, Cabin, Top}};
        for (const int m : work[side]) {
            const auto& part = plan->parts[m];
            const Vec3 handle = plan->handles[m][side];
            if (!part.count || std::abs(handle.x) < .1f) continue;
            if (plan->splitFloor && !heavy && m == plan->hoisted && std::abs(handle.x) < 3.3f) continue;
            const float t0 = (p - part.start) / (part.end - part.start);
            constexpr float lead = .37f;
            if (t0 < -lead || t0 > 1.4f) continue;
            const Vec3 shift = plan->travel(part, part.seat(p), offset, heavy);
            Vec3 grasp = handle + Vec3{-shift.x, shift.y, -shift.z};
            float approach = smooth((grasp.y - .15f) / (h * 2.2f)) * smooth((t0 + lead) / .44f);
            if (plan->splitFloor && !heavy && m == plan->hoisted) {
                // Leave the transfer to the trolley. The short arms can
                // steady the cab once it has come down past the lintel.
                approach *= smooth((part.seat(p) - .42f) / .5f);
            }
            if (plan->splitFloor && (m == LeftDrive || m == RightDrive)) {
                // Move over the rack before it rises. Waiting for the handle
                // to clear the floor made the arm cross the whole bay at once.
                approach = smooth((t0 + .22f) / .57f);
                grasp.y = std::max(grasp.y, 1.13f * h);
            }
            const float grip = approach * (1 - smooth((t0 - 1.14f) / .26f));
            if (grip > .999f && t0 >= 1)
                tack = smooth((t0 - 1) * 31) * (1 - smooth((t0 - 1.075f) * 16));
            point = mix(point, grasp, grip);
            arm.carrying = std::max(arm.carrying, grip);
        }
        if (plan->splitFloor && !heavy && sign * point.x < 4.12f) {
            point.x = sign * 4.12f;
            closing = 0;
            tack = 0;
        }
        if (plan->splitFloor && heavy) {
            // Approach from outside the chassis, even before a rack has
            // come up out of its pit. Wide wheels have a separate path over
            // the tread, so keep the upper and side profiles out of that path.
            float edge = 0;
            const int limit = plan->width > 18.f ? Frame + 1 : Count;
            for (int m = 0; m < limit; ++m) {
                const Part& part = plan->parts[m];
                if (!part.count || (p < part.start && m != plan->hoisted)) continue;
                const auto& bounds = plan->guards[m][side];
                if (bounds[0] <= 0) continue;
                const auto v = plan->travel(part, part.seat(p), offset, heavy);
                float margin = bounds[0];
                for (std::size_t j = 1; j < bounds.size(); ++j)
                    margin = std::min(margin, bounds[j] - Plan::slopes[j] * (point.y - v.y));
                edge = std::max(edge, margin - sign * v.x);
            }
            const float avoid = std::max(0.f, edge + .19f - sign * point.x);
            if (avoid > .63f) closing = tack = 0;
            point.x += sign * avoid;
        }
        if (plan->splitFloor && (!heavy || plan->width > 18.f)) {
            // Clear the upper edge of a wide wheel when crossing to an
            // inboard seam. Keep the outside of the wheel accessible.
            const auto& drive = plan->parts[side ? RightDrive : LeftDrive];
            const float top = plan->fender + plan->travel(drive, drive.seat(p), offset, heavy).y;
            const float clearance = smooth((plan->width + .36f - sign * point.x) / (heavy ? 3.78f : 1.18f));
            const float extra = std::max(0.f, top + .19f - point.y) * clearance;
            if (extra > .39f) closing = tack = 0;
            point.y += extra;
        }
        if (highRail && sign * point.x > 19.46f) {
            point.x = sign * 19.46f;
            closing = tack = 0;
        }
        point.y += deck;
        point.z += offset;
        arm.contact = point;
        const float spark = smooth((phase - .38f) * 17) * (1 - smooth((phase - .82f) * 11));
        clamped = seated >= 0 ? spark * closing * reach : 0;
        if (line.welding && reach > .999f)
            arm.arc = closing > .999f && arm.carrying < .001f ? clamped : tack;
    }
    const float open = reach * (1 - clamped) * (1 - arm.carrying);
    arm.grip = .09f + open * (.37f + .26f * lift);
    // Aim down and in from the rail. Reaching back out from inside a
    // wide wheel puts the wrist through the cover as the jaws close.
    const float angle = plan && plan->splitFloor && !heavy && plan->width > 9.f ? -.55f : -.73f;
    const float retreat = (2.91f * lift + 5.2f * closing * (1 - closing) + 2.4f * arm.carrying)
                        * (1 - arm.carrying);
    const float radial = std::clamp((sign * point.x - width) / ((5.3f + (highRail ? retreat : 0)) * h), angle, 0.f);
    const float down = std::sqrt(1 - radial * radial);
    const Vec3 tool = normalize(mix({0, -1, 0}, {sign * radial, -.94f * down, .34f * down}, reach));
    // The torch terminates a fraction above the metal. Between welds the wrist
    // lifts the jaws clear and travels along the rack rather than dragging them.
    // Lift clear when transferring between a weld and a moving grip, too.
    const Vec3 approach = point - tool * (.39f + h * retreat);
    arm.tip = mix(park, approach, reach);
    arm.wrist = arm.tip - tool * (4.92f * h);
    if (highRail && arm.wrist.y > 30.17f) {
        // The elbow can no longer lift away from a high seam. Withdraw
        // sideways as the wrist hits the ceiling, clear of the roof lamps.
        const float excess = arm.wrist.y - 30.17f;
        const float out = std::clamp(10.24f - sign * arm.wrist.x, 0.f, .84f * excess);
        const Vec3 correction{sign * out, -excess, 0};
        arm.tip = arm.tip + correction;
        arm.wrist = arm.wrist + correction;
        arm.arc = 0;
    }
    const float rail = highRail ? std::clamp(arm.wrist.z - 1.73f, 6.56f, 23.13f)
                                : std::clamp(arm.wrist.z - h * 2.6f, heavy ? 10.36f : 19.7f, heavy ? 26.19f : 35.1f);
    const float slide = smooth((rail - 15) / 8);
    // Keep the 2.08 px carriage bearing in its wall slot, outside the
    // wheel and cover approach. Use the same rail limit for the full cycle.
    float mount = width + (2.31f - 3.89f * reach) * h;
    if (plan) {
        const auto& drive = plan->parts[side ? RightDrive : LeftDrive];
        const float reachX = std::abs(plan->travel(drive, 0, offset, heavy).x);
        mount = std::max(mount, plan->width + reachX + 2.15f * h);
    }
    // The enclosed heavy hall has an overhead rail above the wheel rack.
    // A lateral carriage on the older guide would run through the wall.
    arm.shoulder = highRail ? Vec3{sign * 21.76f, 19.47f, rail}
                            : Vec3{sign * mount, (heavy ? 11.38f : 7.37f) + .21f * slide, rail};
    const float a = 10.36f * h, b = 9.83f * h;
    // Two rigid links. For an unusually large vehicle, stop just short and
    // suppress the arc instead of stretching a link through the bodywork.
    const Vec3 diff = arm.wrist - arm.shoulder;
    const Vec3 n = normalize(diff);
    const float d = std::clamp(length(diff), a - b + .02f, a + b - .03f);
    if (std::abs(length(diff) - d) > .001f) {
        arm.wrist = arm.shoulder + n * d;
        arm.tip = arm.wrist + tool * (h * 4.92f);
        arm.arc = 0;
    }
    const float x = .5f * (d + (a * a - b * b) / d);
    // On the return stroke fold the elbow beneath the curved eaves.
    // The hoist is clear of the arms by this point.
    const float fold = !heavy && sliding ? smooth((p - .85f) / .05f) * smooth((arm.wrist.y - 7) / 1.5f)
                                               * reach * (1 - reach) * 4 : 0.f;
    const Vec3 bend = highRail ? Vec3{-sign * .28f, .29f, -1}
                               : Vec3{sign * (.17f - .29f * fold), 1 - .41f * fold, -.77f};
    const Vec3 up = normalize(bend - n * dot(bend, n));
    arm.elbow = arm.shoulder + n * x + up * std::sqrt(std::max(0.f, a * a - x * x));
    return arm;
}

}  // namespace d2k::render3d::factory
