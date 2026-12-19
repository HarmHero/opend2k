// Modern self-destruct. The game has already removed the Devastator. Keep just a
// visual snapshot, shared by Enhanced and 3D, until the last wreck piece fades.
#include "render/effects.hpp"
#include "render/effects_internal.hpp"
#include "render/map_renderer.hpp"
#include "render/side_colour.hpp"
#include "render/tileset.hpp"

namespace d2k::render {
using namespace fx;
namespace dv = devastator;

void Effects::detonate(const game::World& w, const game::Unit& u, const TileAtlas& atlas, const Camera& cam,
                       int viewW, int viewH, bool crowded) {
    dv::Blast b;
    b.x = float(u.posX) / 65536;
    b.y = float(u.posY) / 65536;
    b.side = u.side;
    b.index = u.index;
    b.type = u.type;
    b.colour = sideColour(w, u.side);
    b.facing = float(u.facing & 31);
    if (const auto* v = unitVisual(u.side, u.index)) b.facing = v->facing;
    b.seed = hash32(w.gameTicks() ^ hash32((std::uint32_t(u.index) << 4) + std::uint32_t(u.side)));
    if (detonations_.size() == 12) detonations_.erase(detonations_.begin());
    detonations_.push_back(b);

    // Keep the fireball narrow enough to see the tracks come off. Reimagined uses the
    // cinematic version of this same event. The green-white flash answers the last sparks.
    const float x = b.x, y = b.y;
    spawnExplosion(ExClass::Big, x, y, 0, 0, cam, viewW, viewH, atlas, w, crowded, w.sides()[u.side].house,
                   1.46f + 0.26f * hashf(b.seed, 65), 0.0f, FxEvent::SelfDestruct);
    if (!crowded) {
        addFlash(x, y - 14, 14, 235, rgba(178, 255, 216, 225), 0.34f);
        addFlash(x, y - 18, 18, 282, rgba(255, 144, 48, 196), 0.96f, 0.19f);
        addTrauma(x, y, 0.55f, cam, viewW, viewH);
        addScorch(x, y, 258, 1.04f, 2);
    }
    EventScope event(*this);
    const float density = load() * (crowded ? 0.36f : 1);
    const auto soil = terrainColour(w, atlas, x, y);
    addScorch(x, y, rnd(88, 106), 46, 8, 1, soil);
    const int n = int(38 * density);
    // Sand boils up in a moving curtain behind the leading edge, with gaps.
    for (int i = 0; i < n; ++i) {
        const float a = (i + rnd()) * (2 * kPi / n), dx = std::cos(a), dy = std::sin(a);
        const float radius = rnd(41, 90);
        Particle p{};
        p.x = x + radius * dx; p.y = y + radius * dy;
        p.age = -0.07f - (radius - 41) * 0.0065f;
        p.vx = 47 * dx; p.vy = 47 * dy;
        p.vz = rnd(8, 24); p.gravity = -25; p.drag = 2.4f;
        p.life = rnd(0.55f, 1.24f); p.rot = a; p.vrot = rnd(-1.2f, 1.2f);
        p.size0 = rnd(3, 10); p.size1 = rnd(21, 37);
        p.tex = kSmoke; p.blend = Blend::Alpha;
        p.c0 = withAlpha(scaleRgb(soil, 1.15f), 147); p.c1 = withAlpha(soil, 0);
        add(p);
    }
    // Charred flakes shed on launch. Gravity, bounce and skid use the common particle integrator.
    for (int i = 0; i < int(33 * density); ++i) {
        const float a = rnd(0, 2 * kPi), v = rnd(14, 86);
        Particle p{};
        p.tex = kDebris; p.blend = Blend::Alpha;
        p.x = x; p.y = y; p.z = rnd(5, 15);
        p.vx = std::cos(a) * v; p.vy = std::sin(a) * v;
        p.vz = rnd(37, 143); p.gravity = -164; p.drag = 0.94f;
        p.rot = a; p.vrot = rnd(-13, 13);
        p.life = leaveDebris_ ? rnd(5, 12) : 2.2f;
        p.size0 = rnd(0.8f, 2.8f); p.size1 = p.size0 * 0.53f;
        p.len = rnd(1.6f, 5);
        p.c0 = rgba(88, 58, 38, 213); p.c1 = rgba(20, 17, 15, 0);
        p.fx = kFxLateFade | kFxLandDust;
        add(p);
    }
    // A fan of small bright fragments at each tear, separate from the large moving sections.
    for (int i = 1; i < dv::kParts; ++i) {
        if (dv::attached(b, i)) continue;
        const auto tip = dv::pose(b, i, 0.4f);
        const float dir = std::atan2(tip.y - y, tip.x - x);
        for (int j = 0; j < int(1 + 6 * density); ++j) {
            const float a = dir + rnd(-0.23f, 0.23f), v = rnd(60, 152);
            Particle p{};
            p.tex = kSpark; p.blend = Blend::Add;
            p.x = x; p.y = y; p.z = 8;
            p.vx = std::cos(a) * v; p.vy = std::sin(a) * v;
            p.vz = rnd(42, 136); p.gravity = -215; p.drag = 1.3f;
            p.streak = true; p.age = rnd(-0.19f, 0); p.life = rnd(0.62f, 1.49f);
            p.size0 = rnd(1.0f, 2.2f); p.size1 = 0.38f;
            p.c0 = rgba(255, 241, 161, 255); p.c1 = rgba(255, 87, 12, 0);
            add(p);
        }
    }
}

void Effects::updateDetonations(const game::World& w, const TileAtlas& atlas, float dt, const Camera& cam, int viewW, int viewH, bool showShroud) {
    if (detonations_.empty()) return;
    EventScope event(*this);
    const float life = leaveDebris_ ? dv::kLife : 4.1f;
    const auto hidden = [&](float x, float y) {
        const int tx = int(x) >> 5, ty = int(y) >> 5;
        return !w.inBounds(tx, ty) || (showShroud && (w.cell(tx, ty).shroud & 15) == 1);
    };
    for (auto& b : detonations_) {
        const float prev = b.age;
        b.age += dt;
        if (b.age >= life) continue;
        const bool near = b.x >= cam.x - 156 && b.x <= cam.x + viewW / cam.zoom + 156 &&
                          b.y >= cam.y - 156 && b.y <= cam.y + viewH / cam.zoom + 220;
        const bool dark = hidden(b.x, b.y);
        if (near && !dark && prev < 1.2f) {
            for (int j = 0; j < dv::flareCount(b); ++j) {
                const auto f = dv::flare(b, j);
                if (prev >= f.delay || b.age < f.delay || hidden(f.x, f.y)) continue;
                spawnExplosion(ExClass::Medium, f.x, f.y, f.z, 0, cam, viewW, viewH, atlas, w,
                               false, w.sides()[b.side].house, f.scale, 0);
            }
        }
        for (int i = 0; i < dv::kParts; ++i) {
            auto& fade = b.vanish[std::size_t(i)];
            if (fade >= 1) continue;
            const auto part = dv::pose(b, i, b.age);
            const bool obscured = dark || hidden(part.x, part.y);
            // Once at rest, give way to a vehicle or a building on the same spot.
            if (obscured) fade = 1;
            else if (b.age > 1 && part.z < 1 &&
                     (w.cell(int(part.x) >> 5, int(part.y) >> 5).flags & (game::cell_flags::kBuilding | game::cell_flags::kVehicle)))
                fade = std::min(1.0f, fade + 5 * dt);
            fade = std::max(fade, smooth01(life * 0.77f, life, b.age));
            if (fade >= 1 || !near) continue;
            // The smaller sections crumble on landing instead of keeping a full ring of
            // intact parts. Time the dust to contact, even when a frame spans the bounce.
            const bool pinned = dv::attached(b, i);
            const float strength = hashf(b.seed, 165 + i);
            const bool high = dv::launched(b, i);
            if (!pinned && strength < (high ? 0.25f : 0.88f))
                fade = std::max(fade, smooth01(part.contact, part.contact + 0.42f + strength, b.age));
            if (!pinned && prev < part.contact && b.age >= part.contact) {
                const auto hit = dv::pose(b, i, part.contact);
                if (!hidden(hit.x, hit.y)) {
                    const auto soil = terrainColour(w, atlas, hit.x, hit.y);
                    addScorch(hit.x, hit.y, 13 + 19 * strength, 8, 0, 0.64f);
                    for (int j = 0; j < 6; ++j) {
                        const float a = j * 1.047f + rnd(-0.2f, 0.2f);
                        Particle p{};
                        p.x = hit.x; p.y = hit.y; p.z = 2;
                        p.vx = 25 * std::cos(a); p.vy = 25 * std::sin(a); p.vz = rnd(6, 14); p.drag = 2.4f;
                        p.rot = a; p.vrot = rnd(-1.4f, 1.4f);
                        p.tex = kSmoke; p.blend = Blend::Alpha;
                        p.size0 = rnd(3, 6); p.size1 = rnd(12, 21); p.life = rnd(0.55f, 0.93f);
                        p.c0 = withAlpha(soil, 196); p.c1 = withAlpha(soil, 0);
                        add(p);
                        p.tex = kSpark; p.blend = Blend::Add;
                        p.vz = rnd(12, 43); p.gravity = -140; p.streak = true;
                        p.life = rnd(0.3f, 0.59f); p.size0 = 1.46f; p.size1 = 0.3f;
                        p.c0 = rgba(255, 209, 99, 253); p.c1 = rgba(255, 60, 10, 0);
                        add(p);
                    }
                }
            }
            const auto bed = dv::fireBed(b, i);
            if (pinned && bed.share == 0) continue;
            const float heat = (1 - smooth01(1.6f, pinned ? bed.life : 5.5f + 3.5f * strength, b.age)) * (1 - fade);
            if (heat <= 0) continue;
            if (pinned || strength > 0.58f) {
                const float flick = 0.86f + 0.14f * std::sin(17 * b.age + 6.28f * strength);
                lights_.push_back({part.x, part.y - part.z - 5, pinned ? 94.0f : 44.0f,
                                   rgba(255, 104, 29, int((pinned ? 121 * bed.share : 83) * heat * flick)), part.z + 5, false, true});
            }
            // Sample along the actual trajectory. This avoids gaps in smoke trails at fast game speeds.
            const float rate = (pinned ? 20 * bed.share : high ? 17 : 10) * load();
            if (rate <= 0 || dt <= 0) continue;
            for (int j = int(prev * rate) + 1; j <= int(b.age * rate); ++j) {
                const auto v = dv::pose(b, i, float(j) / rate);
                if (!pinned && v.z < 1 && (strength < 0.49f || (j % 2))) continue;
                if (hidden(v.x, v.y)) continue;
                const float s = (pinned ? 0.81f + 0.79f * bed.share : 0.78f + strength * 0.91f) * heat;
                if (recordEvents_) note(FxEvent::ScrapFire, w, v.x, v.y, v.z + (pinned ? 7 : 5), s);
                Particle p{};
                p.x = v.x + rnd(-3, 3); p.y = v.y + rnd(-3, 3); p.z = v.z + 3;
                p.tex = kSmoke; p.blend = Blend::Alpha; p.rot = rnd(0, 2 * kPi); p.vrot = rnd(-1, 1);
                if (recordEvents_) p.fx |= kFxBlast;
                p.size0 = rnd(7, 11) * s; p.size1 = rnd(19, 28) * s;
                p.vx = rnd(4, 11); p.vy = rnd(-5, 1); p.vz = rnd(12, 24);
                p.c0 = rgba(46, 34, 29, int(156 * heat)); p.c1 = rgba(91, 83, 75, 0);
                p.life = rnd(0.66f, 1.34f) * (pinned ? 2 : 1);
                add(p);
                // The cinematic renderer draws its own little fires. In the
                // sprite views let the standing flames rise off the wreck and
                // keep the flying ones short enough to follow the tumbling edge.
                if (recordEvents_) continue;
                if (v.z < 1) {
                    flameLick(p.x, p.y, v.z + 2, rnd(0.26f, pinned ? 0.56f : 0.42f) * s, rnd(-0.2f, 0.58f));
                }
                p.tex = kFlame; p.blend = Blend::Add;
                p.life = rnd(0.13f, 0.32f);
                p.size0 = rnd(9, 14) * s; p.size1 = 0.45f;
                p.c0 = rgba(255, 174, 76, int(229 * heat)); p.c1 = rgba(225, 57, 14, 0);
                p.fx |= kFxHot;
                add(p);
            }
        }
    }
    std::erase_if(detonations_, [life](const auto& b) { return b.age >= life; });
}
}  // namespace d2k::render
