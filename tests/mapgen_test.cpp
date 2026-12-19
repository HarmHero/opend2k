// Map generator tests (docs/map-generator.md "Tests"; spec section 8). Run by game_test; alone:
// D2K_TEST_MAPGEN_ONLY=1 ./build/game_test. Without game data the generator runs on a synthetic attribute table made from
// the description's roles (G1-G3, G10); with game data also on the player's TILEATR3 with skirmish worlds (G5, ready bases).
// Nothing derived from the game data is written into the repository.

#include "large_maps_fixture.hpp"

#include "game/start_kit.hpp"
#include "render/decor_props.hpp"
#include "mapgen/compose.hpp"
#include "mapgen/description.hpp"
#include "mapgen/mapgen.hpp"

#include <cstdio>
#include <cstdlib>
#include <set>
#include <string>
#include <vector>

using namespace d2k;

namespace {

int failures = 0;

#define MG_CHECK(cond, ...)                          \
    do {                                             \
        if (!(cond)) {                               \
            ++failures;                              \
            std::printf("  FAIL %s:%d: ", __FILE__, __LINE__); \
            std::printf(__VA_ARGS__);                \
            std::printf("\n");                       \
        }                                            \
    } while (0)

// Attributes assumed from the roles of the description (what every real table says about them).
formats::TileAtr syntheticAttributes() {
    formats::TileAtr a;
    const auto& d = mapgen::TilesetDescription::get(mapgen::Tileset::Bgbs);
    constexpr std::uint32_t drive = 0x2000, walk = 0x4000, build = 0x8000, sand = 0x10000;
    for (std::uint16_t t : d.plainSand()) a.flags[t] = sand | drive | walk;
    for (std::uint16_t t : d.plainRock()) a.flags[t] = build | drive | walk | (1u << 29);
    for (std::uint16_t t : d.plainDunes()) a.flags[t] = sand | drive | walk | (2u << 29);
    for (const auto& p : d.pieces())
        for (int j = 0; j < p.h; ++j)
            for (int i = 0; i < p.w; ++i) {
                const std::uint16_t t = p.tile(i, j);
                if (p.group == mapgen::kRockEdge) a.flags[t] = drive | walk | (1u << 29);
                else if (p.group == mapgen::kDuneEdge) a.flags[t] = sand | drive | walk | (2u << 29);
                // cliffs: blocked
            }
    return a;
}

mapgen::Recipe recipe(int w, int h, std::uint32_t seed, int players, mapgen::Layout layout = mapgen::Layout::Free) {
    mapgen::Recipe r;
    r.width = std::uint16_t(w);
    r.height = std::uint16_t(h);
    r.seed = seed;
    r.options.players = std::uint8_t(players);
    r.options.layout = layout;
    return r;
}

// G3 (by the description): only described tiles, cliff pieces whole, flags deployable.
void checkValid(const mapgen::GeneratedMap& g, const formats::TileAtr& atr, const char* what) {
    const auto& d = mapgen::TilesetDescription::get(g.recipe.tileset);
    std::set<std::uint16_t> decor;
    for (const auto& dc : d.decorations())
        for (int j = 0; j < dc.h; ++j)
            for (int i = 0; i < dc.w; ++i) decor.insert(dc.tile(i, j));
    int unknown = 0;
    for (const auto& c : g.map.cells)
        if (c.tile >= 800 || (!d.inVocabulary(c.tile) && !decor.count(c.tile))) ++unknown;
    MG_CHECK(unknown == 0, "%s: %d tiles outside the description", what, unknown);
    const mapgen::Report& r = g.report;
    MG_CHECK(r.oneLand, "%s: not every start reaches every other", what);
    const int side = std::max(g.map.width, g.map.height);
    if (g.recipe.options.players > 0 && side <= 128) MG_CHECK(r.flags == 8, "%s: %d flags (8 wanted)", what, r.flags);
    if (side <= 255) MG_CHECK(r.blooms <= 28, "%s: %d blooms", what, r.blooms);
    // joins outside the description: a handful at most (cliff pieces meeting; docs/map-generator.md "Open")
    const int pairs = 2 * g.map.width * g.map.height;
    MG_CHECK(r.badJoins * 1000 <= pairs, "%s: %d bad joins", what, r.badJoins);
    for (std::size_t i = 0; i < r.sites.size(); ++i) {
        const auto& s = r.sites[i];
        MG_CHECK(s.flags.size() >= 1, "%s: start %zu has no flag", what, i + 1);
        for (const auto& f : s.flags) {
            bool ok = f[1] >= 3 && f[0] >= 2 && f[0] <= g.map.width - 3 && f[1] <= g.map.height - 3;
            for (int b = -2; b <= 2 && ok; ++b)
                for (int a = -2; a <= 2 && ok; ++a)
                    if (!(atr.flagsFor(g.map.at(f[0] + a, f[1] + b).tile) & 0x8000)) ok = false;
            MG_CHECK(ok, "%s: flag %d,%d cannot deploy an MCV", what, f[0], f[1]);
        }
    }
}

void testDeterminismAndCodes() {
    const formats::TileAtr atr = syntheticAttributes();
    for (std::uint32_t seed : {1u, 7u, 1234567u}) {
        const auto r = recipe(96, 80, seed, 4);
        const auto a = mapgen::generate(r, atr), b = mapgen::generate(r, atr);
        MG_CHECK(a.report.hash == b.report.hash, "seed %u: two runs differ", seed);
        mapgen::Recipe back;
        std::string why;
        const std::string code = mapgen::mapCode(a.recipe);
        MG_CHECK(mapgen::fromMapCode(code, back, &why), "map code %s: %s", code.c_str(), why.c_str());
        MG_CHECK(back == a.recipe, "map code round trip changed the recipe (%s)", code.c_str());
        mapgen::Recipe parsed;
        MG_CHECK(mapgen::parseRecipe(mapgen::describeRecipe(a.recipe), parsed, &why) && parsed == a.recipe, "key=value round trip");
        std::string bad = code;
        bad[6] = bad[6] == 'A' ? 'B' : 'A';
        MG_CHECK(!mapgen::fromMapCode(bad, back, &why), "a mistyped code was accepted");
    }
    // another seed or one re-rolled layer changes the map; the re-roll of spice keeps the ground
    auto r = recipe(96, 96, 5, 2);
    const auto a = mapgen::generate(r, atr);
    r.reroll[std::size_t(mapgen::Layer::Spice)] = 1;
    const auto b = mapgen::generate(r, atr);
    MG_CHECK(a.report.hash != b.report.hash, "re-rolled spice gave the same map");
    int sameGround = 0, cells = 0;
    for (std::size_t i = 0; i < a.map.cells.size(); ++i) {
        ++cells;
        sameGround += a.map.cells[i].tile == b.map.cells[i].tile ? 1 : 0;
    }
    MG_CHECK(sameGround * 100 >= cells * 95, "re-rolled spice moved the ground (%d of %d cells)", sameGround, cells);
}

// G1: golden hashes on the synthetic table (the same map on every compiler; values set by this build).
void testGolden() {
    const formats::TileAtr atr = syntheticAttributes();
    struct G {
        int w, h;
        std::uint32_t seed;
        int players;
        mapgen::Layout layout;
        std::uint64_t hash;
    };
    const G golden[] = {
#include "mapgen_golden.inc"
    };
    const bool print = std::getenv("D2K_MAPGEN_PRINT_GOLDEN") != nullptr;
    for (const G& g : golden) {
        const auto m = mapgen::generate(recipe(g.w, g.h, g.seed, g.players, g.layout), atr);
        if (print)
            std::printf("    {%d, %d, %u, %d, mapgen::Layout(%d), 0x%016llxull},\n", g.w, g.h, g.seed, g.players, int(g.layout),
                        static_cast<unsigned long long>(m.report.hash));
        else
            MG_CHECK(m.report.hash == g.hash, "golden %dx%d seed %u: %016llx, expected %016llx", g.w, g.h, g.seed,
                     static_cast<unsigned long long>(m.report.hash), static_cast<unsigned long long>(g.hash));
        checkValid(m, atr, "golden");
    }
}

// Symmetric layouts: ground away from cliffs, spice and flags are exact images.
void testSymmetry() {
    const formats::TileAtr atr = syntheticAttributes();
    const auto g = mapgen::generate(recipe(128, 128, 21, 4, mapgen::Layout::MirrorLeftRight), atr);
    checkValid(g, atr, "mirror-lr");
    int same = 0, total = 0, flagsMirrored = 0, flags = 0;
    const auto& m = g.map;
    for (int y = 0; y < m.height; ++y)
        for (int x = 0; x < m.width / 2; ++x) {
            const auto &a = m.at(x, y), &b = m.at(m.width - 1 - x, y);
            const bool spa = a.special == 1 || a.special == 2, spb = b.special == 1 || b.special == 2;
            ++total;
            same += spa == spb ? 1 : 0;
            if (a.special == 23) {
                ++flags;
                flagsMirrored += b.special == 23 ? 1 : 0;
            }
        }
    MG_CHECK(flags > 0 && flagsMirrored == flags, "mirror: %d of %d flags mirrored", flagsMirrored, flags);
    MG_CHECK(same * 100 >= total * 97, "mirror: spice agrees on %d of %d cells", same, total);
    // measured balance
    const auto& s = g.report.sites;
    if (s.size() >= 2) MG_CHECK(std::abs(s[0].spice30 - s[1].spice30) <= std::max(20, s[0].spice30 / 4), "mirror: home spice %d / %d", s[0].spice30, s[1].spice30);
}

// G10: odd recipes always end with a map and a report.
void testFuzz() {
    const formats::TileAtr atr = syntheticAttributes();
    for (std::uint32_t k = 0; k < 24; ++k) {
        mapgen::Recipe r;
        const std::uint32_t h = k * 2654435761u + 17;
        r.width = std::uint16_t(20 + h % 140);
        r.height = std::uint16_t(20 + (h >> 8) % 140);
        r.seed = h;
        r.options.players = std::uint8_t((h >> 3) % 10);
        r.options.layout = mapgen::Layout((h >> 5) % 7);
        r.options.rock = std::uint8_t((h >> 7) % 101);
        r.options.cliffs = std::uint8_t((h >> 11) % 101);
        r.options.dunes = std::uint8_t((h >> 13) % 101);
        r.options.spice = std::uint8_t((h >> 17) % 101);
        const auto g = mapgen::generate(r, atr);
        MG_CHECK(g.map.width >= 32 && g.map.height >= 32 && g.map.cells.size() == std::size_t(g.map.width) * g.map.height,
                 "fuzz %u: bad map", k);
    }
}

void testComposer() {
    // recomposeBorders on a painted square gives border pieces and no cell without a piece
    struct Doc : mapgen::ComposeTarget {
        int w = 24, h = 24;
        std::vector<std::uint16_t> t = std::vector<std::uint16_t>(24 * 24, 48);
        int width() const override { return w; }
        int height() const override { return h; }
        std::uint16_t tile(int x, int y) const override {
            x = std::clamp(x, 0, w - 1);
            y = std::clamp(y, 0, h - 1);
            return t[std::size_t(y * w + x)];
        }
        void setTile(int x, int y, std::uint16_t v) override { t[std::size_t(y * w + x)] = v; }
        bool locked(int, int) const override { return false; }
    } doc;
    const auto& d = mapgen::TilesetDescription::get(mapgen::Tileset::Bgbs);
    std::vector<mapgen::CellPos> cells;
    for (int y = 6; y < 16; ++y)
        for (int x = 5; x < 18; ++x) cells.push_back({x, y});
    mapgen::paintClass(doc, d, cells, mapgen::Ground::Rock, 3);
    const auto res = mapgen::recomposeBorders(doc, d, 0, 0, 23, 23, false, 3);
    MG_CHECK(res.noPiece.empty() && res.changed > 0, "composer: %zu cells without a piece, %d changed", res.noPiece.size(), res.changed);
    MG_CHECK(d.pieceGroupOf(doc.tile(10, 6)) == mapgen::kRockEdge, "composer: no border on the top side (%u)", doc.tile(10, 6));
    MG_CHECK(d.isPlainRock(doc.tile(10, 10)), "composer: the inside is not plain rock");
}

// With game data: the generated map plays as a skirmish; the ready-base levels.
void testWithGameData() {
    auto data = lm::data();
    if (!data) {
        std::printf("  mapgen: game data tests skipped (no game data)\n");
        return;
    }
    const formats::TileAtr& atr = data->tileAtr;  // _SPAWN.MIS: TILEATR3 (BLOXBGBS)
    for (int size : {96, 128, 200}) {
        const auto g = mapgen::generate(recipe(size, size, 3, size <= 128 ? 4 : 6), atr);
        checkValid(g, atr, "real attributes");
        MG_CHECK(g.report.problems.empty(), "%d: problem %s", size, g.report.problems.empty() ? "" : g.report.problems[0].c_str());
        lm::Options o;
        auto w = lm::factory(g.map, o)();
        // every side has an MCV that can deploy where the game put it
        int mcvs = 0, deployable = 0;
        for (int s = 0; s < game::kMaxSides; ++s)
            for (int i = w->sides()[std::size_t(s)].firstUnit; i != -1; i = w->sides()[std::size_t(s)].nextObject(i))
                if (w->canDeploy(s, i) && w->canDeployMcv(s, i)) ++deployable;
        for (int s = 0; s < game::kMaxSides; ++s)
            for (int i = w->sides()[std::size_t(s)].firstUnit; i != -1; i = w->sides()[std::size_t(s)].nextObject(i))
                if (w->canDeploy(s, i)) ++mcvs;
        MG_CHECK(mcvs >= 2 && deployable == mcvs, "%d: %d of %d MCVs can deploy", size, deployable, mcvs);
        for (int t = 0; t < 600; ++t) {
            lm::orders(*w, std::uint32_t(t));
            w->tick();
        }
    }
    // Ready bases: every level gives every start its buildings; a yard replaces the MCV
    const auto g = mapgen::generate(recipe(128, 128, 9, 4), atr);
    int last = 0;
    for (int level = 1; level < game::kStartKitLevels; ++level) {
        auto d = lm::data();
        game::SkirmishSetup s = lm::setupOf(*d, lm::Options{});
        s.aiPlayers = 3;
        s.readyBases = level;
        game::World w(g.map, d->spawn, d->tileAtr, d->tileData, lm::rules(), s);
        int minB = 1 << 30, maxB = 0;
        for (int side = 0; side < 4; ++side) {
            int b = 0;
            for (int i = w.sides()[std::size_t(side)].firstBuilding; i != -1; i = w.sides()[std::size_t(side)].nextObject(i)) ++b;
            minB = std::min(minB, b);
            maxB = std::max(maxB, b);
            int mcv = 0;
            for (int i = w.sides()[std::size_t(side)].firstUnit; i != -1; i = w.sides()[std::size_t(side)].nextObject(i))
                if (w.canDeploy(side, i) && w.unit(side, i)) ++mcv;
            MG_CHECK(b == 0 || mcv == 0, "level %d side %d: a yard and an MCV", level, side);
        }
        std::printf("  ready bases level %d (%s): %d to %d buildings per start\n", level, game::startKit(level).name, minB, maxB);
        MG_CHECK(minB >= (level == 1 ? 3 : level == 2 ? 5 : 12), "level %d: only %d buildings at a start", level, minB);
        MG_CHECK(minB > last, "level %d is not larger than level %d", level, level - 1);
        last = minB;
        for (int t = 0; t < 300; ++t) w.tick();
    }
}

}  // namespace

