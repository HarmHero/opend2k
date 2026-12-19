// Production in the 3D workshop. These run without a renderer or a game installation.
#include "render3d/factory_floor.hpp"
#include "render3d/repair_service.hpp"
#include "render/machinery_sheet.hpp"
#include "render/effect_anchors.hpp"

#include "formats/model3d.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>

namespace {
int errors = 0;
#define CHECK(q) do { if (!(q)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #q); ++errors; } } while (false)
using namespace d2k::render3d;
using namespace d2k::render3d::factory;

// Nine cells for each workshop, one per vehicle. No part or shadow
// may cross into the next tile, including when a partial row is used.
void sheetLayout() {
    d2k::render::MachinerySheet sheet;
    CHECK(!sheet.layout(0, 0, 1, 1024));
    CHECK(!sheet.layout(1, 1, 0, 1024));
    CHECK(!sheet.layout(9000, 0, 1, 512));
    // At high zoom a single vehicle next to a factory must not cost us
    // half the linear resolution. Use the spare strips on both edges.
    CHECK(sheet.layout(1, 7, 7, 2048));
    CHECK(sheet.grid == 4 && sheet.pitch == 512);
    CHECK(sheet.layout(4, 12, 7, 2048));
    CHECK(sheet.grid == 7 && sheet.pitch >= 290);
    // At 512px an army can exhaust the sheet. Keep the workshop and
    // its guest in one depth buffer, then fill cells out from the camera.
    sheet.slots[970].cells = 3;
    sheet.slots[970].x = 1000;
    sheet.slots[971].host = 970;
    for (int i = 0; i < 310; ++i) sheet.slots[i].x = float(i);
    CHECK(sheet.arrange(.85f, 1024, 0, 0));
    CHECK(sheet.grid == 16 && sheet.pitch == 64);
    CHECK(sheet.slots.size() == 249);
    CHECK(sheet.find(0, 246) && !sheet.find(0, 247));
    CHECK(sheet.arrange(.35f, 512, 0, 0));
    CHECK(sheet.grid == 16 && sheet.pitch == 32);
    CHECK(sheet.slots.size() == 249);
    CHECK(sheet.slots.at(970).tile == 0);
    CHECK(sheet.slots.at(971).host == 970);
    CHECK(sheet.find(0, 246) && !sheet.find(0, 247));
    sheet.slots.clear();
    for (int i = 0; i < 26; ++i) {
        sheet.slots[i].cells = 3;
        sheet.slots[i].x = float(i);
        sheet.slots[100 + i].host = i;
    }
    CHECK(sheet.arrange(.5f, 512, 25, 0));
    CHECK(sheet.slots.size() == 50);
    CHECK(!sheet.find(0, 0) && !sheet.find(0, 100));
    CHECK(sheet.find(0, 25) && sheet.find(0, 125));
    sheet.slots.clear();
    // At handoff the prop and the real vehicle share one ground origin,
    // even when the map sprites have different drawing hotspots.
    d2k::render::MachinerySheet::Slot pad, car;
    // A Raider can cloak one tick after its build completes. Blend it
    // above the floor while it shares the workshop depth buffer, then
    // fade the complete silhouette once it has its own tile.
    car.alpha = .5f;
    CHECK(car.meshAlpha() == 1 && car.tileAlpha() == .5f);
    car.host = 972;
    CHECK(car.meshAlpha() == .5f && car.tileAlpha() == 1);
    car.host = -1;
    pad.ground = 1744;
    pad.y = pad.ground + 3.5f;
    car.ground = 1744;
    car.y = car.ground + 5;
    sheet.align(car, pad, 0);
    CHECK(car.y == pad.y);
    car.ground += 1;
    car.y = car.ground + 5;
    sheet.align(car, pad, 1);
    CHECK(std::abs(sheet.project(car, 1744) - pad.y) < .001f);
    car.ground += 16;
    car.y = car.ground + 5;
    sheet.align(car, pad, 17);
    CHECK(car.y == car.ground + 5);
    for (int buildings : {0, 1, 2, 4, 17}) for (int units : {0, 1, 6, 25, 100}) {
        if (units + buildings == 0) continue;
        const bool ok = sheet.layout(buildings, units, 2.5f, 1024);
        CHECK(ok);
        if (!ok) continue;
        CHECK(sheet.edge <= 1024 && sheet.edge == sheet.pitch * sheet.grid && sheet.pitch >= 32);
        std::vector<bool> occupied(sheet.grid * sheet.grid);
        for (int i = 0; i < units + buildings; ++i) {
            const int tile = sheet.firstCell(i), size = i < buildings ? 3 : 1;
            const auto body = sheet.source(tile, false);
            const auto shadow = sheet.source(tile, true);
            CHECK(shadow.x == body.x + sheet.edge && shadow.y == body.y);
            CHECK(body.x + size * sheet.pitch <= sheet.edge && body.y + size * sheet.pitch <= sheet.edge);
            for (int row = 0; row < size; ++row) for (int col = 0; col < size; ++col) {
                const int id = tile + row * sheet.grid + col;
                CHECK(!occupied.at(id));
                occupied.at(id) = true;
            }
        }
    }
}

void projectedMuzzles() {
    using namespace d2k::render;
    EffectAnchor muzzle{109, 266, 10, 1, .6f, -.5f, .3f};
    float x = 110, y = 266, z = 10, angle = 0;
    CHECK(followProjectedFlash(x, y, z, angle, muzzle, 5));
    CHECK(std::abs(x - 112) < .001f && std::abs(y - 262) < .001f && z == 10);
    CHECK(std::abs(angle - std::atan2(-.8f, .6f)) < .001f);
    muzzle.x += 32;
    CHECK(!followProjectedFlash(x, y, z, angle, muzzle, 5));
    muzzle = {110, 266, 10, 1, 0, .7f, .7f};
    CHECK(!followProjectedFlash(x, y, z, angle, muzzle, 5));
    CHECK(std::abs(x - 112) < .001f && std::abs(y - 262) < .001f);
}

void orders() {
    Line bay;
    for (int i = 0; i <= 360; ++i) bay.update({8, i / 600.f}, 1.f / 60);
    CHECK(bay.type == 8 && bay.open > .99f && bay.welding);
    const float progress = bay.progress, clock = bay.clock;
    for (int i = 0; i < 80; ++i) bay.update({8, progress, true}, 1.f / 60);
    CHECK(bay.progress == progress && !bay.welding && bay.clock == clock);
    for (int i = 0; i < 80; ++i) bay.update({8, progress}, 1.f / 60);
    CHECK(bay.progress == progress && !bay.welding);
    bay.update({8, .61f}, 1.f / 60);
    CHECK(bay.progress > progress && bay.welding);
    bay.update({}, 1.f / 60);
    CHECK(bay.dismantling && !bay.welding && bay.type == 8 && bay.progress > .55f);
    const float left = bay.progress;
    for (int i = 0; i < 60; ++i) bay.update({}, 0);
    CHECK(bay.progress == left);
    for (int i = 0; i < 180; ++i) {
        const float was = bay.progress;
        bay.update({}, 1.f / 60);
        CHECK(bay.progress <= was && bay.progress >= 0);
    }
    CHECK(bay.type < 0 && !bay.dismantling && bay.open == 0);

    // Finished, but the exit is blocked. The order can still be cancelled.
    bay.update({8, 1}, 0);
    bay.update({8, 1}, .1f);
    CHECK(!bay.welding && bay.progress == 1);
    bay.update({}, .01f);
    CHECK(bay.dismantling && bay.progress > .98f);
    for (int i = 0; i < 150; ++i) bay.update({5, .15f}, 1.f / 60);
    CHECK(bay.type == 5 && !bay.dismantling && bay.progress == .15f);

    // Replacement from the same queue, including an infinite order of the same type.
    bay.update({5, .99f}, .05f);
    bay.update({5, .01f, false, true}, .02f);
    CHECK(!bay.dismantling && bay.type == 5 && bay.progress <= .011f);
    bay.update({5, .88f}, .1f);
    bay.update({-1, 0, false, true}, .016f);
    CHECK(!bay.dismantling && bay.type < 0 && bay.open > .95f);
    for (int i = 0; i < 120; ++i) bay.update({-1, 0, false, false, true}, .016f);
    CHECK(bay.open > .99f);
    for (int i = 0; i < 120; ++i) bay.update({}, .016f);
    CHECK(bay.open == 0);
}
// The turret is parked on the bridge even at zero progress. The heavy
// factory must conceal it before unloading it or exchanging it for another.
void cancelledHoist() {
    constexpr float dt = .05f;
    Line bay;
    bay.update({10, .31f}, dt, true);
    for (int i = 0; i < 16; ++i) bay.update({}, dt, true);
    CHECK(bay.progress == 0 && bay.type == 10 && bay.dismantling && !bay.welding);
    CHECK(bay.open > 0 && bay.open < 1);
    const float opening = bay.open;
    bay.update({}, 0, true);
    CHECK(bay.type == 10 && bay.open == opening);

    Line same = bay;
    same.update({10, .03f}, dt, true);
    CHECK(same.type == 10 && !same.dismantling && same.open > opening && same.welding);

    Line blocked = bay;
    for (int i = 0; i < 40; ++i) blocked.update({-1, 0, false, false, true}, dt, true);
    CHECK(blocked.type == 10 && blocked.open == 1 && !blocked.welding);

    for (int replacement : {-1, 8}) {
        Line closing = bay;
        bool concealed = false;
        for (int i = 0; i < 30; ++i) {
            closing.update({replacement, .81f}, dt, true);
            concealed |= closing.open == 0;
            if (!concealed) CHECK(closing.type == 10 && !closing.welding && closing.progress == 0);
        }
        CHECK(concealed && closing.type == replacement && !closing.dismantling);
        CHECK(replacement < 0 ? closing.open == 0 : closing.progress == .81f);
    }

    // Change the next order during disassembly, then cancel that too. Only
    // the latest order can appear, including at a low or variable frame rate.
    for (float step : {.1f, 1.f / 60, 1.f / 144}) {
        Line early;
        early.update({10, .93f}, step, true);
        early.update({8, .01f}, step, true);
        CHECK(early.dismantling && early.type == 10 && early.progress > 0);
        early.update({}, step, true);
        for (int i = 0; i < 500 && early.open > 0; ++i) {
            CHECK(early.type == 10 && !early.welding);
            early.update({15, .12f}, step, true);
        }
        CHECK(early.open == 0 && early.type < 0);
        early.update({15, .14f}, step, true);
        CHECK(early.type == 15 && early.open > 0 && early.progress == .14f);
    }

    Line unpaid;
    unpaid.update({10, 0}, dt, true);
    unpaid.update({}, dt, true);
    CHECK(unpaid.open > 0 && unpaid.type == 10 && !unpaid.welding);
    unpaid.update({}, dt, true);
    CHECK(unpaid.open == 0 && unpaid.type < 0);

    // A real departure takes the turret with it, even with an open gate.
    Line release;
    release.update({10, .99f}, dt, true);
    release.update({-1, 0, false, true}, dt, true);
    CHECK(release.type < 0 && release.open == 1 && !release.dismantling);
}

void workLights() {
    // At 60 fps a new order may follow a release by just three frames. The
    // old car still fills the lane, so the new one cannot be drawn yet.
    constexpr float dt = 1.f / 60;
    WorkLight light;
    light.update(17.7f, false, 0);
    CHECK(light.power == 1 && light.depth == 17.7f);
    light.update(std::nullopt, false, dt);
    CHECK(light.power > 0 && light.power < 1);
    for (int i = 0; i < 30; ++i) {
        const float previous = light.power;
        light.update(std::nullopt, false, dt);
        CHECK(light.depth == 17.7f);
        CHECK(light.power <= previous && previous - light.power < .05f);
        const float fading = light.power;
        light.update(std::nullopt, false, 0);
        CHECK(fading == light.power);
    }
    CHECK(light.power == 0);

    // Empty bays stay dark. On returning, the spot eases up at the new
    // position on the lift, following it as the lane clears.
    WorkLight blocked;
    blocked.update(std::nullopt, false, dt);
    CHECK(blocked.power == 0);
    light.update(-2.f, false, dt);
    CHECK(light.depth == -2.f && light.power > 0 && light.power < .07f);
    const float lit = light.power;
    light.update(17.7f, false, 0);
    CHECK(light.depth == -2.f && light.power == lit);
    light.update(17.7f, false, dt);
    CHECK(light.depth > -2.f && light.depth < -1.f);
    for (int i = 0; i < 65; ++i) light.update(17.7f, false, dt);
    CHECK(light.power == 1 && light.depth == 17.7f);
    for (int i = 0; i < 30; ++i) light.update(17.7f, true, dt);
    CHECK(std::abs(light.power - .4f) < .001f);
    for (int i = 0; i < 120; ++i) light.update(std::nullopt, false, dt);
    CHECK(light.power == 0);
}

void foldingDoors() {
    // All three shutters share the same linkage. The sealed joint runs down
    // the facade (or in towards the bay), the knuckle swings out to the front.
    const Vec3 front = normalize({-1, 0, 1}), right{front.z, 0, -front.x};
    const Vec3 fixed{1, 36, 29};
    auto point = [](const Mat4& m, Vec3 p) {
        const auto v = m * Vec4{p.x, p.y, p.z, 1};
        return Vec3{v.x, v.y, v.z};
    };
    for (Vec3 track : {Vec3{0, -1, 0}, right, right * -1}) {
        const float span = track.y < 0 ? 9.97f : 4.21f;
        const Vec3 arm = front * span;
        float last = 2 * span;
        for (int i = 0; i <= 160; ++i) {
            const auto hinges = fold(fixed, fixed + arm, track, i / 160.f);
            const Vec3 elbow = point(hinges.first, arm);
            const Vec3 shoe = point(hinges.second, arm * -1);
            CHECK(length(point(hinges.first, {}) - fixed) < .0001f);
            CHECK(length(point(hinges.second, {}) - elbow) < .0001f);
            CHECK(std::abs(length(elbow - fixed) - span) < .0001f);
            CHECK(std::abs(length(shoe - elbow) - span) < .0001f);
            CHECK(dot(elbow - fixed, front) >= -.0001f);
            const float distance = dot(shoe - fixed, track);
            CHECK(length(shoe - fixed - track * distance) < .0001f);
            CHECK(distance <= last + .0001f && distance >= -.0001f);
            if (i == 0) CHECK(std::abs(distance - 2 * span) < .0001f);
            if (i == 160) CHECK(length(shoe - fixed) < .0001f && length(elbow - fixed - arm) < .0001f);
            last = distance;
        }
    }
    Line bay;
    bay.update({}, .01f);
    for (int i = 0; i < 32; ++i) bay.update({8, i / 500.f}, 1 / 60.f);
    CHECK(bay.open > .3f && bay.open < .8f);
    auto opened = bay.open;
    bay.update({8, 32 / 500.f}, 0);
    CHECK(bay.open == opened);
}
void handover() {
    Plan hauler;
    hauler.rear = 23.76f;
    hauler.nose = 29.19f;
    hauler.width = 24.06f;
    CHECK(staging(hauler, 100, true).value_or(0) == 12.5f);
    const auto tight = staging(hauler, 28.33f, true);
    CHECK(tight && *tight < 0 && *tight - hauler.rear >= -25.f && *tight + hauler.nose <= 28.331f);
    CHECK(!staging(hauler, -2, true) && !staging(hauler, 14, true));
    CHECK(std::abs(hauler.travel(hauler.parts[Nose], 1, 0, true).x) < .001f);
    for (float offset : {-6.f, -1.f, 0.f, 9.f, 16.f, 20.f, 24.f, 29.f, 31.7f}) {
        float previous = -10;
        CHECK(std::abs(lead(offset, 0, 45) - offset) < 1e-4f);
        for (int i = 0; i <= 450; ++i) {
            const float distance = .1f * i;
            const float seen = distance + lead(offset, distance, 45);
            CHECK(seen >= previous && seen <= 45.001f);
            previous = seen;
        }
        CHECK(lead(offset, 45, 45) == 0 && lead(offset, 87, 45) == 0);
    }
    CHECK(lead(20, 1, 0) == 0);
    // Turning straight across the apron at maximum vehicle scale used to put
    // a rear wheel through the pier. The turn may only use part of one cell.
    CHECK(length(apronTurn(0, 0, 24.06f)) == 0);
    CHECK(length(apronTurn(-32, 32, 12)) == 0);
    auto corner = apronTurn(-32, 32, 24.06f);
    CHECK(corner.x < -5 && std::abs(corner.x + corner.z) < .001f);
    auto side = apronTurn(0, 64, 24.06f);
    CHECK(side.z >= 9 && std::abs(side.x) < .001f);
    CHECK(length(apronTurn(0, 96, 24.06f)) == 0);
    for (int i = -90; i < 96; ++i) {
        const auto a = apronTurn(float(i), 64, 24.06f);
        const auto b = apronTurn(-64, float(-i), 24.06f);
        CHECK(std::abs(a.x + b.z) + std::abs(a.z + b.x) < .0001f);
        CHECK(length(a) < 10.1f);
        CHECK(length(a - apronTurn(i + 1.f, 64, 24.06f)) < .61f);
    }
}
// Representative outer points of the 1.25x Harvester, in model pixels.
// Exercise the same triangle grouping as a loaded model.
Plan wideHauler(bool split = false) {
    d2k::formats::MeshPart body;
    auto triangle = [&](Vec3 a, Vec3 b, Vec3 c) {
        for (auto v : {a, b, c}) body.tris.push_back({{v.x, v.y, v.z}});
    };
    triangle({0, 1.875f, 4}, {0, 1.875f, -4}, {0, 2, -29.19f});
    triangle({0, 24, 0}, {0, 29.56f, 2}, {0, 26, 3});
    triangle({-5, 6, 18}, {5, 6, 18}, {0, 9, 23.76f});
    for (float sign : {-1.f, 1.f}) {
        triangle({24.06f * sign, -.62f, 5}, {23.f * sign, 11, 11}, {22.f * sign, 4, -4});
        triangle({18.75f * sign, 12.25f, 3.77f}, {22.55f * sign, 10, 4}, {18.f * sign, 11, -2});
    }
    std::vector<std::uint32_t> indices;
    for (std::size_t i = 0; i < body.tris.size(); ++i) indices.push_back(std::uint32_t(i));
    return partition({{{&body, 0}, {}, {}}}, indices, split);
}

void rackApproach() {
    const auto plan = wideHauler(true);
    for (int side : {0, 1}) {
        Line line;
        line.open = 1;
        Vec3 last{};
        float speed = 0;
        bool ready = false, tack = false;
        line.welding = true;
        for (int frame = 110; frame <= 340; ++frame) {
            line.progress = frame / 600.f;
            line.clock = frame / 60.f;
            const auto lift = platform(&plan, line.progress, 1.54f, true);
            const auto arm = pose(line, &plan, side, 12.5f, 1.54f + lift.raise, true);
            if (frame > 110) speed = std::max(speed, length(arm.tip - last));
            last = arm.tip;
            if (frame == (side ? 193 : 157)) ready = arm.carrying > .6f;
            if (arm.carrying > .99f && arm.arc > .1f && line.progress > (side ? .442f : .377f))
                tack = true;
        }
        CHECK(ready);
        CHECK(tack);
        CHECK(speed < 3.1f);
    }
}

void wellDepth() {
    constexpr float rim = 12.62f;
    const Vec3 p{2300, rim, 1800};
    CHECK(!wellView(orthoRH(-10, 10, -10, 10, 1, 200), 18, rim));
    // The top-down view uses parallel rays. A part four pixels down should
    // lie behind the lip and in front of the shallow floor of the recess.
    for (float angle : {37.f, 45.f, 56.f}) {
        const float s = std::sin(radians(angle)), c = std::cos(radians(angle));
        Mat4 camera{};
        camera.at(1, 1) = c;
        camera.at(1, 2) = -s;
        camera.at(2, 1) = -.03f * s;
        camera.at(2, 2) = -.03f * c;
        camera.at(2, 3) = .8f;
        const auto view = wellView(camera, 10000, rim);
        CHECK(view);
        if (!view) continue;
        const Vec4 lip{3, rim, 0, 1}, bottom{3, rim - .30f, -.30f * c / s, 1};
        const auto at = *view * lip;
        CHECK(std::abs(at.z - (camera * lip).z) < 1e-6f);
        float prev = at.z;
        for (float depth : {.1f, 1.f, 2.f, 4.f}) {
            const Vec4 v{3, rim - depth, -depth * c / s, 1};
            const auto part = *view * v;
            CHECK(part.x == at.x && std::abs(part.y - at.y) < .00001f);
            CHECK(part.z > prev && part.z < (camera * bottom).z);
            prev = part.z;
        }
    }
    for (float yaw : {0.f, 44.f, 160.f, 250.f}) for (float tilt : {13.f, 51.f, 69.f})
        for (float distance : {150.f, 650.f, 2500.f, 4500.f}) {
            Vec3 eye = p + Vec3{std::sin(radians(yaw)) * std::sin(radians(tilt)), std::cos(radians(tilt)),
                                std::cos(radians(yaw)) * std::sin(radians(tilt))} * distance;
            const auto cam = perspective(radians(30), 1.65f, distance * .05f, distance * 3) *
                             lookAt(eye, p, {0, 0, -1});
            CHECK(!wellView(cam, rim, rim));
            const auto view = wellView(cam, eye.y, rim);
            CHECK(view);
            if (!view) continue;
            const Vec3 lip = p + Vec3{8, 0, -6};
            // Follow one ray from the opening down to the well bed.
            auto at = [&](float depth) {
                const Vec3 v = lip + (lip - eye) * (depth / (eye.y - rim));
                return Vec4{v.x, v.y, v.z, 1};
            };
            const auto top = cam * at(0);
            const auto bottom = cam * at(.30f);
            float previous = top.z / top.w - 1e-6f;
            for (float depth : {0.f, 1.25f, 2.5f, 4.f}) {
                const auto point = at(depth);
                const Vec4 actual = *view * point, original = cam * point;
                CHECK(actual.x == original.x && actual.y == original.y && actual.w == original.w);
                CHECK(actual.z / actual.w >= previous && actual.z / actual.w < bottom.z / bottom.w);
                // At the lip the well's depth is the camera's: exactly, up to float rounding. wellView folds +k into
                // row 2 column 1 and -k * rim into column 3; those large terms cancel at y = rim, so the error scales
                // with them (a few ulps of |m23| + |k * y|, over w). Without fused multiply-adds (MSVC /fp:precise)
                // the closest camera (yaw 250, tilt 69, distance 150) is 1.5e-6 off: a fixed 1e-6 only held where
                // the compiler fuses them (Apple clang).
                if (depth == 0) {
                    const float k = view->at(2, 1) - cam.at(2, 1);
                    const float tol = 1e-6f + 8 * std::numeric_limits<float>::epsilon() *
                                                  (std::abs(view->at(2, 3)) + std::abs(k * point.y)) / std::abs(top.w);
                    CHECK(std::abs(actual.z / actual.w - top.z / top.w) < tol);
                }
                previous = actual.z / actual.w;
            }
        }
}

void workshopDoors() {
    // At rest the extension and service rails are tucked under the arch.
    // The deck stays extended until the outgoing vehicle clears the threshold.
    Line line;
    const auto parked = shutters(line, nullptr, false);
    CHECK(parked.retract == 1 && parked.floor == 0 && parked.racks == 0);
    for (bool large : {false, true}) {
        const float span = large ? 10.77f : 5.51f;
        const float rim = large ? 24.36f : 11.28f;
        const float level = large ? .87f : .71f;
        for (float flip : {-1.f, 1.f}) {
            const Vec3 out = normalize(Vec3{flip, 0, large ? flip : -flip});
            auto travel = [&](Shutters pose, bool outer, float x, float y) {
                const Mat4 m = pose.plate(out, large, outer);
                const auto p = m * Vec4{out.x * x, y, out.z * x, 1};
                return Vec3{p.x, p.y, p.z};
            };
            const Shutters nested{0, 1, 0};
            const Vec3 lip = travel(nested, false, 0, level + .021f);
            CHECK(std::abs(dot(out, lip) - span) < .001f);
            CHECK(lip.y < level - .15f);
            for (int k = 0; k <= 100; ++k) {
                const Shutters tipped{0, 1, k * .01f};
                const auto a = travel(tipped, true, span, level + .037f);
                const auto b = travel(tipped, true, rim, level + .037f);
                CHECK(std::abs(length(b - a) - (rim - span)) < .001f);
                CHECK(b.y + .00001f >= a.y);
                if (k == 100) CHECK(b.y < .224f);
                const auto c = travel(tipped, false, 0, level + .021f);
                CHECK(c.y < a.y - .187f);
            }
        }
    }
    const auto plan = wideHauler();
    Line active;
    active.update({8, .001f}, 1.f / 60);
    float previous = parked.retract;
    for (int j = 0; j <= 1000; ++j) {
        active.update({8, std::max(.001f, j * .001f)}, 1.f / 60);
        const auto light = shutters(active, &plan, false);
        const auto heavy = shutters(active, &plan, true);
        CHECK(light.retract <= previous + .00001f);
        previous = light.retract;
        CHECK(heavy.retract == 0 && heavy.floor == light.floor);
        if (j >= 80) CHECK(light.retract == 0);
        if (j >= 80 && j < 665) CHECK(heavy.floor == 1);
        // The chassis already projects over both racks before either
        // drive arrives. The last rear panel is also wider than the lift.
        if (j == 125 || j == 345 || j == 531 || j == 658) {
            CHECK(heavy.racks == 1);
            CHECK(light.racks == 1);
        }
        if (heavy.racks > 0) CHECK(heavy.floor == 1);
        if (j > 890) CHECK(heavy.floor == 0 && light.racks == 0);
    }
    active.update({-1, 0, false, true}, .05f);
    CHECK(shutters(active, nullptr, false).retract == 0);
    for (int j = 0; j < 60; ++j) active.update({-1, 0, false, false, true}, .05f);
    CHECK(shutters(active, nullptr, false).retract == 0);
    for (int j = 0; j < 65; ++j) active.update({}, .05f);
    CHECK(shutters(active, nullptr, false).retract == parked.retract);

    // Loss of power freezes the doors. Cancellation retraces the same path
    // and leaves the floor closed before the apron slides back into the shed.
    Line reverse;
    reverse.update({8, .83f}, .05f);
    for (int i = 0; i < 40; ++i) reverse.update({8, .83f, true}, .05f);
    const auto held = shutters(reverse, &plan, false);
    bool opened = false;
    for (int i = 0; i < 200; ++i) {
        reverse.update({}, .025f);
        const auto actual = shutters(reverse, reverse.type < 0 ? nullptr : &plan, false);
        Line forward;
        forward.update({8, reverse.progress}, .025f);
        const auto expected = shutters(forward, &plan, false);
        CHECK(actual.floor == expected.floor && actual.racks == expected.racks);
        if (actual.floor > .99f) opened = true;
        if (actual.retract > 0) CHECK(actual.floor == 0 && actual.racks == 0);
    }
    CHECK(held.floor == 0 && opened && reverse.type == -1);
}

void partsDelivery() {
    // A broad chassis, a left and right running assembly with separate
    // guards, a top and a tiny fitting on the same top. Keep fittings on
    // their parent while the hoist travels and use the exact same return path.
    for (const float halfWidth : {9.f, 24.f}) {
        const bool heavy = halfWidth > 18;
        d2k::formats::MeshPart body, roof;
        std::vector<std::uint32_t> idx;
        auto tri = [&](auto& m, Vec3 a, Vec3 b, Vec3 c) {
            for (auto v : {a, b, c}) {
                m.tris.push_back({{v.x, v.y, v.z}});
                idx.push_back(std::uint32_t(idx.size()));
            }
        };
        tri(body, {-4, 1, -6}, {4, 1, -6}, {0, 7, 9});
        for (auto sign : {-1.f, 1.f}) {
            float x = sign * halfWidth;
            tri(body, {x, -.2f, -6}, {x, 5, 6}, {.8f * x, 4, -6});
            tri(body, {x, 6, 3}, {.84f * x, 4, -2}, {x, 5, -5});
        }
        tri(roof, {-5, 6, -5}, {5, 6, -5}, {0, 11, 6});
        tri(roof, {.1f, 10, 0}, {.2f, 10.1f, 0}, {.1f, 10, .1f});
        const auto count = idx.size();
        // A vehicle can load before either of the two supported buildings.
        // Each layout has to retain all its triangles and its own index range.
        const auto plans = layouts({{{&body, 0}, {}, {&roof, std::uint32_t(body.tris.size()), true}}}, idx);
        CHECK(idx.size() == count * 3);
        const auto& plan = plans.forFloor(true);
        const auto& solid = plans.forFloor(false);
        CHECK(plan.splitFloor && !solid.splitFloor);
        CHECK(solid.parts[Fixtures].count == 3 && solid.parts[Top].count == 3);
        for (auto layout : {&solid, &plan}) {
            const auto first = layout->parts[Frame].first;
            CHECK(first == count * (layout->splitFloor ? 2 : 1));
            if (first + count > idx.size()) continue;
            std::vector<std::uint32_t> assembled(idx.begin() + first, idx.begin() + first + count);
            std::sort(assembled.begin(), assembled.end());
            CHECK(std::equal(assembled.begin(), assembled.end(), idx.begin()));
        }
        CHECK(plan.hoisted == Top);
        CHECK(plan.parts[Top].count == 6 && !plan.parts[Fixtures].count);
        // Twin housings leave a gap at the centre, but each still touches
        // the hoist shoe. Both halves must enter the bay together.
        {
            std::vector<std::uint32_t> pairs(idx.begin(), idx.begin() + body.tris.size());
            d2k::formats::MeshPart split;
            for (float sign : {-1.f, 1.f}) {
                for (Vec3 point : {Vec3{sign, 9.f, -1}, Vec3{2 * sign, 11.f, 0}, Vec3{sign, 9.f, 1}}) {
                    split.tris.push_back({{point.x, point.y, point.z}});
                    pairs.push_back(std::uint32_t(pairs.size()));
                }
            }
            const auto joined = layouts({{{&body, 0}, {}, {&split, std::uint32_t(body.tris.size()), true}}}, pairs);
            CHECK(joined.forFloor(true).hoisted == Top);
            CHECK(joined.forFloor(true).crown == 11);
            CHECK(joined.forFloor(false).hoisted < 0);
        }
        CHECK(plan.parts[LeftDrive].count == 6 && plan.parts[RightDrive].count == 6);
        CHECK(!plan.parts[LeftCover].count && !plan.parts[RightCover].count);
        CHECK(plan.parts[Frame].start >= .076f);
        // The small vehicle's rear fairing occupies the central lift well.
        // Its tray can rise only after the drives bear the load.
        CHECK(plan.parts[Rear].start >= plan.parts[RightDrive].end);
        CHECK(platform(&plan, plan.parts[Rear].start + .033f, 1.f, heavy).top <= .13f);
        CHECK(plan.parts[Nose].end <= plan.parts[plan.hoisted].start);
        const float offset = heavy ? 12.5f : 31.7f;
        if (!heavy) {
            auto tall = plan;
            tall.height = 15.f;
            CHECK(tall.travel(tall.parts[Top], 0, offset, false).y == 0);
        }
        for (int m : {Frame, LeftDrive, RightDrive}) {
            const auto& part = plan.parts[m];
            const float top = m == Frame ? 7.f : 6.f;
            const auto begin = plan.travel(part, 0, offset, heavy);
            const auto mid = plan.travel(part, .56f, offset, heavy);
            // The whole load starts below the lip, then rises before it slides in.
            CHECK(begin.y + top + 3.f < 0);
            if (m != Frame) {
                CHECK(std::abs(begin.x) > .4f);
                CHECK(std::abs(begin.x) + halfWidth <= (heavy ? 25.27f : 11.31f) + .001f);
                CHECK(std::abs(mid.x) > .84f * std::abs(begin.x));
                CHECK(mid.y > -1.f);
            }
            CHECK(length(plan.travel(part, 1, offset, heavy)) < .001f);
        }
        if (heavy) {
            const auto& top = plan.parts[Top];
            const float start = top.start - .05f;
            // A loaded beam must already meet the whole upper module at rest.
            auto pickup = hoist(&plan, start, offset, 1.4f);
            const auto travel = plan.travel(top, 0, offset, true);
            CHECK(std::abs(pickup.height - 1.4f - plan.crown - travel.y) < .01f);
            CHECK(std::abs(pickup.depth - offset + travel.z) < .01f);
            CHECK(hoist(&plan, .99f, offset, 1.4f).height + 2.67f < 32.67f);
            CHECK(hoist(nullptr, 0, offset, .92f, true, true).height + 2.67f < 32.67f);
            // The edge of a wide suspended section must stay inside the
            // closed door through the first seconds of a new order.
            auto wide = plan;
            wide.parts[Cabin].count = 6;
            wide.hoisted = Cabin;
            wide.nose = 19;
            wide.height = 29.56f;
            wide.crown = 22.2f;
            wide.parts[Cabin].shift.z = 0;
            auto held = wide.travel(wide.parts[Cabin], 0, offset, true);
            CHECK(19 + offset - held.z < 27.f);
            CHECK(held.y > 0 && held.y + wide.height + 1.54f < 32.67f);
            wide.crown = 27.1f;
            held = wide.travel(wide.parts[Cabin], 0, offset, true);
            CHECK(held.y + wide.crown + 1.54f + 2.67f < 32.67f);
            // Detail can change while the carrier is in mid-air. The full
            // height limits travel and the higher pickup sets the shared shoe.
            auto distant = wide;
            distant.height -= .12f;
            distant.crown += .08f;
            distant.nose -= .29f;
            distant.parts[Cabin].shift.y += .12f;
            distant.parts[LeftDrive].shift.x -= .11f;
            distant.parts[Frame].shift.y -= .06f;
            matchDelivery(wide, distant);
            CHECK(wide.crown == distant.crown && distant.crown >= 27.17f);
            CHECK(wide.height == distant.height && distant.height == 29.56f);
            CHECK(wide.nose == distant.nose && distant.nose == 19);
            for (float k : {0.f, .2f, .5f, .71f, 1.f}) {
                for (auto part : {Frame, LeftDrive, Cabin}) {
                    const auto a = wide.travel(wide.parts[part], k, offset, true);
                    const auto b = distant.travel(distant.parts[part], k, offset, true);
                    CHECK(length(a - b) < .001f);
                }
            }
        }
    }
}

void rearWallClearance() {
    const auto plan = wideHauler();
    const auto& rear = plan.parts[Rear];
    CHECK(rear.count == 3);
    for (float free : {100.f, 34.f, 28.33f}) {
        const auto place = staging(plan, free, true);
        CHECK(place);
        if (!place) continue;
        // The entire path must fit, including a queued build staged near the back.
        float closest = 100.f;
        for (int i = 0; i <= 100; ++i) {
            const auto travel = plan.travel(rear, i * .01f, *place, true);
            closest = std::min(closest, *place - 23.76f - travel.z);
        }
        CHECK(closest >= -25.f - .001f);
    }
    CHECK(plan.travel(rear, .5f, 12.5f, true).z > 0);
}

void outerCoverClearance() {
    const auto plan = wideHauler();
    // Above 15.6 px the heavy workshop narrows from 25.5 to 17.2 px per
    // side. The first cover starts moving before the lift has come down.
    for (auto index : {LeftCover, RightCover}) {
        const auto& cover = plan.parts[index];
        CHECK(cover.count == 3);
        float highest = 0;
        for (int i = 1; i <= 100; ++i) {
            const float p = cover.start + (cover.end - cover.start) * i * .01f;
            const auto v = plan.travel(cover, cover.seat(p), 12.5f, true);
            const auto lift = platform(&plan, p, 1.54f, true);
            highest = std::max(highest, 1.54f + lift.raise + 12.25f + v.y);
        }
        CHECK(highest < 15.6f);
    }
}

void carriageClearance() {
    // At full reach the shoulder carriage is 2.08 px from its pivot to the
    // inside edge. Neither it nor its mount may slide inside a seated wheel.
    auto plan = wideHauler();
    for (bool heavy : {true, false}) {
        plan.width = heavy ? 24.06f : 10.04f;
        Line line;
        line.update({heavy ? 8 : 7, .40f}, .05f);
        for (int side : {0, 1}) {
            const auto arm = pose(line, &plan, side, heavy ? 12.5f : 31.7f, 1, heavy);
            CHECK(std::abs(arm.shoulder.x) - 2.08f * arm.scale > plan.width);
        }
    }
}

void innerRail() {
    // The closed shell begins at 25.6 px. The shoulder stays on its
    // guide above the wheels, and the two links fold inside the garage.
    const auto plan = wideHauler(true);
    for (int side : {0, 1}) {
        Line line;
        const auto parked = pose(line, &plan, side, 12.5f, 1.54f, true);
        float reach = 0, drift = 0, bottom = 99, first = 99, last = 0;
        for (int tick = 0; tick <= 900; ++tick) {
            line.progress = tick / 900.f;
            line.clock = tick / 60.f;
            line.open = std::min(1.f, tick / 52.f);
            const auto lift = platform(&plan, line.progress, 1.54f, true);
            const auto a = pose(line, &plan, side, 12.5f, 1.54f + lift.raise, true);
            reach = std::max({reach, std::abs(a.elbow.x) + 1.8f,
                              std::abs(a.shoulder.x) + 2.08f, std::abs(a.wrist.x) + 1.22f});
            drift = std::max(drift, std::abs(a.shoulder.x - parked.shoulder.x));
            bottom = std::min(bottom, a.shoulder.y - 1.94f);
            first = std::min(first, a.shoulder.z - 2.37f);
            last = std::max(last, a.shoulder.z + 2.37f);
        }
        CHECK(reach < 25.6f);
        CHECK(drift < .01f);
        CHECK(bottom > 15.54f);
        CHECK(first >= 4.f);
        CHECK(last < 25.61f);
    }
}

void highSeam() {
    // At full platform height some seams lie above the wrist's reach.
    // Stay beside the housing when the ceiling prevents a vertical retreat.
    Plan plan;
    plan.splitFloor = true;
    plan.width = 8.6f;
    plan.parts[Frame] = {0, 3, {}, .05f, .19f};
    Line run;
    run.progress = .23f;
    run.open = 1;
    run.welding = true;
    for (int side : {0, 1}) {
        const float sign = side ? 1.f : -1.f;
        Vec3 point{sign * 4.3f, 26, 4};
        for (auto& stroke : plan.seams[Frame].strokes[side]) stroke = {point, point};
        for (std::size_t j = 0; j < Plan::slopes.size(); ++j)
            plan.guards[Frame][side][j] = 4.3f + Plan::slopes[j] * 26.f;
        float near = 99;
        for (int tick = 0; tick <= 120; ++tick) {
            run.clock = tick / 60.f;
            const auto arm = pose(run, &plan, side, 17.7f, 4.f, true);
            near = std::min(near, sign * arm.tip.x);
            CHECK(arm.arc == 0);
        }
        CHECK(near > 5.7f);
    }
}

void lightHoistClearance() {
    Plan rig;
    rig.width = 9.89f;
    rig.height = 8.73f;
    rig.nose = 10.71f;
    rig.rear = 9.41f;
    rig.crown = 8.6f;
    rig.splitFloor = true;
    rig.hoisted = Cabin;
    auto& roof = rig.parts[Cabin];
    roof = {0, 3, {0, 6, 4}, .662f, .844f};
    constexpr float front = 31.7f;
    // Both arms sweep over the wheel racks while the cab waits on
    // the beam. Hold the cab behind them, including on reverse travel.
    const auto held = rig.travel(roof, 0, front, false);
    CHECK(front - held.z + rig.nose < 26);
    CHECK(front - held.z - rig.rear > -13);
    const Part shipment = roof;
    CHECK(length(rig.travel(shipment, 0, front, false) - held) < .001f);
    const Part other = {3, 3, {0, 6, 4}, .662f, .844f};
    CHECK(std::abs(rig.travel(other, 0, front, false).z - 4) < .001f);
    const auto pickup = hoist(&rig, .28f, front, .82f, false, true);
    CHECK(std::abs(pickup.depth - front + held.z) < .001f);
    CHECK(length(rig.travel(roof, 1, front, false)) < .001f);
}

void hoistClearance() {
    // The centre ray lands in a recess, but one side of the lifting shoe
    // touches a raised rib first. An edge outside the shoe must not affect it.
    d2k::formats::MeshPart roof;
    auto triangle = [&](Vec3 a, Vec3 b, Vec3 c) {
        for (auto v : {a, b, c}) roof.tris.push_back({{v.x, v.y, v.z}});
    };
    triangle({-5, 10, -5}, {5, 10, -5}, {0, 10, 5});
    triangle({1, 13, -3}, {1, 13, 3}, {2, 13, 3});
    triangle({6, 16, -3}, {6, 16, 3}, {8, 16, 3});
    std::vector<std::uint32_t> indices{0, 1, 2, 3, 4, 5, 6, 7, 8};
    const auto plan = partition({{{&roof, 0, true}, {}, {}}}, indices);
    CHECK(plan.hoisted == Top);
    const auto lift = hoist(&plan, plan.parts[Top].end, 17, 1);
    CHECK(std::abs(lift.height - 14.f) < .02f);

    // Beside the rubber pad the metal beam is 0.43 px higher.
    triangle({3, 15, -3}, {3, 15, 3}, {3.5f, 15, 3});
    indices = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11};
    const auto ledge = partition({{{&roof, 0, true}, {}, {}}}, indices);
    CHECK(std::abs(ledge.crown - 14.57f) < .02f);
}

