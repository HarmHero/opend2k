// Ready bases (start_kit.hpp): the kit tables and the placer. Deterministic: no random number is drawn; positions follow
// from the start position, the map and the rules data only, so every start (and every peer) gets the same layout rule.

#include "game/start_kit.hpp"

#include "game/world.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <string_view>
#include <vector>

namespace d2k::game {

namespace {

constexpr KitEntry kOutpost[] = {
    {"construction_yard", KitRole::Building, 1},
    {"wind_trap", KitRole::Power, 1},
    {"refinery", KitRole::Building, 1},
};
constexpr KitEntry kBase[] = {
    {"construction_yard", KitRole::Building, 1},
    {"wind_trap", KitRole::Power, 1},
    {"refinery", KitRole::Building, 1},
    {"light_factory", KitRole::Building, 1},
    {"barracks", KitRole::Building, 1},
};
// A developed base (the owner, 2026-12-18): power for everything, two refineries and silos, the factories, radar, repair
// pad, the high-tech buildings and the house palace where tech level and house allow, and defences towards the
// approaches with walls beside them.
constexpr KitEntry kFull[] = {
    {"construction_yard", KitRole::Building, 1},
    {"wind_trap", KitRole::Power, 2},
    {"refinery", KitRole::Building, 2},
    {"barracks", KitRole::Building, 1},
    {"light_factory", KitRole::Building, 1},
    {"silo", KitRole::Building, 2},
    {"outpost", KitRole::Building, 1},
    {"heavy_factory", KitRole::Building, 1},
    {"repair_pad", KitRole::Building, 1},
    {"high_tech_factory", KitRole::Building, 1},
    {"at_high_tech_factory", KitRole::Building, 1},
    {"star_port", KitRole::Building, 1},
    {"research_centre", KitRole::Building, 1},
    {"atreides_palace", KitRole::Building, 1},
    {"harkonnen_palace", KitRole::Building, 1},
    {"ordos_palace", KitRole::Building, 1},
    {"imperial_palace", KitRole::Building, 1},
    {"large_gun_turret", KitRole::Defence, 3},
    {"medium_gun_turret", KitRole::Defence, 3},
    {"wall", KitRole::Wall, 2},
};
constexpr KitLevel kLevels[kStartKitLevels] = {
    {"MCV + army", {}},  // the original start (default)
    {"Outpost", kOutpost},
    {"Base", kBase},
    {"Full base", kFull},
};

int groupByName(const formats::Templates& t, std::string_view name) {
    const int n = std::min<int>(t.bin.buildingGroupCount, formats::kMaxBuildingTypes);
    for (int g = 0; g < n; ++g) {
        const char* s = t.bin.buildingGroupNames[g];
        const std::string_view v(s, strnlen(s, sizeof t.bin.buildingGroupNames[g]));
        if (v.size() != name.size()) continue;
        bool same = true;  // names compare without case (the data writes them in upper case)
        for (std::size_t i = 0; i < v.size() && same; ++i) same = std::tolower(static_cast<unsigned char>(v[i])) == name[i];
        if (same) return g;
    }
    return -1;
}

}  // namespace

const KitLevel& startKit(int level) { return kLevels[level >= 0 && level < kStartKitLevels ? level : 0]; }

// See world.hpp. Returns true when a construction yard was placed (the side then gets no MCV).
bool World::placeStartKit(int side, int sx, int sy, int level, int techLevel) {
    if (level <= 0 || level >= kStartKitLevels || !rules_.templates) return false;
    const formats::Templates& T = *rules_.templates;
    const auto& B = T.bin;
    const int house = sides_[std::size_t(side)].house;
    const int radius = level >= 3 ? 16 : 10;
    std::vector<std::uint32_t> housesOf(formats::kMaxBuildingTypes, 0);  // houses of the kit buildings per group
    int power = 0;                                                       // consumption - production so far
    bool yard = false;
    std::vector<std::array<int, 4>> placed;  // x, y, w, h of kit buildings (a free cell between them)
    // Directions of the approaches: the nearest other start, then the map centre.
    int ax = width_ / 2 - sx, ay = height_ / 2 - sy;
    {
        long best = -1;
        for (const auto& s : spawnLocations_) {
            const long dx = s[0] - sx, dy = s[1] - sy, d = dx * dx + dy * dy;
            if (d > 0 && (best < 0 || d < best)) best = d, ax = int(dx), ay = int(dy);
        }
    }
    const int cx = width_ / 2 - sx, cy = height_ / 2 - sy;

    auto footprint = [&](int type, int& w, int& h) {
        const std::uint32_t m = B.buildings[type].tilesOccupiedAll;
        w = h = 0;
        for (int r = 0; r < 4; ++r)
            for (int c = 0; c < 4; ++c)
                if (m & (1u << (r * 4 + c))) w = std::max(w, c + 1), h = std::max(h, r + 1);
    };
    auto canBuild = [&](int type, bool isYard) {
        const auto& t = B.buildings[type];
        if (isYard) return true;  // the yard replaces the MCV every start has
        if (house == kSkirmishEmperor && t.buildingGroup == group_ids::kHarkonnenPalace) return false;
        if (std::int8_t(t.techLevelBuild) < 0 || techLevel < t.techLevelBuild) return false;
        if (t.prereq1BuildingGroup < 0 || t.prereq1BuildingGroup >= formats::kMaxBuildingTypes) return false;
        if (!(t.prereq1OwnerHouse & housesOf[std::size_t(t.prereq1BuildingGroup)]) || t.prereq1UpgradesNeeded > 0) return false;
        if (t.prereq2BuildingGroup != -1) {
            if (t.prereq2BuildingGroup < 0 || t.prereq2BuildingGroup >= formats::kMaxBuildingTypes) return false;
            if (!(t.prereq2OwnerHouse & housesOf[std::size_t(t.prereq2BuildingGroup)]) || t.prereq2UpgradesNeeded > 0) return false;
        }
        return true;
    };
    auto fits = [&](int type, int x, int y, int gap) {
        int w, h;
        footprint(type, w, h);
        const std::uint32_t m = B.buildings[type].tilesOccupiedAll;
        for (int r = -gap; r < h + gap; ++r)
            for (int c = -gap; c < w + gap; ++c) {
                const int px = x + c, py = y + r;
                const bool inside = r >= 0 && c >= 0 && r < 4 && c < 4 && (m & (1u << (r * 4 + c)));
                if (px < 0 || py < 0 || px >= width_ || py >= height_) {
                    if (inside) return false;
                    continue;
                }
                const std::uint32_t f = cell(px, py).flags;
                if (inside) {
                    if (py < 1 || !(f & cell_flags::kBuildOn) || (f & (cell_flags::kOccupied | cell_flags::kCrate | cell_flags::kWall)))
                        return false;
                } else if (f & (cell_flags::kBuilding | cell_flags::kWall)) {
                    return false;  // keep a lane between buildings
                }
            }
        return true;
    };
    // Candidate top-left cells around a point: by ring, then row, then column.
    auto search = [&](int type, int px, int py, int gap, int maxR, int& ox, int& oy) {
        int w, h;
        footprint(type, w, h);
        for (int r = 0; r <= maxR; ++r)
            for (int dy = -r; dy <= r; ++dy)
                for (int dx = -r; dx <= r; ++dx) {
                    if (std::max(std::abs(dx), std::abs(dy)) != r) continue;
                    const int x = px + dx - w / 2, y = py + dy - h / 2;
                    if (std::abs(x + w / 2 - sx) > radius || std::abs(y + h / 2 - sy) > radius) continue;
                    if (fits(type, x, y, gap)) {
                        ox = x, oy = y;
                        return true;
                    }
                }
        return false;
    };
    auto put = [&](int type, int x, int y) {
        const int idx = addBuilding(side, type, x, y, true);
        if (idx < 0) return false;
        const auto& t = B.buildings[type];
        housesOf[t.buildingGroup % formats::kMaxBuildingTypes] |= t.ownerHouse;
        power += t.powerConsumption;
        int w, h;
        footprint(type, w, h);
        placed.push_back({x, y, w, h});
        return true;
    };
    const int windGroup = groupByName(T, "wind_trap");
    const int windType = windGroup >= 0 ? myVersionOfBuildingFor(windGroup, house) : -1;
    auto placeAt = [&](int type, int px, int py, int gap, int maxR) {
        int x, y;
        return search(type, px, py, gap, maxR, x, y) && put(type, x, y);
    };
    int turretNo = 0;
    for (const KitEntry& e : startKit(level).entries) {
        const int g = groupByName(T, e.group);
        if (g < 0) continue;
        const int type = myVersionOfBuildingFor(g, house);
        if (type < 0 || B.buildings[type].buildingGroup != g) continue;  // no version for this house
        const bool isYard = std::string_view(e.group) == "construction_yard";
        for (int k = 0; k < e.count; ++k) {
            if (!canBuild(type, isYard)) break;
            if (e.role == KitRole::Building || e.role == KitRole::Power) {
                // enough power first (wind traps produce: a negative consumption)
                if (e.role == KitRole::Building && !isYard && windType >= 0 && B.buildings[type].powerConsumption > 0)
                    for (int n = 0; n < 6 && power + B.buildings[type].powerConsumption > 0; ++n)
                        if (!canBuild(windType, false) || !placeAt(windType, sx, sy, 1, radius)) break;
                if (!placeAt(type, sx - (isYard ? 1 : 0), sy, 1, radius)) break;
                if (isYard) yard = true;
            } else if (e.role == KitRole::Defence) {
                // towards the approaches: the nearest other start, the map centre, and the sides between
                static constexpr int kTurn[6][2] = {{0, 0}, {1, 1}, {-1, 1}, {2, 3}, {-2, 3}, {0, 1}};
                const int i = turretNo++ % 6;
                int dx = (i == 1 || i == 3) ? (ax + cx) : (i == 2 || i == 4) ? (ax - ay) : ax;
                int dy = (i == 1 || i == 3) ? (ay + cy) : (i == 2 || i == 4) ? (ay + ax) : ay;
                if (i == 5) dx = cx, dy = cy;
                (void)kTurn;
                const long len = std::max(1L, long(std::max(std::abs(dx), std::abs(dy))));
                const int dist = radius - 3;
                placeAt(type, sx + int(dx * dist / len), sy + int(dy * dist / len), 1, 4);
            } else if (e.role == KitRole::Wall) {
                // walls beside the turrets placed so far (no gap: walls join)
                for (const auto& p : placed) {
                    const auto& tt = B.buildings[std::size_t(0)];
                    (void)tt;
                    if (p[2] != 1 || p[3] != 1) continue;  // turrets are 1 x 1
                    for (const auto& d : {std::array<int, 2>{1, 0}, std::array<int, 2>{-1, 0}, std::array<int, 2>{0, 1}, std::array<int, 2>{0, -1}}) {
                        const int x = p[0] + d[0], y = p[1] + d[1];
                        if (x < 0 || y < 1 || x >= width_ || y >= height_) continue;
                        const std::uint32_t f = cell(x, y).flags;
                        if ((f & cell_flags::kBuildOn) && !(f & (cell_flags::kOccupied | cell_flags::kCrate | cell_flags::kWall)) &&
                            !(f & cell_flags::kBuilding) && canBuild(type, false))
                            addBuilding(side, type, x, y, false);
                    }
                }
                break;  // one pass covers every turret
            }
        }
    }
    return yard;
}

}  // namespace d2k::game
