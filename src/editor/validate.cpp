#include "editor/validate.hpp"

#include "editor/mission_script.hpp"

#include <algorithm>
#include <cstdlib>
#include <array>
#include <queue>
#include <string>

namespace d2k::editor {

namespace {
void add(ValidationResult& r, Issue::Severity s, const char* text, std::vector<std::string> args = {}, int x = -1, int y = -1,
         int w = 1, int h = 1) {
    Issue i;
    i.severity = s;
    i.text = text;
    i.args = std::move(args);
    i.located = x >= 0;
    i.x = x, i.y = y, i.w = w, i.h = h;
    if (s == Issue::Error) ++r.errors;
    if (s == Issue::Warning) ++r.warnings;
    r.issues.push_back(std::move(i));
}
std::string num(long v) { return std::to_string(v); }
int houseOf(const MapDocument& d, int side) { return d.hasMissionFile() ? d.mission().house(side) & 7 : side & 7; }

// The template of a unit / building object for its side's house (-1 none).
int templateOf(const MapObject& o, const MapDocument& d, const formats::Templates& t) {
    if (o.flags & object_flags::kExplicitType) return o.type;
    const int side = o.owner.kind == Owner::Side ? o.owner.index & 7 : 0;
    const int house = houseOf(d, side);
    if (o.kind == ObjectKind::Building) return o.type < formats::kMaxBuildingTypes ? t.buildingHouseVersion[o.type][house] : -1;
    return o.type < formats::kMaxUnitTypes ? t.unitHouseVersion[o.type][house] : -1;
}
}  // namespace

bool canDeployAt(const MapDocument& d, const TilesetKit& kit, int x, int y) {
    // The MCV deploys a 3 x 3 construction yard around its cell; not in the top rows, not in the last row / column
    // (generator spec 6.10 "deploy"). The game puts the MCV on the nearest free cell, so a deploy on the flag or on
    // one of its 8 neighbours counts (two original maps need the neighbour).
    auto fits = [&](int cx, int cy) {
        if (cy < 2 || cx < 1 || cx >= d.width() - 2 || cy >= d.height() - 2) return false;
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx)
                if (!kit.buildable(d.cell(cx + dx, cy + dy).tile)) return false;
        return true;
    };
    for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx)
            if (fits(x + dx, y + dy)) return true;
    return false;
}

int roomAt(const MapDocument& d, const TilesetKit& kit, int sx, int sy, bool* hasBlock) {
    const int W = d.width(), H = d.height();
    if (hasBlock) *hasBlock = false;
    if (!d.inside(sx, sy)) return 0;
    std::vector<std::uint8_t> seen(std::size_t(W) * std::size_t(H), 0);
    // Start from the nearest buildable cell within 2 (the flag may sit on the edge of the rock).
    int bx = -1, by = -1;
    for (int r = 0; r <= 2 && bx < 0; ++r)
        for (int dy = -r; dy <= r && bx < 0; ++dy)
            for (int dx = -r; dx <= r && bx < 0; ++dx)
                if (d.inside(sx + dx, sy + dy) && kit.buildable(d.cell(sx + dx, sy + dy).tile)) bx = sx + dx, by = sy + dy;
    if (bx < 0) return 0;
    std::queue<std::pair<int, int>> q;
    q.push({bx, by});
    seen[std::size_t(by) * std::size_t(W) + std::size_t(bx)] = 1;
    int n = 0;
    while (!q.empty()) {
        auto [x, y] = q.front();
        q.pop();
        ++n;
        static const int dd[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        for (const auto& s : dd) {
            const int nx = x + s[0], ny = y + s[1];
            if (!d.inside(nx, ny)) continue;
            std::uint8_t& v = seen[std::size_t(ny) * std::size_t(W) + std::size_t(nx)];
            if (v || !kit.buildable(d.cell(nx, ny).tile)) continue;
            v = 1;
            q.push({nx, ny});
        }
    }
    if (hasBlock) {
        // A 6 x 6 block of the room: summed-area table over the region.
        std::vector<int> sum(std::size_t(W + 1) * std::size_t(H + 1), 0);
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x)
                sum[std::size_t(y + 1) * std::size_t(W + 1) + std::size_t(x + 1)] = seen[std::size_t(y) * std::size_t(W) + std::size_t(x)] +
                    sum[std::size_t(y) * std::size_t(W + 1) + std::size_t(x + 1)] + sum[std::size_t(y + 1) * std::size_t(W + 1) + std::size_t(x)] -
                    sum[std::size_t(y) * std::size_t(W + 1) + std::size_t(x)];
        const int k = kRoomBlock;
        for (int y = 0; y + k <= H && !*hasBlock; ++y)
            for (int x = 0; x + k <= W && !*hasBlock; ++x) {
                const int s = sum[std::size_t(y + k) * std::size_t(W + 1) + std::size_t(x + k)] - sum[std::size_t(y) * std::size_t(W + 1) + std::size_t(x + k)] -
                              sum[std::size_t(y + k) * std::size_t(W + 1) + std::size_t(x)] + sum[std::size_t(y) * std::size_t(W + 1) + std::size_t(x)];
                if (s == k * k) *hasBlock = true;
            }
    }
    return n;
}

