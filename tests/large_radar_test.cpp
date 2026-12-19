// Local rendering contracts only. No original data or display needed.
#include "formats/bintables.hpp"
#include "formats/templates.hpp"
#include "game/fog.hpp"
#include "game/world.hpp"
#include "render/large_radar.hpp"
#include "render/fog_view.hpp"
#include <cstdio>
#include <cstring>
#include <memory>

using namespace d2k;
static int errors;
#define CHECK(test)                                                                                                                          \
    do {                                                                                                                                     \
        if (!(test)) {                                                                                                                       \
            std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #test);                                                                  \
            ++errors;                                                                                                                        \
        }                                                                                                                                    \
    } while (false)

int main() {
    auto t = std::make_unique<formats::Templates>();
    std::memset(&t->bin, 0, sizeof t->bin);
    formats::SpeedTable speed{};
    game::World w(107, 83, game::Rules{t.get(), &speed, nullptr}, 0);
    using namespace game::cell_flags;
    using namespace render;
    constexpr int stride = 107, k = 5 * stride + 6, east = 72 * stride + 98;
    constexpr formats::Rgba black = 0xFF000000u, first = 0xff5684d2u, second = 0xff7090c0u;
    std::vector<formats::Rgba> colours{first, second};
    MapOverview source(colours, {});
    w.cell(6, 5).shroud = 0;
    w.cell(6, 5).flags = kBuilding | 2;
    w.cell(6, 5).tile = 0;
    w.cell(98, 72).tile = 1;
    w.cell(98, 72).shroud = 0x13;
    w.cell(8, 5).shroud = 1;
    source.update(w);
    CHECK(source.pixels()[k] == first);
    radar::Image image;
    const auto& full = image.sync(source, 0, nullptr);
    CHECK(full.size() == 1 && full[0].w == 107 && full[0].h == 83);
    CHECK(image.pixels()[k] == first && image.pixels()[east] == second && image.pixels()[k + 2] == black);
    CHECK(image.visible(6, 5, true) && !image.visible(98, 72, true) && image.visible(98, 72, false));
    CHECK(!image.visible(8, 5, false) && !image.visible(-1, 5, false) && !image.visible(107, 0, false));
    source.update(w);
    CHECK(image.sync(source, 0, nullptr).empty());
    w.cell(98, 72).tile = 0;
    source.update(w);
    const auto& patch = image.sync(source, 0, nullptr);
    CHECK(patch.size() == 1 && patch[0].x == 64 && patch[0].y == 64 && patch[0].w == 43 && patch[0].h == 19);
    CHECK(image.pixels()[east] == first);
    w.cell(98, 72).shroud = 1;
    source.update(w);
    CHECK(!image.sync(source, 0, nullptr).empty() && image.pixels()[east] == black);
    game::FogOfWar fog;
    fog.update(w, 0);
    CHECK(fog.fogged(6, 5));
    CHECK(!image.sync(source, 0, &fog).empty());
    const auto grey = image.pixels()[k];
    CHECK(grey != black && grey != first);
    CHECK(grey != (black | ((first & 0x00fefefeu) >> 1)));  // detailed memory has a sand tint
    fog.update(w, 0);
    CHECK(image.sync(source, 0, &fog).empty());
    w.cell(6, 5).tile = 1;  // out-of-sight change
    source.update(w);
    image.sync(source, 0, &fog);
    CHECK(image.pixels()[k] == grey);
    // A sight-only change does not touch the terrain or exploration mask.
    auto& sd = w.sides()[0];
    sd.firstUnit = 0;
    sd.links[0].next = -1;
    auto& scout = sd.units[0];
    scout.type = 0;
    scout.alive = true;
    scout.blockToX = 6;
    scout.blockToY = 5;
    t->bin.units[0].sightRadius = 3;
    fog.update(w, 0);
    CHECK(!fog.fogged(6, 5));
    const auto& sight = image.sync(source, 0, &fog);
    CHECK(sight.size() == 1 && sight[0].w == 64 && sight[0].h == 64);
    CHECK(image.pixels()[k] == second);
    sd.firstUnit = -1;
    fog.update(w, 0);
    image.sync(source, 0, &fog);
    CHECK(image.pixels()[k] != second && image.pixels()[k] != grey);
    image.sync(source, 0, nullptr);
    CHECK(image.pixels()[k] == second);
    source.forgetWorld();
    source.update(w);
    CHECK(image.sync(source, 0, nullptr).size() == 1);
    CHECK(image.sync(source, 0, nullptr).empty());
    CHECK(image.sync(source, 1, nullptr).size() == 1);
    CHECK(!image.visible(6, 5, true) && image.pixels()[k] == black);
    // A long thin map with content beyond the 8-bit limit and both kinds of
    // shroud. Original and Enhanced must agree on every contact.
    auto wide = std::make_unique<game::World>(512, 81, game::Rules{t.get(), &speed, nullptr}, 0);
    auto& ww = *wide;
    auto& other = ww.sides()[1];
    other.firstUnit = 0;
    other.links[0].next = -1;
    auto& tank = other.units[0];
    tank.alive = true;
    tank.type = 0;
    tank.side = 1;
    tank.posX = (470 * 32 + 16) * 65536;
    tank.posY = (80 * 32 + 16) * 65536;
    ww.cell(470, 80).flags = kSand;
    ww.cell(470, 80).shroud = 0;
    formats::HouseColours sides{};
    for (auto& side : sides) side[8] = first;
    radar::Large large(colours, 512, 81);
    std::vector<std::uint32_t> classic;
    constexpr int offset = (80 + 23) * 128 + (470 - 384);
    large.prepare(ww, 0, sides, nullptr, true);
    CHECK(large.units().size() == 1 && large.units()[0].x == 470.5);
    large.classic(511, 80, classic);
    CHECK(classic.size() == 128 * 128 && classic[0] == black && classic[offset] == first);
    tank.flags = game::unit_flags::kCloaked;
    large.prepare(ww, 0, sides, nullptr, true);
    CHECK(large.units().empty());
    large.classic(511, 80, classic);
    CHECK(classic[offset] == 0xff181818u);
    tank.flags = 0;
    ww.cell(470, 80).shroud = 0x10;
    large.invalidate();
    large.prepare(ww, 0, sides, nullptr, true);
    CHECK(large.units().empty());
    large.classic(511, 80, classic);
    CHECK(classic[offset] == 0xff181818u);
    ww.cell(470, 80).shroud = 0;
    large.invalidate();
    large.prepare(ww, 0, sides, nullptr, true);
    CHECK(!large.units().empty());
    large.prepare(ww, 0, sides, nullptr, false);
    large.classic(511, 80, classic);
    CHECK(!large.active() && large.units().empty() && classic[offset] == black);
    ww.cell(470, 80).shroud = 1;
    large.prepare(ww, 0, sides, nullptr, true);
    large.classic(511, 80, classic);
    CHECK(large.active() && large.units().empty() && classic[offset] == black);
    large.prepare(ww, 1, sides, nullptr, true);
    large.classic(511, 80, classic);
    CHECK(large.units().empty() && classic[offset] == black);
    // A previous sighting of sand must not turn into a live report of
    // newly deposited spice behind fog, even after losing and restoring power.
    ww.cell(470, 80).shroud = 0;
    other.firstUnit = -1;
    game::FogOfWar west;
    west.update(ww, 0);
    {
        render::FogScope scope(&west);
        CHECK(west.fogged(470, 80));
        large.prepare(ww, 0, sides, &west, true);
        large.classic(511, 80, classic);
        CHECK(classic[offset] == 0xff0c0c0cu);
        large.prepare(ww, 0, sides, &west, false);
        ww.cell(470, 80).flags = kSpiceMask;
        west.update(ww, 0);
        large.prepare(ww, 0, sides, &west, true);
        large.classic(511, 80, classic);
        CHECK(classic[offset] == 0xff0c0c0cu);
        large.classic(0, 0, classic);
        large.classic(511, 80, classic);
        CHECK(classic[offset] == 0xff0c0c0cu);
        auto& us = ww.sides()[0];
        us.firstUnit = 0;
        us.links[0].next = -1;
        auto& vehicle = us.units[0];
        vehicle.alive = true;
        vehicle.side = 0;
        vehicle.type = 0;
        vehicle.blockToX = 469;
        vehicle.blockToY = 80;
        west.update(ww, 0);
        CHECK(!west.fogged(470, 80));
        large.prepare(ww, 0, sides, &west, true);
        large.classic(511, 80, classic);
        CHECK(classic[offset] == 0xff636363u);
        us.firstUnit = -1;
        west.update(ww, 0);
        large.prepare(ww, 0, sides, &west, true);
        large.classic(511, 80, classic);
        CHECK(classic[offset] == 0xff313131u);
    }
    std::printf("Overview cache checks: %d failures\n", errors);
    return errors ? 1 : 0;
}
