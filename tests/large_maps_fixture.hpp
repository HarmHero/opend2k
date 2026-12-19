#pragma once
// Large map tests (tests/large_maps_test.cpp): games on maps repeated from the player's own 8PLAY1.MAP to any size.
// Built from the game data at test time (nothing derived from it is ever written into the repository); without the
// data, lm::data() is null and the data tests are skipped.
//
// (The plan's synthetic fixture was replaced by this data-backed one: real rules, real AI, real deliveries are what
// large maps must survive, and the owner asked for the fast path.)

#include "formats/bintables.hpp"
#include "formats/io.hpp"
#include "formats/map.hpp"
#include "formats/mis.hpp"
#include "formats/techpos.hpp"
#include "formats/templates.hpp"
#include "formats/tileatr.hpp"
#include "formats/vars.hpp"
#include "game/map_sources.hpp"
#include "game/save_check.hpp"
#include "game/world.hpp"

#include <memory>
#include <string>
#include <vector>

namespace lm {

using namespace d2k;

struct Data {
    std::string dir;
    formats::Templates templates;
    formats::SpeedTable speed{};
    formats::ArmourTable armour{};
    formats::TileData tileData;
    formats::TechPos techPos{};
    formats::Vars vars{};
    std::vector<std::uint8_t> builexp, circles;
    formats::MisFile spawn;      // maps/_SPAWN.MIS
    formats::TileAtr tileAtr;    // its tile attributes
    formats::MapFile base;       // maps/8PLAY1.MAP
};

// Loaded once, heap-held: a World keeps pointers into it. Null without game data.
inline std::shared_ptr<const Data> data() {
    static std::shared_ptr<const Data> d = []() -> std::shared_ptr<const Data> {
#ifdef D2K_GAME_DATA_DIR
        try {
            const std::string dir = D2K_GAME_DATA_DIR, bin = dir + "/bin";
            const std::string mapPath = formats::findFileNoCase(dir + "/maps", "8PLAY1.MAP");
            const std::string misPath = formats::findFileNoCase(dir + "/maps", "_SPAWN.MIS");
            if (mapPath.empty() || misPath.empty() || formats::findFileNoCase(bin, "TECHPOS.BIN").empty()) return nullptr;
            auto p = std::make_shared<Data>();
            p->dir = dir;
            p->templates = formats::loadTemplates(formats::findFileNoCase(bin, "Templates.bin"));
            p->speed = formats::loadSpeed(formats::findFileNoCase(bin, "SPEED.BIN"));
            p->armour = formats::loadArmour(formats::findFileNoCase(bin, "ARMOUR.BIN"));
            p->tileData = formats::loadTileData(formats::findFileNoCase(bin, "TILEDATA.BIN"));
            p->techPos = formats::loadTechPos(formats::findFileNoCase(bin, "TECHPOS.BIN"));
            p->vars = formats::loadVars(formats::findFileNoCase(bin, "VARS.BIN"));
            p->builexp = formats::readFile(formats::findFileNoCase(bin, "BUILEXP.BIN"));
            p->circles = formats::readFile(formats::findFileNoCase(bin, "CIRCLES.BIN"));
            p->spawn = formats::loadMis(misPath);
            p->tileAtr = formats::loadTileAtr(formats::findFileNoCase(bin, p->spawn.tileAttributes + ".BIN"));
            p->base = formats::loadMap(mapPath);
            return p;
        } catch (...) {
            return nullptr;
        }
#else
        return nullptr;
#endif
    }();
    return d;
}

inline game::Rules rules() {
    const auto& d = *data();
    game::Rules r;
    r.templates = &d.templates;
    r.speed = &d.speed;
    r.armour = &d.armour;
    r.buildingSmoke = d.builexp.empty() ? nullptr : &d.builexp;
    r.vars = &d.vars;
    r.circles = d.circles.empty() ? nullptr : &d.circles;
    return r;
}

struct Game {
    std::shared_ptr<const Data> d;
    formats::MapFile map;
    std::unique_ptr<game::World> world;
};

struct Options {
    int humans = 1;          // sides 0..humans-1 (more than one: a multiplayer world)
    int ais = -1;            // computer players; -1 = every other start spot
    bool modernAi = false;
    std::uint32_t seed = 1;
    int techLevel = 7;
};

inline game::SkirmishSetup setupOf(const Data& d, const Options& o) {
    game::SkirmishSetup s;
    s.techPos = &d.techPos;
    s.aiPlayers = o.ais < 0 ? 8 - o.humans : o.ais;
    s.techLevel = o.techLevel;
    s.seed = o.seed;
    if (o.humans > 1)
        for (int h = 0; h < o.humans; ++h) {
            game::SkirmishSetup::Human hu;
            hu.house = h % 3;
            hu.color = h;
            s.humans.push_back(hu);
        }
    return s;
}

// A skirmish on 8PLAY1.MAP repeated to w x h.
inline Game game(int w, int h, const Options& o = {}) {
    Game g;
    g.d = data();
    g.map = game::tileMap(g.d->base, w, h);
    const game::SkirmishSetup s = setupOf(*g.d, o);
    g.world = std::make_unique<game::World>(g.map, g.d->spawn, g.d->tileAtr, g.d->tileData, rules(), s);
    g.world->setModernAi(o.modernAi);
    return g;
}

inline game::WorldFactory factory(const formats::MapFile& map, const Options& o) {
    auto d = data();
    return [d, map, o]() {
        const game::SkirmishSetup s = setupOf(*d, o);
        auto w = std::make_unique<game::World>(map, d->spawn, d->tileAtr, d->tileData, rules(), s);
        w->setModernAi(o.modernAi);
        return w;
    };
}

// The human sides' orders (mpScriptedOrders: MCV deploys, builds, produces, attacks).
inline void orders(game::World& w, std::uint32_t step, int humans = 1) {
    for (int s = 0; s < humans; ++s) game::mpScriptedOrders(w, s, step);
}

}  // namespace lm