void overheadClearance() {
    // At the light workshop the broad upper module used to land on the
    // right forearm while it was still reaching under the new roof.
    Plan plan;
    plan.width = 10.04f;
    plan.parts[Frame] = {0, 3, {}, .05f, .19f};
    plan.parts[Top] = {3, 3, {0, 2.4f, 5}, .69f, .842f};
    for (int side : {0, 1}) {
        const float sign = side ? 1.f : -1.f;
        plan.handles[Top][side] = {sign * 9.2f, 8.5f, 5};
        for (auto& seam : plan.seams[Frame].strokes[side])
            seam.from = seam.to = {sign * 5.5f, 6, 3};
        Line line;
        line.update({7, .725f}, .05f);
        const auto arm = pose(line, &plan, side, 31.7f, .76f, false);
        const auto& panel = plan.parts[Top];
        const float roof = .76f + 8.5f + plan.travel(panel, panel.seat(line.progress), 31.7f, false).y;
        CHECK(arm.carrying > .99f);
        CHECK(arm.wrist.y > roof);
        CHECK(arm.tip.y > roof);
    }
}

void assembly() {
    d2k::formats::MeshPart body, top;
    auto triangle = [](auto& object, Vec3 a, Vec3 b, Vec3 c) {
        for (auto v : {a, b, c}) object.tris.push_back({{v.x, v.y, v.z}});
    };
    triangle(body, {-4, .5f, -10}, {4, .5f, -10}, {0, 5, 9});
    triangle(body, {0, 5, 9}, {4, 6, 8}, {-4, 6, 8});    // same panel
    triangle(body, {9, 0, 1}, {9, 4, 4}, {8, 2, 5});
    triangle(body, {-9, 0, 1}, {-9, 4, 4}, {-8, 2, 5});
    triangle(top, {-3, 5, 4}, {3, 5, 4}, {0, 13, -2});
    std::vector<std::uint32_t> indices;
    for (unsigned i = 0; i < 15; ++i) indices.push_back(i);
    const auto plan = partition({{{&body, 0}, {&top, 12, true}, {}}}, indices);
    CHECK(indices.size() == 30);
    CHECK(plan.parts[Frame].count == 6);
    CHECK(plan.parts[LeftDrive].count == 3 && plan.parts[RightDrive].count == 3 && plan.parts[Top].count == 3);
    std::sort(indices.begin() + 15, indices.end());
    CHECK(std::equal(indices.begin(), indices.begin() + 15, indices.begin() + 15));
    CHECK(plan.seated(0) == -1 && plan.seated(.99f) == Top);
    for (bool heavy : {false, true}) {
        Line line;
        int contacts[2]{}, carrying[2]{};
        for (int i = 1; i <= 700; ++i) {
            line.update({4, float(i) / 700}, 1.f / 60);
            for (int side : {0, 1}) {
                auto p = pose(line, &plan, side, heavy ? 17.f : 23.f, 1, heavy);
                CHECK(std::abs(length(p.elbow - p.shoulder) / p.scale - 10.36f) < .001f);
                CHECK(std::abs(length(p.wrist - p.elbow) / p.scale - 9.83f) < .001f);
                CHECK(std::abs(length(p.tip - p.wrist) / p.scale - 4.92f) < .001f);
                for (auto m : {p.upper(), p.forearm(), p.tool(.42f)}) {
                    for (auto f : m.m) CHECK(std::isfinite(f));
                    for (int j = 0; j < 3; ++j) CHECK(std::abs(length({m.at(0,j),m.at(1,j),m.at(2,j)}) - 1) < .001f);
                }
                if (p.carrying > .99f) {
                    ++carrying[side];
                    if (p.arc > 0) CHECK(plan.seated(line.progress) >= 0);
                }
                if (p.arc <= .001f) continue;
                CHECK(plan.seated(line.progress) >= 0);
                CHECK(length(p.tip - p.contact) < .41f);
                ++contacts[side];
            }
        }
        CHECK(contacts[0] > 4 && contacts[1] > 4);
        CHECK(carrying[0] > 4 && carrying[1] > 4);
    }
    // Hold and resume freeze the fingers as well as the shoulder carriage.
    Line machining;
    for (int i = 1; i < 980; ++i) {
        machining.update({9, i / 1000.f}, 1.f / 60);
        const auto running = pose(machining, &plan, 0, 17, 1, true);
        if (running.arc < .2f) continue;
        Line held = machining;
        held.update({9, held.progress, true}, 1.f / 60);
        const auto frozen = pose(held, &plan, 0, 17, 1, true);
        CHECK(!frozen.arc && length(running.wrist - frozen.wrist) < .001f);
        CHECK(std::abs(frozen.grip - running.grip) < .001f);
        break;
    }
    // The hoist touches the centre of an incoming upper module throughout
    // both directions of travel and clears the outlet again before release.
    CHECK(plan.hoisted == Top);
    auto centre = plan.parts[Top];
    for (int i = 0; i <= 30; ++i) {
        const float q = centre.start + (centre.end - centre.start) * (i / 30.f);
        const Vec3 v = plan.travel(centre, centre.seat(q), 17, true);
        const auto lift = hoist(&plan, q, 17, 1);
        CHECK(std::abs(lift.height - (plan.crown + v.y + 1)) < .1f);
        CHECK(std::abs(lift.depth - (17 - v.z)) < .1f);
    }
    CHECK(hoist(&plan, .98f, 17, 1).height > 32.4f && hoist(nullptr, .5f, 0, 0).height > 32.4f);
    const auto bad = partition({{{&body, 800}, {}, {}}}, indices);
    CHECK(bad.width == 0 && indices.size() == 30);
}
void support() {
    d2k::formats::MeshPart shell;
    std::vector<std::uint32_t> idx;
    for (Vec3 v : {Vec3{-8, 2, -10}, {8, 2, -10}, {0, 2, 10},    // flat belly
                   {-2, .4f, -23}, {2, .4f, -23}, {0, 3, -18},   // separate front apron
                   {-1, 7, 0}, {1, 7, 0}, {0, 10, 4}}) {
        shell.tris.push_back({{v.x, v.y, v.z}});
        idx.push_back(std::uint32_t(idx.size()));
    }
    const Plan plan = partition({{{&shell, 0}, {}, {}}}, idx);
    CHECK(plan.parts[Frame].count == 3 && plan.parts[Nose].count == 3);
    CHECK(std::abs(plan.belly - 2) < .01f);
    for (bool heavy : {false, true}) {
        const auto down = platform(&plan, 0, 1, heavy);
        const auto up = platform(&plan, .28f, 1, heavy);
        const auto ready = platform(&plan, .99f, 1, heavy);
        CHECK(up.raise > .8f && std::abs(up.top - (up.raise + 3)) < .11f);
        CHECK(ready.raise == 0 && down.raise == 0 && ready.top == down.top);
        CHECK(down.top <= 1.f && platform(nullptr, .28f, 1, heavy).top == down.top);
        auto split = plan;
        split.splitFloor = true;
        const auto support = platform(&split, .28f, 1, heavy);
        const float gap = 1.f + support.raise + plan.belly - support.top;
        CHECK(gap > .02f && gap < .05f);
        CHECK(platform(&split, .68f, 1, heavy).top <= .13f);
        const auto narrow = platform(&split, .31f, 1, heavy);
        CHECK(narrow.span == (heavy ? .5f : 1.f));
        CHECK(up.span == 1.f);
        auto harvester = split;
        harvester.width = 24;
        CHECK(platform(&harvester, .31f, 1, heavy).span == 1.f);
    }
    // A rib lies to one side of the centreline but directly above a skid.
    // The top of the platen must stay beneath that rib during the stroke.
    for (Vec3 v : {Vec3{1.4f, 1.5f, -2}, {2, 1.5f, 1}, {1.6f, 2.2f, 0}}) {
        shell.tris.push_back({{v.x, v.y, v.z}});
        idx.push_back(std::uint32_t(idx.size()));
    }
    auto frame = partition({{{&shell, 0}, {}, {}}}, idx, true);
    CHECK(frame.belly <= 1.5f && frame.belly > 1.49f);
}
void shieldedSeams() {
    // Both drives stand higher than a seam in the middle of the chassis.
    // As the arms cross it, the tool cannot pass through an installed side.
    d2k::formats::MeshPart body;
    std::vector<std::uint32_t> indices;
    for (Vec3 v : {Vec3{-6, 1, -8}, {6, 1, -8}, {0, 4, 8},
                   {-10, 0, -7}, {-10, 9, -7}, {-10, 9, 7},
                   {10, 0, -7}, {10, 9, -7}, {10, 9, 7}}) {
        body.tris.push_back({{v.x, v.y, v.z}});
        indices.push_back(std::uint32_t(indices.size()));
    }
    Plan plan = partition({{{&body, 0}, {}, {}}}, indices, true);
    Line run;
    run.progress = .58f;
    run.open = 1;
    run.welding = true;
    for (int side : {0, 1}) {
        const float sign = side ? 1.f : -1.f;
        Vec3 point{sign * 6.f, 4, 1};
        for (auto& seams : plan.seams)
            for (auto& stroke : seams.strokes[side]) stroke = {point, point};
        const auto tool = pose(run, &plan, side, 17.7f, .92f, true);
        CHECK(tool.tip.x * sign >= 10.f);
        CHECK(tool.arc == 0);
    }

    // On the wide vehicle there is a tall, recessed chassis before the
    // second rack rises. The wrist must clear it when crossing to that rack.
    Plan hauler = wideHauler(true);
    run.progress = .287f;
    hauler.handles[RightDrive][1] = {14.85f, 13.19f, -.78f};
    for (auto& seams : hauler.seams)
        for (auto& stroke : seams.strokes[1])
            stroke = {{8, 8, 4}, {8, 8, 4}};
    for (std::size_t j = 0; j < Plan::slopes.size(); ++j)
        hauler.guards[Frame][1][j] = 14.f + Plan::slopes[j] * 13.f;
    const auto arm = pose(run, &hauler, 1, 12.5f, 1.54f, true);
    CHECK(arm.tip.x >= 14.f || arm.tip.y >= 14.54f);
    CHECK(arm.arc == 0);
}
void service() {
    using namespace d2k::render3d::repair;
    Cycle cycle;
    Visit car{1, 21, 100, 2200};
    std::uint32_t tick = 900;
    constexpr float dt = 1.f / 60;
    for (int i = 0; i < 80; ++i) cycle.update(car, ++tick, dt);
    CHECK(!cycle.working && cycle.travel == 0 && cycle.clock == 0);
    for (int i = 0; i < 90; ++i) {
        if (i % 3 == 0) { car.health += 8; ++tick; }
        cycle.update(car, tick, dt);
    }
    CHECK(cycle.working && cycle.travel == 1 && cycle.clock > 0);
    const auto clock = cycle.clock;
    for (int i = 0; i < 180; ++i) cycle.update(car, tick, 0);
    CHECK(cycle.clock == clock && cycle.travel == 1);
    cycle.update(car, ++tick, dt);
    CHECK(!cycle.working && cycle.clock == clock);
    for (int i = 0; i < 90; ++i) cycle.update(car, ++tick, dt);
    CHECK(cycle.travel == 0 && cycle.clock == clock);
    for (int i = 0; i < 60; ++i) {
        car.health += 8;
        cycle.update(car, ++tick, dt);
    }
    CHECK(cycle.working && cycle.travel == 1);
    for (int i = 0; i < 48; ++i) cycle.update({}, ++tick, dt);
    CHECK(cycle.travel == 0 && !cycle.working);
    ++car.born;
    cycle.update(car, ++tick, dt);
    CHECK(!cycle.working && cycle.travel == 0);
    for (; car.health + 8 <= car.maximum; ) {
        car.health += 8;
        cycle.update(car, ++tick, dt);
    }
    CHECK(!cycle.working && cycle.travel < .12f);
    cycle.update(car, 0, dt);
    CHECK(cycle.travel == 0 && !cycle.working);

    // A diagonal exit can cross the queue. The unit in the centre must
    // stay put while visitors pass one another, including a large vehicle.
    std::array<repair::Traffic, 2> traffic;
    for (int j = 0; j <= 120; ++j) {
        const float t = j / 120.f;
        const float exit = 32.f * std::min(t * 2, 1.f);
        const float arrive = -27.f * std::min(2 * (1 - t), 1.f);
        traffic[0] = {{exit, 0, -exit}, 29, 0};
        traffic[1] = {{0, 0, arrive}, 24, 1};
        repair::separate(traffic);
        const auto& a = traffic[0];
        const auto& b = traffic[1];
        CHECK(length((a.centre + a.shift) - (b.centre + b.shift)) >= 55);
        CHECK(length(a.shift) <= 32.01f && length(b.shift) <= 32.01f);
        if (!j) CHECK(length(a.shift) == 0);
        if (j == 120) CHECK(length(b.shift) == 0);
    }
    // A far visitor has no effect and the fix is independent of list order.
    traffic = {{{{0, 0, 0}, 17, 0}, {{64, 0, 0}, 14, 1}}};
    repair::separate(traffic);
    for (const auto& member : traffic) CHECK(length(member.shift) == 0);
    traffic[1].centre.x = 23;
    repair::separate(traffic);
    const float stop = traffic[1].shift.x;
    CHECK(stop >= 10);
    std::swap(traffic[0], traffic[1]);
    repair::separate(traffic);
    CHECK(traffic[0].shift.x == stop && length(traffic[1].shift) == 0);
    std::array<repair::Traffic, 3> line{{{{0, 0, 0}, 16, 0}, {{-24, 0, 0}, 17, 1}, {{-54, 0, 0}, 16, 2}}};
    repair::separate(line);
    CHECK(length(line[0].shift) == 0);
    for (int i = 0; i < 2; ++i) {
        const auto& a = line[i];
        const auto& b = line[i + 1];
        CHECK(length((a.centre + a.shift) - (b.centre + b.shift)) >= 35);
    }

    // The pair leaves the repair area without a jump at the edge.
    float pushed = 1e4f;
    for (float x = 56; x <= 100; x += .5f) {
        traffic = {{{{x, 0, 0}, 16, 0}, {{x, 0, -26}, 16, 1}}};
        repair::separate(traffic);
        const float gap = length(traffic[0].shift) + length(traffic[1].shift);
        CHECK(gap <= pushed + .01f);
        if (x != 56) CHECK(pushed - gap < .5f);
        if (x >= 100) CHECK(gap == 0);
        pushed = gap;
    }

    // A second vehicle can queue on top of one rail. Fold its tool
    // above the deck before that rail descends, in either direction.
    float lastOut = 1, lastDown = 0;
    for (int i = 0; i <= 100; ++i) {
        const auto gate = repair::rail(i * .01f);
        CHECK(gate.extension <= lastOut && gate.drop >= lastDown);
        CHECK(gate.extension == 0 || gate.drop == 0);
        CHECK(lastOut - gate.extension < .05f && gate.drop - lastDown < .05f);
        if (!i) CHECK(gate.extension == 1 && gate.drop == 0);
        if (i == 100) CHECK(gate.extension == 0 && gate.drop == 1);
        lastOut = gate.extension;
        lastDown = gate.drop;
    }

    // All three targets should lie on the exposed upper side, at the
    // vehicle's current height. A rotated hull must carry them around with it.
    d2k::formats::MeshPart panel;
    for (float x : {-9.f, 9.f})
        for (float y : {0.f, 8.f})
            for (float z : {-12.f, -5.f, 0.f, 5.f, 12.f}) panel.tris.push_back({{x, y, z}});
    const auto skin = sample(panel, nullptr);
    CHECK(skin.valid && !sample({}, nullptr).valid);
    for (float angle : {0.f, .123f, .43f, 1.57f, 1.92f, 3.14159f, 4.7f}) {
        const float c = std::cos(angle), s = std::sin(angle);
        const Mat4 world{{c, 0, -s, 0, 0, 1, 0, 0, s, 0, c, 0, 5, 3, 10, 1}};
        auto pts = skin.targets(world, {5 + 41 * c, 7, 10 - 41 * s});
        for (auto v : pts)
            CHECK(std::abs(v.y - 11) < .001f && std::abs((v.x - 5) * c - (v.z - 10) * s - 9) < .01f);
        CHECK(length(pts[0] - pts[1]) > 1 && length(pts[1] - pts[2]) > 1);
    }

    auto point = [](const Mat4& m, Vec3 p) {
        auto q = m * Vec4{p.x, p.y, p.z, 1};
        return Vec3{q.x, q.y, q.z};
    };
    // The equipment retracts only in the lane being crossed. A vehicle
    // parked on the neighbouring square must keep the light in its pit.
    Mat4 crossing;
    float former = 0;
    for (int i = 0; i <= 76; ++i) {
        crossing.m[14] = -i * .5f;
        const auto recess = skin.retract(crossing, {2, 13, -40}, 7.3f);
        CHECK(recess >= former && recess <= 1.f && recess < former + .09f);
        if (i < 9) CHECK(recess == 0);
        if (i >= 44) CHECK(recess == 1);
        CHECK(skin.retract(crossing, {32, 6, 8}, 3.f) == 0);
        former = recess;
    }
    for (int i = 0; i < 8; ++i) {
        const float a = i * kPi / 4;
        const Vec3 v{std::cos(a), 0, std::sin(a)};
        float before = 1;
        for (int d = 0; d <= 140; ++d) {
            const float floor = approach(v * (.5f * d));
            CHECK(floor >= 0 && floor <= before && before - floor <= .055f);
            if (d <= 84) CHECK(floor == 1);
            if (d >= 128) CHECK(floor == 0);
            before = floor;
        }
    }

    // With only the leading wheels on the apron the nose lifts first.
    // Once fully aboard, pitch settles without burying a wheel.
    repair::Apron apron{{0, 3, 0}, .865f};
    Mat4 range;
    float last = 0;
    for (int j = 0; j <= 168; ++j) {
        Mat4 body;
        body.m[14] = 84 - j * .5f;
        skin.ride(body, apron, 0);
        if (j == 0) CHECK(body.m[13] == 0);
        CHECK(std::abs(body.m[13] - last) < .35f);
        if (j == 56) CHECK(body.m[9] < -.045f && body.m[13] > .5f);
        if (j == 168) CHECK(std::abs(body.m[9]) < .001f && body.m[13] > 5.5f);
        last = body.m[13];
        range = body;
    }
    const float h = range.m[13];
    range.m[13] += 1;
    skin.ride(range, apron, 0);
    CHECK(range.m[13] >= h);
    // A neighbouring factory's ramp must keep its own height. A nearby
    // service bay can be in range before even the first wheel reaches it.
    Mat4 ramp;
    ramp.m[13] = 9;
    ramp.m[14] = 92;
    skin.ride(ramp, apron, 6);
    CHECK(ramp.m[13] == 9 && ramp.m[9] == 0);
    // A long continuous contact strip also bridges the break in slope.
    d2k::formats::MeshPart belt;
    for (float x : {-6.f, 6.f})
        for (int z = -13; z <= 13; ++z) belt.tris.push_back({{x, -.2f, float(z)}});
    const auto tracks = sample(belt, nullptr);
    for (int i = 0; i <= 42; ++i) {
        Mat4 body;
        body.m[14] = 38 + i * .5f;
        tracks.ride(body, apron, 0);
        for (const auto& v : belt.tris) {
            const auto pt = body * Vec4{v.pos[0], v.pos[1], v.pos[2], 1};
            if (pt.z <= 48) CHECK(pt.y >= 5.26f);
        }
    }
    // A long thin vehicle can span the three lanes diagonally. Never
    // dispatch an arm across it when a nearer contact is in reach.
    Surface longCar;
    longCar.valid = true;
    longCar.sides[0] = {{{-10, 4, -7}, {-11, 5, 0}, {-10, 4, 7}}};
    longCar.sides[1] = {{{12, 4, -3}, {11, 5, 0}, {12, 4, 3}}};
    for (Vec3 v : longCar.targets({}, {40, 7, 0}, .865f)) CHECK(v.x >= 11.f);
    CHECK(!mount({}, {}, {}));
    for (int i : {0, 1}) {
        const float side = i ? 1.f : -1.f;
        const Vec3 base{side * 27, 7, -27}, tangent{side * .6f, 0, .8f};
        const Vec3 elbow = base + Vec3{0, 3.46f, 0} + tangent * (std::sqrt(18.3f * 18.3f - 16.f) * .865f);
        const Vec3 wrist = base + Vec3{0, 6.92f, 0};
        const auto arm = mount(base, elbow, wrist);
        CHECK(arm.has_value());
        if (!arm) continue;
        for (float size : {5.f, 9.f, 13.f, 17.f}) {
            const Vec3 mid{side * size * .707f, size * .62f, -size * .707f}, track{2.8f * side, 0, 2.8f};
            Points targets{{mid - track, mid, mid + track}};
            Cycle work;
            int hot = 0;
            Vec3 previous = wrist, lastElbow = elbow;
            for (int j = 0; j < 460; ++j) {
                work.travel = std::clamp(std::min(j, 459 - j) / 54.f, 0.f, 1.f);
                work.clock = j * dt;
                work.working = j < 406;
                const auto p = pose(*arm, work, targets, i);
                if (j == 0 || j == 459)
                    for (auto& m : p.transforms)
                        for (int k = 0; k < 16; ++k) CHECK(std::abs(m.m[k] - Mat4{}.m[k]) < .001f);
                const Vec3 e = point(p.transforms[1], elbow);
                const Vec3 w = point(p.transforms[2], wrist);
                CHECK(length(e - point(p.transforms[2], elbow)) < .001f);
                CHECK(length(w - point(p.transforms[3], wrist)) < .001f);
                CHECK(std::abs(length(e - base) - length(elbow - base)) < .001f);
                CHECK(std::abs(length(e - w) - length(elbow - wrist)) < .001f);
                CHECK(length(w - previous) < 3.f);
                CHECK(length(e - lastElbow) < 3.f && e.y > base.y);
                previous = w;
                lastElbow = e;
                if (p.arc <= .001f) continue;
                ++hot;
                CHECK(j < 406 && work.travel == 1);
                CHECK(std::abs(length(p.tip - p.contact) - .72f * arm->scale) < .01f);
                CHECK(std::min({length(p.contact - mid), length(p.contact - targets[0]),
                                length(p.contact - targets[2])}) < .01f);
            }
            CHECK(hot > 65);
        }
    }
}
}  // namespace

int main() {
    orders();
    cancelledHoist();
    workLights();
    foldingDoors();
    handover();
    wellDepth();
    sheetLayout();
    projectedMuzzles();
    workshopDoors();
    rackApproach();
    partsDelivery();
    rearWallClearance();
    outerCoverClearance();
    carriageClearance();
    innerRail();
    highSeam();
    lightHoistClearance();
    hoistClearance();
    overheadClearance();
    support();
    shieldedSeams();
    service();
    assembly();
    if (errors == 0) std::puts("Factory floor OK");
    return errors ? 1 : 0;
}
