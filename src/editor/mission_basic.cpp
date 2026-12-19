#include "editor/mission_basic.hpp"

#include "game/world.hpp"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <memory>

namespace d2k::editor {

std::array<std::uint8_t, 7608> defaultAiBlock(int side) {
    // A tiny World built only for its InitAI defaults (World::aiDefaults); empty tables are enough for that.
    static const auto templates = [] {
        auto t = std::make_unique<formats::Templates>();
        std::memset(&t->bin, 0, sizeof t->bin);
        return t;
    }();
    static const formats::SpeedTable speed{};
    static const game::World empty(8, 8, game::Rules{templates.get(), &speed, nullptr});
    std::array<std::uint8_t, 7608> b{};
    const auto& raw = empty.ai(side).raw;
    std::copy(raw.begin(), raw.begin() + std::ptrdiff_t(std::min(raw.size(), b.size())), b.begin());
    return b;
}

std::uint8_t missionSidesInUse(const MapDocument& doc) {
    std::uint8_t sides = 0;
    for (const auto& o : doc.objects())
        if ((o.kind == ObjectKind::Unit || o.kind == ObjectKind::Building) && o.owner.kind == Owner::Side)
            sides |= std::uint8_t(1u << (o.owner.index & 7));
    return sides;
}

BasicMission readBasicMission(const MapDocument& d) {
    BasicMission m;
    m.playerSide = std::clamp(std::atoi(d.ini().get("Basic", "SideId", "0").c_str()), 0, 7);
    if (!d.hasMissionFile()) return m;
    const formats::MisImage& mis = d.mission();
    for (int s = 0; s < 8; ++s) {
        BasicSide& b = m.sides[std::size_t(s)];
        b.house = mis.house(s);
        b.tech = mis.techLevel(s);
        b.credits = mis.money(s);
        b.computer = mis.aiBlock(s)[1] != 0;
    }
    // Teams from the allegiance table: sides allied both ways share the lowest side number + 1 (alone: 0).
    for (int s = 0; s < 8; ++s)
        for (int t = 0; t < s; ++t)
            if (mis.allegiance(s, t) == 0 && mis.allegiance(t, s) == 0) {
                if (m.sides[std::size_t(t)].team == 0) m.sides[std::size_t(t)].team = t + 1;
                m.sides[std::size_t(s)].team = m.sides[std::size_t(t)].team;
                break;
            }
    m.events = mis.usedEvents();
    m.conditions = mis.usedConditions();
    m.extendedScript = mis.extended();
    m.ownScript = m.events > 0 && d.ini().get("OpenD2K", "Script") != "Basic";
    return m;
}

DocumentMeta writeBasicMission(const MapDocument& d, const BasicMission& m, std::uint8_t sidesInUse) {
    DocumentMeta out = metaOf(d);
    if (out.mis.empty()) out.mis = formats::MisImage::blank("BLOXBGBS", "TILEATR3");
    formats::MisImage& mis = out.mis;
    for (int s = 0; s < 8; ++s) {
        const BasicSide& b = m.sides[std::size_t(s)];
        mis.setHouse(s, b.house);
        mis.setTechLevel(s, b.tech);
        mis.setMoney(s, b.credits);
        const bool wasOn = mis.aiBlock(s)[1] != 0;
        if (b.computer && !wasOn) {
            // A block that was never set up gets the engine's defaults; an existing one only its switch.
            const auto blk = mis.aiBlock(s);
            const bool blank = std::all_of(blk.begin() + 2, blk.end(), [](std::uint8_t v) { return v == 0; });
            if (blank) {
                const auto def = defaultAiBlock(s);
                std::copy(def.begin(), def.end(), blk.begin());
            }
            blk[1] = 1;
        } else if (!b.computer && wasOn) {
            mis.aiBlock(s)[1] = 0;
        }
        for (int t = 0; t < 8; ++t) {
            const bool allied = s == t || (b.team != 0 && b.team == m.sides[std::size_t(t)].team);
            mis.setAllegiance(s, t, allied ? 0 : 1);
        }
    }
    out.ini.set("Basic", "SideId", std::to_string(m.playerSide));
    // The rule template, unless the mission has its own script.
    // (Script=Custom: the player edited the events in the Mission tab; they are never replaced, even when empty.)
    const std::string script = d.ini().get("OpenD2K", "Script");
    const bool ours = script == "Basic" || (mis.usedEvents() == 0 && script != "Custom");
    if (ours && !mis.extended()) {
        std::vector<std::array<std::uint8_t, formats::kMisEventSize>> events;
        std::vector<std::array<std::uint8_t, formats::kMisConditionSize>> conds;
        auto cond = [&](int type, int side) {
            std::array<std::uint8_t, formats::kMisConditionSize> c{};
            c[24] = std::uint8_t(side);
            c[25] = std::uint8_t(type);
            conds.push_back(c);
            return int(conds.size()) - 1;
        };
        auto event = [&](int type, int side, const std::vector<int>& cs) {
            std::array<std::uint8_t, formats::kMisEventSize> e{};
            e[12] = std::uint8_t(std::min<std::size_t>(cs.size(), 12));
            e[13] = std::uint8_t(type);
            e[15] = std::uint8_t(side);
            for (std::size_t i = 0; i < cs.size() && i < 12; ++i) e[19 + i] = std::uint8_t(cs[i]);
            events.push_back(e);
        };
        const int me = m.playerSide & 7;
        std::vector<int> lose, win;
        lose.push_back(cond(5, me));  // Base Destroyed
        lose.push_back(cond(6, me));  // Units Destroyed
        for (int s = 0; s < 8; ++s) {
            if (s == me || !((sidesInUse >> s) & 1)) continue;
            const BasicSide& b = m.sides[std::size_t(s)];
            if (b.team != 0 && b.team == m.sides[std::size_t(me)].team) continue;  // an ally
            if (win.size() + 2 > 12) break;
            win.push_back(cond(5, s));
            win.push_back(cond(6, s));
        }
        if (!win.empty()) event(10, me, win);  // Mission Win
        event(11, me, lose);                    // Mission Fail
        mis.setScript(events, conds);
        out.ini.set("OpenD2K", "Script", "Basic");
    }
    return out;
}

}  // namespace d2k::editor
