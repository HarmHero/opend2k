#include "editor/mission_kit.hpp"
#include "editor/editor_core.hpp"
#include "game/start_kit.hpp"
#include "game/world.hpp"

#include <algorithm>
#include <memory>

namespace d2k::editor {
namespace {
// Keep the one-step undo small. The cells never change. Only a basic mission
// may need its own victory conditions updated when a new opponent appears.
class KitCommand final : public Command {
public:
    EditCommand objects{"Start kit"};
    std::unique_ptr<MetaCommand> script;
    const char* label() const override { return objects.label(); }
    CellRect touched() const override { return objects.touched(); }
    std::size_t bytes() const override { return objects.bytes() + (script ? script->bytes() : 0); }
    void apply(MapDocument& d) override {
        objects.apply(d);
        if (script) script->apply(d);
    }
    void revert(MapDocument& d) override {
        if (script) script->revert(d);
        objects.revert(d);
    }
};

}  // namespace

MissionKitPlan planMissionKit(const MapDocument& doc, const EditorServices& svc, int x, int y, int side, int level, int army) {
    MissionKitPlan out;
    if (doc.kind() != MapKind::Mission || !doc.inside(x, y) || side < 0 || side >= 8 || level < 0 || level >= game::kStartKitLevels ||
        army < 0 || army > 10)
        return out;
    const auto* flag = doc.objectAt(x, y);
    if (!flag || flag->kind != ObjectKind::Start) return out;
    out.flag = flag->id;
    auto fail = [&](const char* reason) {
        MissionKitPlan empty;
        empty.flag = flag->id;
        empty.error = reason;
        return empty;
    };
    if (!svc.kit || !svc.templates || !svc.specials || (army && !svc.techPos) || !doc.hasMissionFile())
        return fail("Starting unit data is unavailable.");
    if (doc.format() != FileFormat::Classic || doc.provenance().viewOnly) return fail("Cannot edit this mission.");
    const auto& t = *svc.templates;
    std::array<int, 8> houses{};
    for (int s = 0; s < 8; ++s) houses[s] = doc.mission().house(s) & 7;
    const int house = houses[side];
    if (!game::skirmishHouseValid(house)) return fail("Choose a side with a skirmish house.");
    game::SkirmishSetup setup;
    setup.playerHouse = house;
    setup.aiPlayers = setup.worms = 0;
    setup.readyBases = level;
    setup.techLevel = std::clamp(doc.mission().techLevel(side), 1, 9);
    setup.techPos = svc.techPos;
    setup.unitCount = army;
    // The setup needs only three terrain attributes. A private palette of
    // eight combinations gives us a truly blocked cell, even on mod tilesets.
    using namespace game::cell_flags;
    constexpr int drive = 1, walk = 2, build = 4;
    formats::TileAtr attr{};
    for (unsigned i = 0; i < 8; ++i) attr.flags[i] = (i & drive ? kDriveOn : 0u) | (i & walk ? kWalkOn : 0u) | (i & build ? kBuildOn : 0u);
    formats::MapFile map;
    map.width = doc.width();
    map.height = doc.height();
    map.cells.reserve(doc.cells().size());
    for (const auto& c : doc.cells()) {
        const auto flags = c.spice ? 0u : svc.kit->flags(c.tile);
        const auto tile = (flags & kDriveOn ? drive : 0) | (flags & kWalkOn ? walk : 0) | (flags & kBuildOn ? build : 0);
        map.cells.push_back({std::uint16_t(tile), 0});
    }
    auto index = [&](int px, int py) { return std::size_t(py * map.width + px); };
    auto block = [&](int px, int py) {
        if (doc.inside(px, py)) map.cells[index(px, py)].tile = 0;
    };
    int flags = 0, owned = 0;
    for (const auto& o : doc.objects()) {
        if (!doc.inside(o.x, o.y)) continue;
        if (o.kind == ObjectKind::Start) {
            if (o.id == out.flag) setup.playerSpawn = flags;
            ++flags;
            map.cells[index(o.x, o.y)].special = 23;
            if (o.id == out.flag) continue;
        }
        // Every existing anchor, including other flags, stays intact.
        block(o.x, o.y);
        if ((o.kind == ObjectKind::Unit || o.kind == ObjectKind::Building) && o.owner.kind == Owner::Side && o.owner.index == side) ++owned;
        if (o.kind != ObjectKind::Building) continue;
        int b = o.type;
        if (!(o.flags & object_flags::kExplicitType) && b < formats::kMaxBuildingTypes)
            b = t.buildingHouseVersion[b][houses[o.owner.index & 7]];
        if (b < 0 || b >= formats::kMaxBuildingTypes) return fail("A building has no version for its side's house.");
        const auto mask = t.bin.buildings[b].tilesOccupiedAll;
        for (int n = 0; n < 16; ++n)
            if (mask & (1u << n)) block(o.x + n % 4, o.y + n / 4);
    }
    if (flags > 8) return fail("At most 8 start positions.");
    static constexpr auto space = "Make more room around the start flag.";
    if (!map.at(x, y).tile) return fail(space);
    // Run the real skirmish placement (including TECHPOS, power, approach
    // directions and house versions) on a temporary world with no live AI,
    // map script, random starts or objects of its own.
    static const formats::SpeedTable speed{};
    const auto blank = formats::MisImage::blank(doc.tileset(), doc.tileAttributes()).parsed();
    auto world = std::make_unique<game::World>(map, blank, attr, svc.specials->tileData, game::Rules{&t, &speed}, setup);
    // A special value has one slot per cell. If an object cannot be represented, leave the document untouched.
    std::vector<bool> taken(map.cells.size());
    auto reserve = [&](int px, int py, int mask) {
        if (!doc.inside(px, py) || !(map.at(px, py).tile & mask) || taken[index(px, py)]) return false;
        taken[index(px, py)] = true;
        return true;
    };
    std::vector<std::pair<std::size_t, int>> mobiles;
    for (int slot = 0; slot < world->sides()[0].poolSize(); ++slot) {
        MapObject o;
        o.owner = {Owner::Side, std::uint8_t(side)};
        if (const auto* b = world->building(0, slot)) {
            const auto& bt = t.bin.buildings[b->type];
            o.kind = ObjectKind::Building;
            o.type = bt.buildingGroup;
            o.x = b->tileX;
            o.y = b->tileY;
            const auto mask = bt.tilesOccupiedAll | 1u;
            for (int n = 0; n < 16; ++n)
                if ((mask & (1u << n)) && !reserve(o.x + n % 4, o.y + n / 4, build)) return fail(space);
            ++out.buildings;
        } else if (const auto* u = world->unit(0, slot)) {
            const auto& ut = t.bin.units[u->type];
            if (level && ut.specialBehavior == game::behaviour::kMcv) return fail("A base needs more clear rock near the flag.");
            o.kind = ObjectKind::Unit;
            o.type = ut.unitGroup;
            o.x = u->blockFromX;
            o.y = u->blockFromY;
            mobiles.emplace_back(out.objects.size(), ut.isInfantry ? walk : drive);
        } else continue;
        if (!encodeObject(o, *svc.specials, houses)) return fail("Cannot place this kit on the map.");
        out.objects.push_back(o);
    }
    // A skirmish may park a unit on a traversable part of a building,
    // such as a Light Factory exit. The mission needs separate editable
    // anchors. Keep the unblocked positions, then move only the conflicts.
    for (auto& [i, mask] : mobiles) {
        const auto& o = out.objects[i];
        if (reserve(o.x, o.y, mask)) mask = 0;
    }
    for (const auto& [i, mask] : mobiles) {
        if (!mask) continue;
        auto& o = out.objects[i];
        int best = 100, bx = -1, by = -1;
        for (int dy = -6; dy <= 6; ++dy)
            for (int dx = -6; dx <= 6; ++dx) {
                const int px = o.x + dx, py = o.y + dy, d = dx * dx + dy * dy;
                if (d >= best || !doc.inside(px, py) || !(map.at(px, py).tile & mask) || taken[index(px, py)]) continue;
                best = d;
                bx = px;
                by = py;
            }
        if (!reserve(bx, by, mask)) return fail(space);
        o.x = bx;
        o.y = by;
    }
    if (owned + int(out.objects.size()) > 1000 || out.objects.empty()) return fail("Cannot place this kit on the map.");
    if (level && !out.buildings) return fail("A base needs more clear rock near the flag.");
    return out;
}

void applyMissionKit(MapDocument& doc, History& history, const MissionKitPlan& plan) {
    if (!plan.valid() || history.inStroke()) return;
    const auto* flag = doc.object(plan.flag);
    if (!flag || flag->kind != ObjectKind::Start) return;
    const auto previously = missionSidesInUse(doc);
    auto step = std::make_unique<KitCommand>();
    step->objects.removeObject(doc, plan.flag);
    for (const auto& o : plan.objects) step->objects.addObject(doc, o);
    const auto now = missionSidesInUse(doc);
    const bool basic = doc.ini().get("OpenD2K", "Script") == "Basic";
    const bool fresh = !doc.mission().usedEvents() && !doc.mission().usedConditions() && !doc.provenance().foreign();
    if (now != previously && (basic || fresh) && !doc.mission().extended()) {
        // Copy only the generated win / loss events. Keep original alliances,
        // AI blocks, credits, localisation and any other authored fields intact.
        auto after = metaOf(doc);
        const auto script = writeBasicMission(doc, readBasicMission(doc), now).mis.parsed();
        after.mis.setScript(script.events, script.conditions);
        after.ini.set("OpenD2K", "Script", "Basic");
        after.hadIni = true;
        step->script = std::make_unique<MetaCommand>("Start kit", metaOf(doc), std::move(after));
        step->script->apply(doc);
    }
    history.push(std::move(step));
}
}  // namespace d2k::editor