bool startsConnected(const MapDocument& d, const TilesetKit& kit) {
    std::vector<std::pair<int, int>> starts;
    for (const MapObject& o : d.objects())
        if (o.kind == ObjectKind::Start) starts.push_back({o.x, o.y});
    if (starts.size() < 2) return true;
    const int W = d.width(), H = d.height();
    std::vector<std::uint8_t> seen(std::size_t(W) * std::size_t(H), 0);
    std::queue<std::pair<int, int>> q;
    q.push(starts[0]);
    seen[std::size_t(starts[0].second) * std::size_t(W) + std::size_t(starts[0].first)] = 1;
    while (!q.empty()) {
        auto [x, y] = q.front();
        q.pop();
        static const int dd[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        for (const auto& s : dd) {
            const int nx = x + s[0], ny = y + s[1];
            if (!d.inside(nx, ny)) continue;
            std::uint8_t& v = seen[std::size_t(ny) * std::size_t(W) + std::size_t(nx)];
            if (v || !kit.drivable(d.cell(nx, ny).tile)) continue;
            v = 1;
            q.push({nx, ny});
        }
    }
    for (const auto& [x, y] : starts)
        if (!seen[std::size_t(y) * std::size_t(W) + std::size_t(x)]) return false;
    return true;
}

ValidationResult validate(const ValidationInput& in, bool full) {
    ValidationResult r;
    const MapDocument& d = *in.doc;
    const TilesetKit& kit = *in.kit;
    const bool skirmish = d.kind() == MapKind::Skirmish;
    // 7: size.
    if (d.width() > in.maxSide || d.height() > in.maxSide)
        add(r, Issue::Error, "This map is larger than %s x %s, which this version can save.", {num(in.maxSide), num(in.maxSide)});
    // 6: tiles outside the tileset.
    for (int y = 0; y < d.height(); ++y)
        for (int x = 0; x < d.width(); ++x)
            if ((d.cell(x, y).tile & 0x0FFF) >= kit.tileCount()) {
                add(r, Issue::Error, "Tile %s is not in the tileset.", {num(d.cell(x, y).tile & 0x0FFF)}, x, y);
                y = d.height();
                break;
            }
    // Objects.
    int starts = 0, blooms = 0, units = 0, buildings = 0;
    std::array<int, 8> perSide{};
    std::vector<std::uint8_t> solid(std::size_t(d.width()) * std::size_t(d.height()), 0);
    for (const MapObject& o : d.objects()) {
        const std::uint16_t tile = d.cell(o.x, o.y).tile;
        if (o.owner.kind == Owner::Side) ++perSide[o.owner.index & 7];
        switch (o.kind) {
        case ObjectKind::Start: ++starts; break;
        case ObjectKind::Bloom:
            ++blooms;
            [[fallthrough]];
        case ObjectKind::WormSpot:
            if (!kit.sand(tile))
                add(r, Issue::Error, o.kind == ObjectKind::Bloom ? "A spice bloom is not on sand." : "A worm spot is not on sand.", {}, o.x, o.y);
            break;
        case ObjectKind::Unit: {
            ++units;
            bool infantry = false;
            if (in.templates) {
                const int t = templateOf(o, d, *in.templates);
                if (t < 0) add(r, Issue::Error, "A unit has no version for its side's house.", {}, o.x, o.y);
                else infantry = in.templates->bin.units[t].isInfantry != 0;
            }
            if (infantry ? !kit.walkable(tile) : !kit.drivable(tile)) add(r, Issue::Error, "A unit stands on a cell it cannot use.", {}, o.x, o.y);
            break;
        }
        case ObjectKind::Building: {
            ++buildings;
            if (!in.templates) break;
            const int t = templateOf(o, d, *in.templates);
            if (t < 0) {
                add(r, Issue::Error, "A building has no version for its side's house.", {}, o.x, o.y);
                break;
            }
            const std::uint32_t mask = in.templates->bin.buildings[t].tilesOccupiedAll;
            for (int by = 0; by < 4; ++by)
                for (int bx = 0; bx < 4; ++bx) {
                    if (!(mask & (1u << (by * 4 + bx)))) continue;
                    const int cx = o.x + bx, cy = o.y + by;
                    if (!d.inside(cx, cy)) {
                        add(r, Issue::Error, "A building reaches over the edge of the map.", {}, o.x, o.y, 4, 4);
                        by = 4;
                        break;
                    }
                    std::uint8_t& s = solid[std::size_t(cy) * std::size_t(d.width()) + std::size_t(cx)];
                    if (s) add(r, Issue::Error, "Two buildings overlap.", {}, cx, cy);
                    s = 1;
                }
            break;
        }
        case ObjectKind::Opaque: add(r, Issue::Note, "An object of unknown meaning is kept as it is.", {}, o.x, o.y); break;
        default: break;
        }
    }
    for (int s = 0; s < 8; ++s)
        if (perSide[std::size_t(s)] > 1000) add(r, Issue::Error, "Side %s has more than 1000 objects.", {num(s + 1)});
    if (blooms > 30) add(r, Issue::Warning, "More than 30 spice blooms: the original game keeps only 30.");
    // 1 / 4 / 5: skirmish and mission rules.
    if (skirmish) {
        if (starts < 2 || starts > 8) add(r, Issue::Error, "A skirmish map needs 2 to 8 start positions (it has %s).", {num(starts)});
        if (d.hasMissionFile() && d.mission().usedEvents() > 0)
            add(r, Issue::Warning, "A skirmish map has mission events: a skirmish ignores them.");
        if (units + buildings > 0) add(r, Issue::Warning, "Units and buildings are only placed in missions, not in a skirmish.");
    } else {
        const int me = std::max(0, std::atoi(d.ini().get("Basic", "SideId", "0").c_str())) & 7;
        if (perSide[std::size_t(me)] == 0) add(r, Issue::Error, "The player's side has no units or buildings.");
        bool other = false;
        for (int s = 0; s < 8; ++s) other |= s != me && perSide[std::size_t(s)] > 0;
        if (!other) add(r, Issue::Warning, "No other side has units or buildings.");
        bool win = false, fail = false;
        if (d.hasMissionFile()) {
            const formats::MisFile m = d.mission().parsed();
            const auto& ev = m.extended ? m.extEvents : m.events;
            for (const auto& e : ev) {
                win |= e[13] == 10;
                fail |= e[13] == 11;
            }
        }
        if (!win) add(r, Issue::Warning, "The mission has no Win event: it cannot be won.");
        if (!fail) add(r, Issue::Warning, "The mission has no Fail event: it cannot be lost.");
        // The mission layer's checks (mission_script.cpp): references, places, sides, reachable win.
        if (d.hasMissionFile()) {
            const MissionScript script = readScript(d.mission());
            ScriptCheckInput ci;
            ci.script = &script;
            ci.mapW = d.width();
            ci.mapH = d.height();
            ci.playerSide = me;
            for (int s = 0; s < 8; ++s)
                if (perSide[std::size_t(s)] > 0) ci.sidesWithObjects |= std::uint8_t(1u << s);
            if (in.templates) {
                ci.unitTypes = in.templates->bin.unitCount;
                ci.buildingTypes = in.templates->bin.buildingCount;
            }
            ci.hasMessage = [&d](std::uint32_t id) { return !messageText(d.ini(), id).empty(); };
            for (const ScriptIssue& si : checkScript(ci)) {
                Issue i;
                i.severity = si.error ? Issue::Error : Issue::Warning;
                i.text = si.text;
                i.args = si.args;
                i.located = si.located;
                i.x = si.x, i.y = si.y, i.w = si.w, i.h = si.h;
                r.issues.push_back(std::move(i));
                (si.error ? r.errors : r.warnings) += 1;
            }
            if (script.extended)
                add(r, Issue::Note, "The mission uses the community patch format: it plays in OpenD2K and in the patched game (Gruntmods), not in the original 1.06.");
        }
    }
    // Shared playability rows (skirmish maps).
    if (skirmish && full && starts >= 2) {
        for (const MapObject& o : d.objects()) {
            if (o.kind != ObjectKind::Start) continue;
            if (!canDeployAt(d, kit, o.x, o.y)) add(r, Issue::Error, "The base cannot be deployed at this start position.", {}, o.x - 1, o.y - 1, 3, 3);
            bool block = false;
            const int room = roomAt(d, kit, o.x, o.y, &block);
            if (room < kMinRoomCells || !block)
                add(r, Issue::Warning, "Little room to build at this start position (%s cells).", {num(room)}, o.x, o.y);
        }
        if (!startsConnected(d, kit)) add(r, Issue::Error, "Not every start position can be reached by vehicles from the others.");
    }
    // 8: where it works.
    if (d.format() == FileFormat::Classic) {
        bool tileBits = false, community = false;
        for (const CellData& c : d.cells()) tileBits |= (c.tile & 0xF000) != 0;
        for (const MapObject& o : d.objects()) community |= (o.flags & object_flags::kExplicitType) != 0;
        if (skirmish && starts != 8) add(r, Issue::Note, "The original game needs exactly 8 start positions on a multiplayer map.");
        if (skirmish && d.tileset() != "BLOXBGBS" && d.tileset() != "Bloxbgbs" && d.tileset() != "bloxbgbs")
            add(r, Issue::Note, "The original game plays skirmish maps on the BLOXBGBS tileset only.");
        if (community) add(r, Issue::Note, "Some objects use the community patch encoding (OpenD2K and the patched game only).");
        if (tileBits) add(r, Issue::Note, "Some cells carry community-patch tile bits (spice or concrete in the tile).");
    } else {
        add(r, Issue::Note, "Maps larger than 128 x 128 play in OpenD2K only.");
    }
    return r;
}

}  // namespace d2k::editor