// Decoration props (docs/decoration-props.md): "Decoration props" places the original tile blocks of wrecks / bones /
// ruins (render/decor_props.hpp); deterministic, more with the slider up, the default (0) leaves the map as before.
void testProps() {
    const formats::TileAtr atr = syntheticAttributes();
    auto count = [&](const mapgen::GeneratedMap& m) {
        return render::decor::detect(mapgen::tilesetFile(m.recipe.tileset), m.map.width, m.map.height,
                                     [&](int x, int y) { return int(m.map.at(x, y).tile & 0x0FFF); })
            .size();
    };
    for (std::uint32_t seed : {3u, 11u}) {
        auto r = recipe(96, 96, seed, 2);
        const auto none = mapgen::generate(r, atr);
        r.options.props = 100;
        const auto a = mapgen::generate(r, atr), b = mapgen::generate(r, atr);
        MG_CHECK(a.report.hash == b.report.hash, "props seed %u: two runs differ", seed);
        MG_CHECK(count(a) > count(none), "props seed %u: %zu decorations with props, %zu without", seed, count(a), count(none));
        MG_CHECK(a.report.hash != none.report.hash, "props seed %u: the slider changed nothing", seed);
        r.reroll[std::size_t(mapgen::Layer::Props)] = 1;
        MG_CHECK(mapgen::generate(r, atr).report.hash != a.report.hash, "props seed %u: re-rolled props gave the same map", seed);
    }
}

int runMapgenTests() {
    failures = 0;
    std::printf("mapgen: determinism and codes\n");
    testDeterminismAndCodes();
    std::printf("mapgen: composer\n");
    testComposer();
    std::printf("mapgen: decoration props\n");
    testProps();
    std::printf("mapgen: golden hashes\n");
    testGolden();
    std::printf("mapgen: symmetry\n");
    testSymmetry();
    std::printf("mapgen: fuzz\n");
    testFuzz();
    std::printf("mapgen: game data\n");
    testWithGameData();
    std::printf("%s\n", failures ? "MAPGEN TESTS FAILED" : "mapgen tests passed");
    return failures;
}
