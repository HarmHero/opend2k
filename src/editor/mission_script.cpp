#include "editor/mission_script.hpp"

#include <algorithm>
#include <cstdlib>
#include <cstring>

namespace d2k::editor {

namespace {
using namespace event_type;
using namespace condition_type;

std::string tr(const ScriptNames& n, const char* key) { return n.tr ? n.tr(key) : std::string(key); }
// The translated pattern with its %s replaced in order.
std::string trf(const ScriptNames& n, const char* key, std::initializer_list<std::string> args) {
    std::string out = tr(n, key);
    std::size_t from = 0;
    for (const std::string& a : args) {
        const std::size_t p = out.find("%s", from);
        if (p == std::string::npos) break;
        out.replace(p, 2, a);
        from = p + a.size();
    }
    return out;
}
std::string num(long long v) { return std::to_string(v); }
std::string pos(int x, int y) { return "(" + num(x) + ", " + num(y) + ")"; }
const char* const kHouseKeys[] = {"Atreides", "Harkonnen", "Ordos", "Emperor", "Fremen", "Smugglers", "Mercenaries", "Sandworm"};

std::string unitName(const ScriptNames& n, int t) {
    if (t >= 0 && t < int(n.unitNames.size()) && !n.unitNames[std::size_t(t)].empty()) return n.unitNames[std::size_t(t)];
    return trf(n, "unit type %s", {num(t)});
}
std::string buildingName(const ScriptNames& n, int t) {
    if (t >= 0 && t < int(n.buildingNames.size()) && !n.buildingNames[std::size_t(t)].empty()) return n.buildingNames[std::size_t(t)];
    return trf(n, "building type %s", {num(t)});
}
// "3 x Combat Tank, Trooper" (in order of first appearance).
std::string unitList(const ScriptNames& n, const std::vector<int>& units) {
    if (units.empty()) return tr(n, "no units");
    std::vector<std::pair<int, int>> counts;
    for (int u : units) {
        auto it = std::find_if(counts.begin(), counts.end(), [&](const auto& c) { return c.first == u; });
        if (it == counts.end()) counts.push_back({u, 1});
        else ++it->second;
    }
    std::string out;
    for (const auto& [t, c] : counts) {
        if (!out.empty()) out += ", ";
        out += (c > 1 ? num(c) + " x " : std::string()) + unitName(n, t);
    }
    return out;
}
}  // namespace

bool originalEventType(int t) { return t >= 0 && t <= 20 && t != 3 && t != 5 && t != 12 && t != 13; }
bool originalConditionType(int t) { return t >= 0 && t <= 9; }

// ---- views ---------------------------------------------------------------------------------------------------

std::uint32_t EventView::messageId() const {
    return std::uint32_t(r[68]) | std::uint32_t(r[69]) << 8 | std::uint32_t(r[70]) << 16 | std::uint32_t(r[71]) << 24;
}
void EventView::setMessageId(std::uint32_t id) {
    for (int i = 0; i < 4; ++i) r[68 + std::size_t(i)] = std::uint8_t(id >> (8 * i));
}
std::vector<int> EventView::units() const {
    std::vector<int> u;
    for (int i = 0; i < amount() && i < 25; ++i) u.push_back(r[47 + std::size_t(i)]);
    return u;
}
void EventView::setUnits(const std::vector<int>& types) {
    const int n = std::min<int>(int(types.size()), 25);
    for (int i = 0; i < 25; ++i) r[47 + std::size_t(i)] = i < n ? std::uint8_t(types[std::size_t(i)]) : 0;
    setAmount(n);
}
std::vector<std::pair<int, bool>> EventView::conditions() const {
    std::vector<std::pair<int, bool>> c;
    for (int k = 0; k < conditionCount(); ++k) c.push_back({condition(k), negated(k)});
    return c;
}
void EventView::setConditions(const std::vector<std::pair<int, bool>>& cs) {
    const int n = std::min<int>(int(cs.size()), 12);
    for (int k = 0; k < 12; ++k) {
        r[19 + std::size_t(k)] = k < n ? std::uint8_t(cs[std::size_t(k)].first) : 0;
        r[33 + std::size_t(k)] = k < n && cs[std::size_t(k)].second ? 1 : 0;
    }
    r[12] = std::uint8_t(n);
}

float ConditionView::ratio() const {
    const std::uint32_t v = u32(20);
    float f = 0;
    std::memcpy(&f, &v, 4);
    return f;
}
void ConditionView::setRatio(float f) {
    std::uint32_t v = 0;
    std::memcpy(&v, &f, 4);
    put32(20, v);
}
void ConditionView::setTile(int px, int py) {
    // The original reads both as dwords: the high bytes stay 0 (in the extended format they are the variable flags).
    put32(12, std::uint32_t(px & 0xFF));
    put32(16, std::uint32_t(py & 0xFF));
}
void ConditionView::setArea(int x0, int y0, int x1, int y1) {
    r[0] = std::uint8_t(std::min(x0, x1));
    r[1] = std::uint8_t(std::min(y0, y1));
    r[2] = std::uint8_t(std::max(x0, x1));
    r[3] = std::uint8_t(std::max(y0, y1));
    r[4] = std::uint8_t((r[4] & ~0x0F) | 1);  // check position, not negated, rectangle
}

// ---- reading and writing -----------------------------------------------------------------------------------

MissionScript readScript(const formats::MisImage& m) {
    MissionScript s;
    if (m.empty()) return s;
    s.extended = m.extended();
    s.events = m.eventRecords();
    s.conditions = m.conditionRecords();
    return s;
}

bool writeScript(formats::MisImage& m, const MissionScript& s) {
    if (m.empty()) return false;
    const bool needExt = s.extended || s.events.size() > std::size_t(formats::kMisOrigEvents) ||
                         s.conditions.size() > std::size_t(formats::kMisOrigConditions);
    if (needExt && !m.extended()) m.makeExtended();
    return m.setRecords(s.events, s.conditions);
}

// ---- editing ------------------------------------------------------------------------------------------------

EventRaw newEvent(int type, int playerSide, int mapW, int mapH) {
    EventRaw r{};
    EventView e{r};
    e.setType(type);
    e.setSide(playerSide & 7);
    e.setPos(std::clamp(mapW / 2, 0, 255), std::clamp(mapH / 2, 0, 255));
    switch (type) {
    case Reinforcement:
    case StarportDelivery:
    case UnitSpawn: e.setUnits({}); break;
    case Allegiance:
        e.setArg2((playerSide + 1) & 7);
        e.setArg3(0);
        break;
    case RevealMap: e.setAmount(5); break;
    case SetTimer: e.setValue(5 * 60 * kTicksPerGameSecond); break;
    case SetTech: e.setValue(1); break;
    case SetFlag: e.setSide(0); e.setValue(1); break;
    default: break;
    }
    return r;
}

CondRaw newCondition(int type, int playerSide, int mapW, int mapH) {
    CondRaw r{};
    ConditionView c{r};
    c.setType(type);
    c.setSide(playerSide & 7);
    switch (type) {
    case Interval:
        c.setVal1(60 * kTicksPerGameSecond);
        c.setVal2(60 * kTicksPerGameSecond);
        c.setValue(1);
        break;
    case Timer:
        c.setArg2(2);  // ==: once
        c.setVal2(60 * kTicksPerGameSecond);
        break;
    case Casualties:
        c.setValue(10);
        c.setRatio(1.0f);
        break;
    case TileRevealed:
        c.setTile(std::clamp(mapW / 2, 0, 255), std::clamp(mapH / 2, 0, 255));
        c.setValue(1);
        break;
    case SpiceHarvested: c.setValue(5000); break;
    case Flag: c.setSide(0); break;
    case CheckUnits:
    case CheckBuildings: {
        const int cx = std::clamp(mapW / 2, 0, 255), cy = std::clamp(mapH / 2, 0, 255);
        c.setArea(std::max(0, cx - 3), std::max(0, cy - 3), std::min(255, cx + 3), std::min(255, cy + 3));
        c.setArg2(1);
        break;
    }
    default: break;
    }
    return r;
}

void deleteCondition(MissionScript& s, int ci) {
    if (ci < 0 || ci >= int(s.conditions.size())) return;
    s.conditions.erase(s.conditions.begin() + ci);
    for (EventRaw& raw : s.events) {
        EventView e{raw};
        std::vector<std::pair<int, bool>> cs;
        for (auto [i, neg] : e.conditions()) {
            if (i == ci) continue;
            cs.push_back({i > ci ? i - 1 : i, neg});
        }
        e.setConditions(cs);
        if (e.type() == SetFlag && e.side() > ci) e.setSide(e.side() - 1);
    }
}

void deleteEvent(MissionScript& s, int ei) {
    if (ei >= 0 && ei < int(s.events.size())) s.events.erase(s.events.begin() + ei);
}

bool moveEvent(MissionScript& s, int ei, int delta) {
    const int to = ei + delta;
    if (ei < 0 || ei >= int(s.events.size()) || to < 0 || to >= int(s.events.size())) return false;
    std::swap(s.events[std::size_t(ei)], s.events[std::size_t(to)]);
    return true;
}

std::vector<int> unusedConditions(const MissionScript& s) {
    std::vector<bool> used(s.conditions.size(), false);
    for (const EventRaw& raw : s.events) {
        const EventView e = ConstEventView{raw}.v();
        for (auto [i, neg] : e.conditions())
            if (i < int(used.size())) used[std::size_t(i)] = true;
        if (e.type() == SetFlag && e.side() < int(used.size())) used[std::size_t(e.side())] = true;
    }
    std::vector<int> out;
    for (std::size_t i = 0; i < used.size(); ++i)
        if (!used[i]) out.push_back(int(i));
    return out;
}

// ---- messages -----------------------------------------------------------------------------------------------

std::string messageText(const formats::IniDoc& ini, std::uint32_t id) { return ini.get("Text", std::to_string(id)); }

void setMessageText(formats::IniDoc& ini, std::uint32_t id, const std::string& text) {
    if (text.empty()) ini.remove("Text", std::to_string(id));
    else ini.set("Text", std::to_string(id), text);
}

std::uint32_t freeMessageId(const MissionScript& s, const formats::IniDoc& ini) {
    for (std::uint32_t id = 1;; ++id) {
        bool used = ini.has("Text", std::to_string(id));
        for (const EventRaw& raw : s.events) {
            const EventView e = ConstEventView{raw}.v();
            if (e.type() == ShowMessage && e.messageId() == id) used = true;
        }
        if (!used) return id;
    }
}

// ---- sentences ----------------------------------------------------------------------------------------------

std::string formatGameTime(std::uint32_t ticks) {
    const std::uint32_t secs = ticks / kTicksPerGameSecond, rest = ticks % kTicksPerGameSecond;
    std::string out = std::to_string(secs / 60) + ":" + (secs % 60 < 10 ? "0" : "") + std::to_string(secs % 60);
    if (rest) out += " +" + std::to_string(rest) + "t";
    return out;
}

std::optional<std::uint32_t> parseGameTime(const std::string& in) {
    std::string s;
    for (char c : in)
        if (c != ' ') s.push_back(c);
    if (s.empty()) return std::nullopt;
    auto digits = [](const std::string& t) { return !t.empty() && std::all_of(t.begin(), t.end(), [](char c) { return c >= '0' && c <= '9'; }); };
    if ((s.back() == 't' || s.back() == 'T') && digits(s.substr(0, s.size() - 1))) return std::uint32_t(std::strtoul(s.c_str(), nullptr, 10));
    const auto colon = s.find(':');
    if (colon == std::string::npos) {
        if (!digits(s)) return std::nullopt;
        return std::uint32_t(std::strtoul(s.c_str(), nullptr, 10) * kTicksPerGameSecond);
    }
    const std::string m = s.substr(0, colon), sec = s.substr(colon + 1);
    if (!digits(m) || !digits(sec)) return std::nullopt;
    return std::uint32_t((std::strtoul(m.c_str(), nullptr, 10) * 60 + std::strtoul(sec.c_str(), nullptr, 10)) * kTicksPerGameSecond);
}

std::string sideName(int side, const ScriptNames& n) {
    if (side == 8) return tr(n, "any side");
    if (side < 0 || side > 8) return trf(n, "side %s (none)", {num(side + 1)});
    const std::string house = tr(n, kHouseKeys[n.sideHouse[std::size_t(side & 7)] & 7]);
    if (side == n.playerSide) return trf(n, "you (%s)", {house});
    return trf(n, "side %s (%s)", {num(side + 1), house});
}

const char* extendedEventName(int t) {
    switch (t) {
    case 3: return "Leave (destroy everything of a side)";
    case 5: return "Play sound";
    case 12: return "Switch the player's side";
    case 13: return "Hide map";
    case 21: return "Play music";
    case 22: return "Damage tiles";
    case 23: return "Add unit";
    case 24: return "Add building";
    case 25: return "Add bullet";
    case 26: return "Add explosion";
    case 27: return "Add crate";
    case 28: return "Add concrete";
    case 29: return "Spice bloom";
    case 30: return "Shake screen";
    case 31: return "Change viewport";
    case 32: return "Change map block";
    case 33: return "Transform tiles";
    case 34: return "Add building destruction";
    case 35: return "Add homing bullet";
    case 36: return "Activate timer";
    case 37: return "Remove message";
    case 38: return "Set message colour";
    case 39: return "Set tooltip";
    case 40: return "Transfer credits";
    case 41: return "Set building upgrades";
    case 42: return "Set starport stock";
    case 43: return "Set starport cost";
    case 44: return "Change starport unit";
    case 46: return "Set AI property";
    case 50: return "Destroy units";
    case 51: return "Damage / heal units";
    case 52: return "Change unit owner";
    case 53: return "Change unit type";
    case 54: return "Set unit flag";
    case 55: return "Set unit property";
    case 56: return "Select units";
    case 57: return "Airlift units";
    case 60: return "Destroy buildings";
    case 61: return "Damage / heal buildings";
    case 62: return "Change building owner";
    case 63: return "Change building type";
    case 64: return "Set building flag";
    case 65: return "Set building property";
    case 66: return "Select buildings";
    case 70: return "Remove crate";
    case 74: return "Change tile";
    case 75: return "Set tile attribute";
    case 76: return "Set tile property";
    case 77: return "Reveal tile";
    case 78: return "Hide tile";
    case 80: return "Order: move";
    case 81: return "Order: dock";
    case 83: return "Order: repair unit";
    case 84: return "Order: attack unit";
    case 85: return "Order: attack building";
    case 86: return "Order: attack tile";
    case 87: return "Order: guard";
    case 88: return "Order: scatter";
    case 89: return "Order: retreat";
    case 90: return "Order: deploy";
    case 93: return "Order: set primary";
    case 95: return "Order: sell";
    case 96: return "Order: stop";
    case 97: return "Order: pick building";
    case 98: return "Order: cancel building";
    case 99: return "Order: place building";
    case 100: return "Order: pick unit";
    case 101: return "Order: cancel unit";
    case 102: case 103: case 104: case 105: return "Order: starport";
    case 106: case 107: return "Order: upgrade";
    case 108: return "Order: special weapon";
    case 120: return "Set variable";
    case 121: return "Get variable";
    case 125: return "Random value";
    case 160: return "Get game ticks";
    case 161: return "Get my side";
    case 162: return "Get difficulty";
    case 233: return "Callable block start";
    case 234: return "Hook block start";
    case 235: return "Execute block";
    case 236: return "Exit from block";
    case 237: return "If";
    case 238: return "Else if";
    case 239: return "Else";
    case 251: return "Break loop";
    case 252: return "Continue loop";
    case 253: return "End";
    default: break;
    }
    if (t >= 130 && t <= 138) return "Count objects";
    if (t >= 240 && t <= 250) return "Loop";
    return "";
}

const char* extendedConditionName(int t) {
    switch (t) {
    case 10: return "Random chance";
    case 11: return "Random interval";
    case 12: return "Diplomacy";
    case 13: return "Difficulty";
    case 14: return "Check units";
    case 15: return "Check buildings";
    case 16: return "Check crates";
    case 17: return "Check tiles";
    case 18: return "Spice in area";
    case 19: return "Damage in area";
    case 20: return "Power";
    case 21: return "Building upgrades";
    case 22: return "Starport stock";
    case 23: return "Starport cost";
    case 24: return "Starport pick";
    case 25: return "Starport delivery";
    case 27: return "Building queue";
    case 28: return "Unit queue";
    case 29: return "Upgrade queue";
    case 30: return "Spice harvested";
    case 31: return "Units built";
    case 32: return "Buildings built";
    case 33: return "Units lost";
    case 34: return "Buildings lost";
    case 35: return "Units killed";
    case 36: return "Buildings killed";
    case 37: return "Side property";
    case 38: return "AI property";
    case 39: return "Memory value";
    case 40: return "Variable value";
    case 41: return "Variable changed";
    default: return "";
    }
}

std::string describeCondition(const CondRaw& raw, int index, const ScriptNames& n) {
    ConditionView c{const_cast<CondRaw&>(raw)};
    const std::string side = sideName(c.side(), n);
    switch (c.type()) {
    case BuildingExists: return trf(n, "%s has a %s", {side, buildingName(n, c.arg1())});
    case UnitExists: return trf(n, "%s has a %s", {side, unitName(n, c.arg2())});
    case Interval:
        return trf(n, "every %s after a wait of %s (%s times)", {formatGameTime(c.val2()), formatGameTime(c.val1()), num(c.value())});
    case Timer:
        switch (c.arg2()) {
        case 0: return trf(n, "the game time is past %s", {formatGameTime(c.val2())});
        case 1: return trf(n, "the game time is before %s", {formatGameTime(c.val2())});
        case 2: return trf(n, "the game time reaches %s", {formatGameTime(c.val2())});
        case 3: return trf(n, "every %s of game time", {formatGameTime(c.val2())});
        default: return trf(n, "timer with unknown comparison %s", {num(c.arg2())});
        }
    case Casualties: {
        char buf[32];
        std::snprintf(buf, sizeof buf, "%.2f", double(c.ratio()));
        return trf(n, "%s has lost more than %s units (loss ratio above %s)", {side, num(c.value()), buf});
    }
    case BaseDestroyed: return trf(n, "%s has no buildings left", {side});
    case UnitsDestroyed: return trf(n, "%s has no units left", {side});
    case TileRevealed: return trf(n, "the player sees the tile at %s (%s times)", {pos(c.x(), c.y()), num(c.value())});
    case SpiceHarvested: return trf(n, "the player has at least %s credits", {num(c.value())});
    case Flag: return trf(n, "flag #%s is on", {num(index)});
    case CheckUnits:
    case CheckBuildings: {
        const bool units = c.type() == CheckUnits;
        // Only the simple form (a rectangle and no other criteria) has a sentence; the rest stays generic.
        bool simple = c.areaUsed() && (raw[4] & 0xF2) == 0 && raw[5] == 0;
        for (int i = 8; i < 24; ++i) simple = simple && raw[std::size_t(i)] == 0;
        if (simple) {
            const std::string area = pos(c.areaX0(), c.areaY0()) + " - " + pos(c.areaX1(), c.areaY1());
            return trf(n, units ? (c.exactly() ? "%s has exactly %s units in the area %s" : "%s has at least %s units in the area %s")
                                : (c.exactly() ? "%s has exactly %s buildings in the area %s" : "%s has at least %s buildings in the area %s"),
                       {side, num(c.areaAmount()), area});
        }
        break;
    }
    default: break;
    }
    const char* name = extendedConditionName(c.type());
    return trf(n, "community condition %s (%s), side %s", {num(c.type()), *name ? std::string(name) : tr(n, "unknown"), num(c.side())});
}

std::string describeAction(const EventRaw& raw, const ScriptNames& n) {
    const EventView e = ConstEventView{raw}.v();
    const std::string side = sideName(e.side(), n);
    static const char* const kDeploy[] = {"then guard", "then attack", "then retreat", "then stay"};
    static const char* const kRelation[] = {"an ally", "an enemy", "neutral"};
    switch (e.type()) {
    case Reinforcement: {
        std::string s = trf(n, "reinforcements for %s arrive by carryall at %s: %s", {side, pos(e.x(), e.y()), unitList(n, e.units())});
        if (e.arg4() < 4) s += " (" + tr(n, kDeploy[e.arg4()]) + ")";
        return s;
    }
    case StarportDelivery: return trf(n, "a frigate brings %s to the starport of %s", {unitList(n, e.units()), side});
    case Allegiance:
        return trf(n, "%s becomes %s of %s", {side, e.arg3() < 3 ? tr(n, kRelation[e.arg3()]) : num(e.arg3()), sideName(e.arg2(), n)});
    case Berserk: return trf(n, "the computer player of %s goes berserk", {side});
    case SetBuildRate: return trf(n, "the unit build rate of %s becomes %s", {side, num(e.value())});
    case SetAttackRate: return trf(n, "the building attack rate of %s becomes %s", {side, num(e.value())});
    case SetCash: return trf(n, "the starting credits of %s become %s", {side, num(e.value())});
    case SetTech: return trf(n, "the tech level of %s becomes %s", {side, num(e.value())});
    case Win: return tr(n, "the player wins the mission");
    case Lose: return tr(n, "the player loses the mission");
    case RevealMap: return trf(n, "reveal the map around %s (radius %s)", {pos(e.x(), e.y()), num(e.amount())});
    case SetTimer: return trf(n, "show the mission timer counting down from %s", {formatGameTime(e.value())});
    case HideTimer: return tr(n, "hide the mission timer");
    case ShowMessage: {
        const std::string text = n.message ? n.message(e.messageId()) : std::string();
        if (text.empty()) return trf(n, "show message %s (text of the game's table)", {num(e.messageId())});
        return trf(n, "show the message \"%s\"", {text});
    }
    case UnitSpawn: return trf(n, "%s appear for %s near %s", {unitList(n, e.units()), side, pos(e.x(), e.y())});
    case SetFlag: return trf(n, e.value() ? "turn flag #%s on" : "turn flag #%s off", {num(e.side())});
    case Nothing: return tr(n, "do nothing");
    default: break;
    }
    const char* name = extendedEventName(e.type());
    return trf(n, "community event %s (%s), side %s", {num(e.type()), *name ? std::string(name) : tr(n, "unknown"), num(e.side())});
}

std::string describeRule(const MissionScript& s, int ei, const ScriptNames& n) {
    if (ei < 0 || ei >= int(s.events.size())) return {};
    const EventView e = ConstEventView{s.events[std::size_t(ei)]}.v();
    const std::string action = describeAction(s.events[std::size_t(ei)], n);
    const auto cs = e.conditions();
    std::string out;
    if (cs.empty()) {
        out = trf(n, "Every tick: %s", {action});
    } else {
        const bool any = s.extended && (e.flags() & 4);
        std::string when;
        for (std::size_t k = 0; k < cs.size(); ++k) {
            if (k) when += tr(n, any ? " or " : " and ");
            const auto [ci, neg] = cs[k];
            std::string c = ci < int(s.conditions.size()) ? describeCondition(s.conditions[std::size_t(ci)], ci, n)
                                                          : trf(n, "missing condition #%s", {num(ci)});
            when += neg ? trf(n, "NOT %s", {c}) : c;
        }
        out = trf(n, "When %s: %s", {when, action});
    }
    if (s.extended && (e.flags() & 1)) out += " " + tr(n, "(once)");
    if (s.extended && (e.flags() & 2)) out += " " + tr(n, "(blocked)");
    return out;
}

// ---- markers ------------------------------------------------------------------------------------------------

std::vector<ScriptMarker> scriptMarkers(const MissionScript& s) {
    std::vector<ScriptMarker> out;
    for (std::size_t i = 0; i < s.events.size(); ++i) {
        const EventView e = ConstEventView{s.events[i]}.v();
        const std::string label = "E" + std::to_string(i + 1);
        if (e.type() == Reinforcement || e.type() == UnitSpawn) out.push_back({ScriptMarker::Point, true, int(i), e.x(), e.y(), 1, 1, label});
        else if (e.type() == RevealMap) out.push_back({ScriptMarker::Circle, true, int(i), e.x(), e.y(), e.amount(), e.amount(), label});
    }
    for (std::size_t i = 0; i < s.conditions.size(); ++i) {
        ConditionView c{const_cast<CondRaw&>(s.conditions[i])};
        const std::string label = "C" + std::to_string(i);
        if (c.type() == TileRevealed) out.push_back({ScriptMarker::Tile, false, int(i), c.x(), c.y(), 1, 1, label});
        else if ((c.type() == CheckUnits || c.type() == CheckBuildings) && c.areaUsed())
            out.push_back({ScriptMarker::Area, false, int(i), c.areaX0(), c.areaY0(), c.areaX1() - c.areaX0() + 1, c.areaY1() - c.areaY0() + 1, label});
    }
    return out;
}

// ---- checks -------------------------------------------------------------------------------------------------

std::vector<ScriptIssue> checkScript(const ScriptCheckInput& in) {
    std::vector<ScriptIssue> out;
    if (!in.script) return out;
    const MissionScript& s = *in.script;
    auto add = [&](bool error, const char* text, std::vector<std::string> args = {}, int x = -1, int y = -1, int w = 1, int h = 1) {
        ScriptIssue i;
        i.error = error;
        i.text = text;
        i.args = std::move(args);
        if (x >= 0) i.located = true, i.x = x, i.y = y, i.w = w, i.h = h;
        out.push_back(std::move(i));
    };
    auto inside = [&](int x, int y) { return x >= 0 && y >= 0 && x < in.mapW && y < in.mapH; };
    const int nc = int(s.conditions.size());
    if (!s.extended && (int(s.events.size()) > formats::kMisOrigEvents || nc > formats::kMisOrigConditions))
        add(true, "The original game holds 64 events and 48 conditions; this mission has %s and %s.",
            {std::to_string(s.events.size()), std::to_string(nc)});
    // Which flags some event turns on (a flag that starts off and is never turned on never becomes true).
    std::vector<bool> flagSet(std::size_t(std::max(nc, 0)), false);
    for (const EventRaw& raw : s.events) {
        const EventView e = ConstEventView{raw}.v();
        if (e.type() == SetFlag && e.value() != 0 && e.side() < nc) flagSet[std::size_t(e.side())] = true;
    }
    auto sideMissing = [&](int side) { return side >= 0 && side < 8 && side != in.playerSide && !((in.sidesWithObjects >> side) & 1); };
    bool winReachable = false, anyWin = false;
    for (std::size_t i = 0; i < s.events.size(); ++i) {
        const EventView e = ConstEventView{s.events[i]}.v();
        const std::string no = std::to_string(i + 1);
        const int t = e.type();
        if (!s.extended && !originalEventType(t)) add(true, "Event %s has a type the original game does not know (%s).", {no, std::to_string(t)});
        const bool sided = t == Reinforcement || t == StarportDelivery || t == Allegiance || t == Berserk || t == SetBuildRate ||
                           t == SetAttackRate || t == SetCash || t == SetTech || t == UnitSpawn;
        if (sided && e.side() > 7) add(true, "Event %s names a side that does not exist (%s).", {no, std::to_string(e.side() + 1)});
        if (t == Allegiance && e.arg2() > 7) add(true, "Event %s names a side that does not exist (%s).", {no, std::to_string(e.arg2() + 1)});
        if ((t == Berserk || t == SetBuildRate || t == SetAttackRate || t == Allegiance) && sideMissing(e.side()))
            add(false, "Event %s is about side %s, which has nothing on the map.", {no, std::to_string(e.side() + 1)});
        if (t == Reinforcement || t == UnitSpawn || t == RevealMap) {
            if (!inside(e.x(), e.y())) add(true, "Event %s points outside the map.", {no});
        }
        if (t == Reinforcement || t == StarportDelivery || t == UnitSpawn) {
            if (e.amount() == 0) add(false, "Event %s delivers no units.", {no});
            for (int u : e.units())
                if (in.unitTypes > 0 && u >= in.unitTypes) {
                    add(true, "Event %s names a unit type that does not exist (%s).", {no, std::to_string(u)});
                    break;
                }
        }
        if (t == RevealMap && e.amount() > 7) add(true, "Event %s reveals with a radius above 7 (the original game stops).", {no});
        if (t == SetFlag && e.side() >= nc) add(true, "Event %s sets flag #%s, which does not exist.", {no, std::to_string(e.side())});
        if (t == SetFlag && e.side() < nc && ConditionView{const_cast<CondRaw&>(s.conditions[std::size_t(e.side())])}.type() != Flag)
            add(false, "Event %s sets the value of condition #%s, which is not a flag.", {no, std::to_string(e.side())});
        if (t == ShowMessage && in.hasMessage && !in.hasMessage(e.messageId()))
            add(false, "Event %s shows message %s, which has no text of the mission: the game's own text %s is shown.",
                {no, std::to_string(e.messageId()), std::to_string(e.messageId())});
        bool reachable = true;
        for (auto [ci, neg] : e.conditions()) {
            if (ci >= nc) {
                add(true, "Event %s uses condition #%s, which does not exist.", {no, std::to_string(ci)});
                reachable = false;
                continue;
            }
            ConditionView c{const_cast<CondRaw&>(s.conditions[std::size_t(ci)])};
            if (c.type() == Flag && !neg && c.value() == 0 && !flagSet[std::size_t(ci)]) {
                add(false, "Event %s waits for flag #%s, which starts off and no event turns on.", {no, std::to_string(ci)});
                reachable = false;
            }
            if (t == Win && !neg && (c.type() == BaseDestroyed || c.type() == UnitsDestroyed) && c.side() == in.playerSide) {
                add(false, "Event %s (win) needs the player's own side destroyed.", {no});
                reachable = false;
            }
            if (!neg && (c.type() == BaseDestroyed || c.type() == UnitsDestroyed || c.type() == BuildingExists || c.type() == UnitExists) &&
                c.side() > 7)
                add(true, "Condition #%s names a side that does not exist (%s).", {std::to_string(ci), std::to_string(c.side() + 1)});
        }
        if (t == Win) {
            anyWin = true;
            winReachable = winReachable || reachable;
            if (e.conditionCount() == 0) add(false, "Event %s wins the mission at once (it has no conditions).", {no});
        }
        if (t == Lose && e.conditionCount() == 0) add(false, "Event %s loses the mission at once (it has no conditions).", {no});
        const bool once = s.extended && (e.flags() & 1);  // (community format: runs once, then blocks itself)
        if ((t == Reinforcement || t == StarportDelivery || t == UnitSpawn || t == ShowMessage) && e.conditionCount() == 0 && !once)
            add(false, "Event %s has no conditions: it happens on every tick.", {no});
    }
    if (anyWin && !winReachable) add(false, "No win event can happen: the mission cannot be won.");
    for (int ci = 0; ci < nc; ++ci) {
        ConditionView c{const_cast<CondRaw&>(s.conditions[std::size_t(ci)])};
        const std::string no = std::to_string(ci);
        if (!s.extended && !originalConditionType(c.type()))
            add(true, "Condition #%s has a type the original game does not know (%s).", {no, std::to_string(c.type())});
        if (c.type() == TileRevealed && !inside(c.x(), c.y())) add(true, "Condition #%s points outside the map.", {no});
        if (c.type() == TileRevealed && inside(c.x(), c.y())) {
            // (located: the issue list jumps there)
        }
        if ((c.type() == CheckUnits || c.type() == CheckBuildings) && c.areaUsed() && (!inside(c.areaX0(), c.areaY0()) || !inside(c.areaX1(), c.areaY1())))
            add(true, "Condition #%s has an area outside the map.", {no}, std::max(0, c.areaX0()), std::max(0, c.areaY0()));
        if ((c.type() == BaseDestroyed || c.type() == UnitsDestroyed) && sideMissing(c.side()))
            add(false, "Condition #%s is about side %s, which has nothing on the map (it is true from the start).", {no, std::to_string(c.side() + 1)});
        if (c.type() == Timer && c.arg2() == 3 && c.val2() == 0) add(true, "Condition #%s repeats every 0 ticks (the original game stops).", {no});
        if (c.type() == BuildingExists && in.buildingTypes > 0 && c.arg1() >= in.buildingTypes)
            add(true, "Condition #%s names a building type that does not exist (%s).", {no, std::to_string(c.arg1())});
        if (c.type() == UnitExists && in.unitTypes > 0 && c.arg2() >= in.unitTypes)
            add(true, "Condition #%s names a unit type that does not exist (%s).", {no, std::to_string(c.arg2())});
    }
    return out;
}

}  // namespace d2k::editor
