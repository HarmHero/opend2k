// render::MapOverview on a classic world (docs/large-maps.md "MapOverview"). No game data needed.
#include "formats/bintables.hpp"
#include "formats/map.hpp"
#include "formats/templates.hpp"
#include "game/world.hpp"
#include "render/map_overview.hpp"

#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>

static int failures = 0;
#define CHECK(cond)                                                                       \
    do {                                                                                  \
        if (!(cond)) {                                                                    \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            ++failures;                                                                   \
        }                                                                                 \
    } while (0)

using namespace d2k;
using namespace d2k::game;

int main() {
    auto templates = std::make_unique<formats::Templates>();
    std::memset(&templates->bin, 0, sizeof templates->bin);
    formats::SpeedTable speed{};
    World w(70, 80, Rules{templates.get(), &speed, nullptr}, 0);
    using namespace cell_flags;
    w.cell(1, 1).flags = 0x216000;
    w.cell(2, 1).flags = kDriveOn | kWalkOn | kSand;
    w.cell(3, 1).flags = kDriveOn | kWalkOn;
    w.cell(5, 1).flags = kBuilding | 2;
    w.cell(6, 1).tile = 3;  // (4, 1) stays 0: rock
    w.cell(10, 10).shroud = 0x00;
    w.cell(11, 10).shroud = 0x13;
    w.cell(12, 10).shroud = 0x20;  // clear, edge piece, clear with a variant
    const std::vector<std::uint32_t> tiles = {0xFF102030u, 0xFF405060u, 0xFF708090u, 0xFFA0B0C0u};
    // A pre-game overview retains spawn coordinates in tiles. Reducing the
    // terrain must not change the order of numbers, including a partial edge.
    formats::MapFile map;
    map.width = 129;
    map.height = 65;
    map.cells.resize(129 * 65);
    map.cells[0].special = 0x17;
    map.cells[5].special = 1;
    map.cells[6].special = 2;
    map.cells.back() = {0x1003, 0x17};
    const auto one = render::MapOverview::preview(map, tiles);
    CHECK(one.width == 129 && one.height == 65 && one.cellsPerTexel == 1);
    CHECK(one.pixels[5] == 0xFF2F7FD8u && one.pixels[6] == 0xFF1F5FB0u);
    CHECK(one.pixels.back() == tiles[3] && one.spawns.size() == 2 && one.spawns.back()[0] == 128);
    map.width = 4097;
    map.height = 65;
    map.cells.assign(4097 * 65, {1, 0});
    map.cells[4095].special = 0x17;
    map.cells[4096].special = 0x17;
    map.cells[4097].special = 0x17;
    map.cells.back() = {3, 0x17};
    const auto reduced = render::MapOverview::preview(map, tiles);
    CHECK(reduced.width == 513 && reduced.height == 9 && reduced.cellsPerTexel == 8);
    CHECK(reduced.pixels[0] == tiles[1] && reduced.pixels.back() == tiles[3]);
    CHECK(reduced.spawns.size() == 4 && reduced.spawns[1][0] == 4096 && reduced.spawns[2][1] == 1);
    map.cells.pop_back();
    CHECK(render::MapOverview::preview(map, tiles).pixels.empty());
    auto side = [](int s) { return 0xFF000000u | std::uint32_t(s + 1) * 0x101010u; };
    render::MapOverview ov(tiles, side);
    CHECK(!ov.ready());
    ov.update(w);
    const std::uint32_t* radar = ov.pixels(render::MapOverview::Palette::OriginalRadar);
    CHECK(radar[71] == 0xFF636363u && radar[72] == 0xFF181818u && radar[73] == 0xFF313139u &&
          radar[74] == 0xFF424242u && radar[75] == side(2));
    CHECK(ov.pixels()[75] == side(2) && ov.pixels()[76] == tiles[3] && ov.pixels()[0] == tiles[0]);
    const std::uint8_t* e = ov.explored(0);
    CHECK(e[710] == 255 && e[711] == 128 && e[712] == 128 && e[713] == 0 && ov.explored(5)[710] == 0);
    std::vector<SDL_Rect> dirty;
    const std::uint64_t c1 = ov.changes(0, dirty);
    CHECK(ov.ready() && ov.width() == 70 && ov.mapHeight() == 80 && ov.cellsPerTexel() == 1 && dirty.size() == 1 &&
          dirty[0].w == 70);
    w.cell(65, 3).tile = 2;
    ov.update(w);
    dirty.clear();
    CHECK(ov.changes(c1, dirty) > c1 && dirty.size() == 1 && dirty[0].x == 64 && dirty[0].y == 0 && dirty[0].w == 6 &&
          dirty[0].h == 64);
    // only the shroud of side 0 changes: exploredChanges of side 0 reports the block, side 1 nothing
    const std::uint64_t c2 = ov.changes(c1, dirty);
    w.cell(66, 70).shroud = 0x00;
    ov.update(w);
    dirty.clear();
    CHECK(ov.exploredChanges(0, c2, dirty) > c2 && dirty.size() == 1 && dirty[0].x == 64 && dirty[0].y == 64 &&
          dirty[0].h == 16);
    dirty.clear();
    ov.exploredChanges(1, c2, dirty);
    CHECK(dirty.empty() && ov.exploredRevision(0) > c2 && ov.exploredRevision(1) <= c2);
    const auto win = ov.window(0, 35, 40, 128, render::MapOverview::Palette::Tiles);
    CHECK(win.originX == -29 && win.originY == -24 && win.pixels[24 * 128 + 29] == ov.pixels()[0] &&
          win.pixels[0] == 0xFF000000u);
    CHECK(win.explored[(24 + 10) * 128 + 29 + 10] == 255 && win.explored[0] == 0);
    const auto small = ov.window(0, 69, 0, 32, render::MapOverview::Palette::OriginalRadar);  // clamped to the map
    CHECK(small.originX == 38 && small.originY == 0 && small.pixels[1 * 32 + 27] == radar[70 + 65]);
    const std::uint64_t gen = ov.generation();
    ov.forgetWorld();
    ov.update(w);
    dirty.clear();
    CHECK(ov.generation() == gen + 1 && ov.changes(c1, dirty) > c1 && dirty.size() == 1 && dirty[0].w == 70);
    // Distinct fog masks survive moving the active view and replacing a
    // participant by an AI. A dropped side must not retain old visibility.
    w.setHumanSides(0x81);
    w.setViewSide(7);
    w.swapViewShroud();
    w.cell(48, 70).shroud = 0;
    w.swapViewShroud();
    w.setViewSide(0);
    ov.update(w);
    const int far = 70 * 70 + 48;
    CHECK(ov.explored(0)[far] == 0 && ov.explored(7)[far] == 255);
    CHECK(ov.explored(0)[710] == 255 && ov.explored(7)[710] == 0);
    ov.update(w, 7);
    CHECK(ov.explored(7)[far] == 255 && ov.explored(0)[710] == 0);
    ov.update(w, 0);
    CHECK(ov.explored(0)[710] == 255 && ov.explored(7)[far] == 0);
    ov.update(w);
    CHECK(ov.explored(0)[710] == 255 && ov.explored(7)[far] == 255);
    w.setHumanSides(1);
    ov.update(w);
    CHECK(ov.explored(7)[far] == 0 && ov.explored(0)[710] == 255);
    if (failures) {
        std::printf("MAP OVERVIEW TESTS FAILED (%d)\n", failures);
        return 1;
    }
    std::printf("map overview tests passed\n");
    return 0;
}
