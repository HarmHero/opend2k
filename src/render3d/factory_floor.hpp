#pragma once
// The production bay is a drawing of an order. It never owns a unit or advances a queue.
// Distances here and in the matching factory GLBs are model pixels.
#include "render3d/math3d.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

namespace d2k::formats { struct MeshPart; }

namespace d2k::render3d::factory {

struct Order {
    int type = -1;
    float progress = 0;
    bool held = false;
    bool released = false;  // the actual vehicle has started leaving
    bool occupied = false;  // keep clear of traffic, including stopped wide vehicles
};
struct Line {
    int type = -1;
    float progress = 0;
    float open = 0;         // travel of the shutter
    float clock = 0;        // seconds at work, frozen while held or starved of credits
    bool welding = false, dismantling = false;
    void update(Order order, float dt, bool shuttered = false);

private:
    float still = 0, returnRate = 0, clearance = 0;
    bool fresh = true;
};

// Light the visible assembly station. A new
// order can be paying while the last vehicle still occupies the lift.
struct WorkLight {
    float depth = 0, power = 0;
    void update(std::optional<float> position, bool dim, float dt);

private:
    bool fresh = true;
};

// A pair of rigid leaves with a fixed pin, a floating knuckle and a guided edge.
// Pass their two bind pivots and the unit direction of the closing track.
struct Shutter { Mat4 first, second; };
Shutter fold(Vec3 fixed, Vec3 folded, Vec3 track, float travel);

// A model staged further down the lane than its spawn point. Its lead falls to zero
// during LeavingBuilding and never makes the moving vehicle slide backwards.
float lead(float offset, float distance, float laneLength);

// Corner clearance for a vehicle wider than a cell on the south-west exit.
Vec3 apronTurn(float x, float z, float halfWidth);

// An assembly is an alternative index order over the existing textured vehicle vertices.
// All seated modules share one draw. Each travelling module needs just a rigid transform.
enum Module { Frame, LeftDrive, RightDrive, Rear, Nose, LeftCover, RightCover, Cabin, Top, Fixtures, Count };
struct Mesh {
    const formats::MeshPart* part = nullptr;
    std::uint32_t first = 0;
    bool upper = false;
};
struct Part {
    std::uint32_t first = 0, count = 0;
    Vec3 shift;           // approach in the vehicle's local frame
    float start = 0, end = 0;
    float seat(float progress) const;
};
struct Plan {
    static constexpr int kSeams = 7;
    // Contact points on the exposed surface on either side at each stage. In
    // the bay frame (facing the camera, right/up/out), relative to vehicle origin.
    struct Stroke { Vec3 from, to; };
    struct Seams { std::array<Stroke, kSeams> strokes[2]{}; };
    std::array<Seams, Count> seams{};
    std::array<Part, Count> parts{};
    std::array<std::array<Vec3, 2>, Count> handles{}; // grasp points for individual panels
    // Outward extents along the side and three slopes over its shoulder.
    // Used to clear the installed pieces on the way to a recessed seam.
    static constexpr std::array slopes = {0.f, .5f, 1.15f, 3.f};
    using Edge = std::array<float, slopes.size()>;
    std::array<std::array<Edge, 2>, Count> guards{};
    float width = 0, height = 0, nose = 0, rear = 0;
    float belly = 0;  // underside of the frame directly over the lift
    float crown = 0;
    float fender = 0;  // top of the installed running gear
    bool splitFloor = false;
    int hoisted = -1;  // upper panel touching the overhead lifting beam
    int seated(float progress) const;
    Vec3 travel(const Part& part, float seat, float offset, bool heavy) const;
};
Plan partition(const std::array<Mesh, 3>& meshes, std::vector<std::uint32_t>& indices,
               bool splitFloor = false);

// Models load on demand. A vehicle already on the map can later be built
// in both a legacy factory and an upgraded one, even in the same frame.
struct Layouts {
    Plan solid, split;
    const Plan& forFloor(bool sliding) const { return sliding ? split : solid; }
};
Layouts layouts(const std::array<Mesh, 3>& meshes, std::vector<std::uint32_t>& indices);
// Share one delivery path across vehicle detail levels. Their indices and
// welded seams remain specific to each mesh.
void matchDelivery(Plan& full, Plan& distant);

// The maximum visible offset along the lane that leaves the next vehicle
// clear of the previous one. There is also headroom behind the spawn point.
std::optional<float> staging(const Plan& plan, float space, bool heavy);

// Parked fraction of the apron and open fractions of both sets of doors.
struct Shutters {
    float retract = 0, floor = 0, racks = 0;
    // Rigid movement of a floor plate relative to its end of the apron.
    Mat4 plate(Vec3 outward, bool heavy, bool outer) const;
};
Shutters shutters(const Line& line, const Plan* plan, bool heavy);

// Below an open floor preserve the perspective of the parts, but reserve a
// thin range of depth between the well bed and its rim for the subfloor pass.
std::optional<Mat4> wellView(const Mat4& camera, float eyeY, float rim);

struct Lift {
    float raise = 0; // additional height of the vehicle
    float top = 0;   // height of the platen relative to the factory floor
    float span = 1;  // folded support wings for a narrow chassis
};
Lift platform(const Plan* plan, float progress, float deck, bool heavy);

struct Hoist {
    float depth = 12.1f, height = 33.14f;
};
Hoist hoist(const Plan* plan, float progress, float offset, float deck, bool heavy = true, bool sliding = false);

// Relative to the spawn point, +X along the lintel to the right, +Y up, +Z out.
struct Arm {
    Vec3 shoulder, elbow, wrist, tip, contact;
    float grip = 0, arc = 0, scale = 1, carrying = 0;
    Mat4 base() const;
    Mat4 upper() const;
    Mat4 forearm() const;
    Mat4 tool(float spread = 0) const;
};
Arm pose(const Line& line, const Plan* plan, int side, float offset, float deck, bool heavy,
         bool sliding = false);

struct Weld {
    Vec3 point, tip, outward;
    float intensity = 0, scale = 1, ground = 0;
    std::uint32_t key = 0;
    float time = 0, dt = 0;
    bool lamp = false;
};

}  // namespace d2k::render3d::factory
