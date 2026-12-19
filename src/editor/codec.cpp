#include "editor/codec.hpp"

#include "formats/mission_ini.hpp"

#include <stdexcept>

namespace d2k::editor {

namespace {
constexpr int kSandwormBehaviour = 5;  // UnitTemplate::specialBehavior of a sandworm (game/world.hpp behaviour::kSandworm)
}

std::uint64_t fnv1a64(const std::vector<std::uint8_t>& bytes) {
    std::uint64_t h = 1469598103934665603ull;
    for (std::uint8_t b : bytes) {
        h ^= b;
        h *= 1099511628211ull;
    }
    return h;
}

SpecialTable SpecialTable::from(const formats::TileData& td, const formats::Templates* t) {
    SpecialTable s;
    s.tileData = td;
    s.templates = t;
    if (t) {
        for (int i = 0; i < formats::kMaxUnitTypes && i < int(t->bin.unitCount); ++i)
            if (t->bin.units[i].specialBehavior == kSandwormBehaviour) s.wormGroup[t->bin.units[i].unitGroup] = true;
    } else {
        // Without Templates.bin: the original's sandworm group (TILEDATA special 20).
        if (td[20].type == formats::SpecialType::Unit) s.wormGroup[td[20].index & 0xff] = true;
    }
    return s;
}

int SpecialTable::find(bool building, int group, int side) const {
    for (int v = 4; v < formats::kTileDataEntries; ++v) {
        if (v == 23 || (v >= 41 && v <= 45) || (v >= 60 && v <= 62)) continue;
        const auto& e = tileData[std::size_t(v)];
        const bool isB = e.type == formats::SpecialType::Building, isU = e.type == formats::SpecialType::Unit;
        if ((building ? isB : isU) && e.index == group && e.side == side) return v;
    }
    return -1;
}

bool decodeSpecial(std::uint16_t v, const SpecialTable& t, MapObject& o) {
    if (v == 0 || v == 1 || v == 2) return false;
    o = MapObject{};
    o.rawSpecial = v;
    if (v == 23) {
        o.kind = ObjectKind::Start;
        return true;
    }
    if (v >= 41 && v <= 45) {
        o.kind = ObjectKind::Bloom;
        o.type = std::uint16_t(v - 41);
        return true;
    }
    if (v < formats::kTileDataEntries) {
        if (v >= 60 && v <= 62) {
            o.kind = ObjectKind::Concrete;
            o.type = std::uint16_t(v - 60);
            return true;
        }
        const auto& e = t.tileData[v];
        const std::uint32_t raw = e.index | (std::uint32_t(e.side) << 16) | (std::uint32_t(static_cast<std::uint8_t>(e.type)) << 24);
        if (raw == 0xFFFFFFFFu || e.side >= 8 ||
            (e.type != formats::SpecialType::Unit && e.type != formats::SpecialType::Building)) {
            o.kind = ObjectKind::Opaque;
            return true;
        }
        o.owner = {Owner::Side, e.side};
        o.type = e.index;
        if (e.type == formats::SpecialType::Building) o.kind = ObjectKind::Building;
        else o.kind = t.wormGroup[e.index & 0xff] ? ObjectKind::WormSpot : ObjectKind::Unit;
        return true;
    }
    if (v & 0x8000) {
        o.kind = ObjectKind::Crate;
        return true;
    }
    if (v & 0x4000) {
        o.kind = ObjectKind::Unit;
        o.flags = object_flags::kExplicitType | ((v & 0x1000) ? object_flags::kStealth : 0) | ((v & 0x2000) ? object_flags::kTagged : 0);
        o.type = std::uint16_t(v & 63);
        o.owner = {Owner::Side, std::uint8_t((v >> 6) & 7)};
        o.facing = std::uint8_t((v >> 9) & 7);
        return true;
    }
    if (v & 0x2000) {
        o.kind = ObjectKind::Building;
        o.flags = object_flags::kExplicitType | ((v & 1024) ? object_flags::kNoHarvester : 0) | ((v & 2048) ? object_flags::kPrimary : 0) |
                  ((v & 4096) ? object_flags::kTagged : 0);
        o.type = std::uint16_t(v & 127);
        o.owner = {Owner::Side, std::uint8_t((v >> 7) & 7)};
        o.facing = std::uint8_t((v >> 10) & 3);  // a turret's facing shares the bits of the two flags above
        return true;
    }
    o.kind = ObjectKind::Opaque;
    return true;
}

std::uint16_t encodeObject(const MapObject& o, const SpecialTable& t, const std::array<int, 8>& houses, bool* community) {
    if (community) *community = false;
    if (o.rawSpecial != 0) {
        MapObject d;
        if (decodeSpecial(o.rawSpecial, t, d) && d.sameContent(o)) return o.rawSpecial;
    }
    const int side = o.owner.kind == Owner::Side ? o.owner.index & 7 : 0;
    switch (o.kind) {
    case ObjectKind::Start: return 23;
    case ObjectKind::Bloom: return std::uint16_t(41 + std::min<int>(o.type, 4));
    case ObjectKind::Concrete: return std::uint16_t(60 + std::min<int>(o.type, 2));
    case ObjectKind::Crate:
    case ObjectKind::Opaque: return o.rawSpecial;
    case ObjectKind::Prop: return 0;
    case ObjectKind::WormSpot: {
        for (int g = 0; g < 256; ++g)
            if (t.wormGroup[std::size_t(g)]) {
                if (const int v = t.find(false, g, side); v >= 0) return std::uint16_t(v);
            }
        for (int g = 0; g < 256; ++g)
            if (t.wormGroup[std::size_t(g)])
                for (int s = 0; s < 8; ++s)
                    if (const int v = t.find(false, g, s); v >= 0) return std::uint16_t(v);
        return 20;
    }
    case ObjectKind::Unit:
    case ObjectKind::Building: {
        const bool building = o.kind == ObjectKind::Building;
        const bool plain = !(o.flags & ~object_flags::kExplicitType) && o.facing == 0;
        if (!(o.flags & object_flags::kExplicitType) && plain)
            if (const int v = t.find(building, o.type, side); v >= 0) return std::uint16_t(v);
        // The community patch's explicit encoding: the template of the side's house.
        int type = o.type;
        if (!(o.flags & object_flags::kExplicitType)) {
            if (!t.templates) return 0;
            const int house = houses[std::size_t(side)] & 7;
            type = building ? t.templates->buildingHouseVersion[o.type & 0x7f][house] : t.templates->unitHouseVersion[o.type & 0x3f][house];
            if (type < 0) return 0;
        }
        if (community) *community = true;
        if (building)
            return std::uint16_t(0x2000 | (type & 127) | (side << 7) | ((o.flags & object_flags::kNoHarvester) ? 1024 : 0) |
                                 ((o.flags & object_flags::kPrimary) ? 2048 : 0) | ((o.flags & object_flags::kTagged) ? 4096 : 0) |
                                 ((o.facing & 3) << 10));
        return std::uint16_t(0x4000 | (type & 63) | (side << 6) | ((o.facing & 7) << 9) | ((o.flags & object_flags::kStealth) ? 0x1000 : 0) |
                             ((o.flags & object_flags::kTagged) ? 0x2000 : 0));
    }
    }
    return 0;
}

MapDocument importClassic(const ClassicFiles& f, const SpecialTable& t) {
    const formats::MapFile m = formats::parseMap(f.map);
    MapDocument d;
    MapDocument::Writer w{d};
    w.resize(m.width, m.height, CellData{});
    std::uint32_t id = 1;
    for (int y = 0; y < m.height; ++y)
        for (int x = 0; x < m.width; ++x) {
            const formats::MapCell& c = m.at(x, y);
            CellData cd{c.tile, 0};
            if (c.special == 1 || c.special == 2) cd.spice = std::uint8_t(c.special);
            w.setCell(x, y, cd);
            MapObject o;
            if (decodeSpecial(c.special, t, o)) {
                o.id = id++;
                o.x = x;
                o.y = y;
                w.insert(o);
            }
        }
    w.setTrailing(m.trailing);
    if (!f.mis.empty()) w.setMission(formats::MisImage(f.mis));
    w.setIni(formats::IniDoc(f.ini), f.hasIni);
    for (int l = 1; l < kTextLanguages; ++l)
        if (!f.overlays[std::size_t(l)].empty()) w.setOverlay(l, formats::IniDoc(f.overlays[std::size_t(l)]));
    // A map whose mission has events or whose .ini says so is a mission; a skirmish map otherwise.
    const formats::IniDoc ini(f.ini);
    const std::string kind = ini.get("OpenD2K", "Kind");
    bool mission = false;
    if (!kind.empty()) mission = kind == "Mission" || kind == "mission";
    else if (!f.mis.empty()) {
        int starts = 0;
        for (const MapObject& o : d.objects()) starts += o.kind == ObjectKind::Start;
        mission = d.mission().usedEvents() > 0 || starts == 0;
    }
    w.setKind(mission ? MapKind::Mission : MapKind::Skirmish);
    return d;
}

formats::MapFile exportMapFile(const MapDocument& d, const SpecialTable& t, std::vector<std::string>* notes) {
    formats::MapFile m;
    m.width = d.width();
    m.height = d.height();
    m.cells.resize(std::size_t(m.width) * std::size_t(m.height));
    for (int y = 0; y < m.height; ++y)
        for (int x = 0; x < m.width; ++x) {
            const CellData c = d.cell(x, y);
            m.cells[std::size_t(y) * std::size_t(m.width) + std::size_t(x)] = {c.tile, c.spice};
        }
    std::array<int, 8> houses{};
    for (int s = 0; s < 8; ++s) houses[std::size_t(s)] = d.hasMissionFile() ? d.mission().house(s) : s;
    bool spiceDropped = false, unwritable = false, community = false;
    for (const MapObject& o : d.objects()) {
        if (!d.inside(o.x, o.y)) continue;
        bool c = false;
        const std::uint16_t v = encodeObject(o, t, houses, &c);
        community |= c;
        formats::MapCell& mc = m.cells[std::size_t(o.y) * std::size_t(m.width) + std::size_t(o.x)];
        if (v == 0) {
            unwritable = true;
            continue;
        }
        spiceDropped |= mc.special != 0;
        mc.special = v;
    }
    m.trailing = d.trailing();
    if (notes) {
        if (spiceDropped) notes->push_back("Spice under an object was left out.");
        if (unwritable) notes->push_back("Some objects cannot be written into a .MAP file and were left out.");
        if (community) notes->push_back("Some objects use the community patch encoding (OpenD2K and the patched game only).");
    }
    return m;
}

ClassicFiles exportClassic(const MapDocument& d, const SpecialTable& t, std::vector<std::string>* notes) {
    ClassicFiles f;
    f.map = formats::writeMap(exportMapFile(d, t, notes));
    f.mis = d.mission().bytes();
    f.ini = d.ini().text();
    f.hasIni = d.hasIni();
    for (int l = 1; l < kTextLanguages; ++l)
        if (d.hasOverlay(l)) f.overlays[std::size_t(l)] = d.overlay(l).text();
    return f;
}

}  // namespace d2k::editor
