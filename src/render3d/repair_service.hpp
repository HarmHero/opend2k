#pragma once
// Render-only service machines on the Reimagined repair pad. All distances in
// pad-local pixels. The simulation owns the unit, its movement and its health.
#include "render3d/math3d.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <span>

namespace d2k::formats { struct MeshPart; }

namespace d2k::render3d::repair {

struct Visit {
    int index = -1;
    std::uint32_t born = 0;
    int health = 0, maximum = 0;
};
struct Cycle {
    float travel = 0, clock = 0, lift = 0;
    bool working = false;
    void update(Visit car, std::uint32_t tick, float dt);

private:
    Visit last;
    std::uint32_t seen = 0;
    float elapsed = 0, stall = 0, secondsPerTick = 0;
    bool finishing = false;
};

struct Rail {
    float extension, drop;
};
Rail rail(float obstruction);
struct Traffic {
    Vec3 centre;
    float radius;
    int index;
    Vec3 shift{};
};
void separate(std::span<Traffic> line);

struct Apron {
    Vec3 origin;
    float scale = 0;
};
using Points = std::array<Vec3, 3>;
struct Surface {
    // At upload time, keep only the actual exposed points for each direction.
    static constexpr int count = 16;
    std::array<Points, count> sides{};
    std::array<float, count> extent{};
    std::array<Vec3, count + 1> feet{};
    std::array<Vec3, 4 * 12> sole{};  // underside between the extremities
    float radius = 0;
    bool valid = false;
    void ride(Mat4& body, const Apron& pad, float deck) const;
    float retract(const Mat4& body, Vec3 fixture, float radius) const;
    Points targets(const Mat4& body, Vec3 base, float scale = 1) const;
};
float approach(Vec3 relative);
Surface sample(const formats::MeshPart& body, const formats::MeshPart* paint);

struct Mount {
    Vec3 base, tangent;
    float length = 0, scale = 1;
    std::array<Mat4, 4> inverse;
};
std::optional<Mount> mount(Vec3 base, Vec3 elbow, Vec3 wrist);

struct Pose {
    // One skin matrix per rigid node. The two fingers share the probe's pivot.
    std::array<Mat4, 6> transforms;
    Vec3 tip, contact, outward;
    float arc = 0;
};
Pose pose(const Mount& arm, const Cycle& cycle, const Points& targets, int side);

}  // namespace d2k::render3d::repair
