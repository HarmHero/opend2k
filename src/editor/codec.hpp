#pragma once
// Import and export of the original formats (spec 6.9): a .MAP + _<stem>.MIS + <stem>.ini (+ language overlays) to a
// MapDocument and back. Opening and saving without an edit gives the same bytes (test T1): every special value is
// decoded into a layer or an object that keeps the value it was read from, the .MIS stays its byte image and the
// .ini its lines.
//
// Special values (spec 4.4; re/notes/map-and-spawn.md; D2kEditor _map.pas, MIT, for the community encodings):
//   1 / 2 thin / thick spice; 23 start position; 41..45 bloom (5 / 10 / 25 / 50 / unlimited regrowths);
//   below 1000 by bin/TILEDATA.BIN: a unit or building group of a side (sandworm groups = worm spots), 60..62
//   concrete slabs; 1000 and above with bits 13..15: the community patch's crate / unit / building with an explicit
//   type. Anything else: an Opaque object.

#include "editor/document.hpp"
#include "formats/bintables.hpp"
#include "formats/map.hpp"
#include "formats/templates.hpp"

#include <array>
#include <string>
#include <vector>

namespace d2k::editor {

// What the special values below 1000 mean for this game data (TILEDATA.BIN + Templates.bin).
struct SpecialTable {
    formats::TileData tileData{};
    std::array<bool, 256> wormGroup{};  // unit groups whose house versions are sandworms
    const formats::Templates* templates = nullptr;  // optional (explicit encodings need the house versions)
    static SpecialTable from(const formats::TileData& td, const formats::Templates* t);
    // The TILEDATA value for (unit or building group, side), -1 when the table has none.
    int find(bool building, int group, int side) const;
};

// Decodes one special value at (x, y) into an object (rawSpecial = v), or returns false for 0 / spice values.
bool decodeSpecial(std::uint16_t v, const SpecialTable& t, MapObject& out);
// The special value for an object: its rawSpecial when that still decodes to the same content, else a fresh
// encoding (TILEDATA first, the community-patch encoding when the table has no entry). `houses` = the .MIS houses
// per side (for template lookups). 0 when the object cannot be expressed (a prop); `communityEncoding` is set when
// the community-patch encoding was used.
std::uint16_t encodeObject(const MapObject& o, const SpecialTable& t, const std::array<int, 8>& houses, bool* communityEncoding = nullptr);

struct ClassicFiles {
    std::vector<std::uint8_t> map;  // .MAP bytes
    std::vector<std::uint8_t> mis;  // .MIS bytes (empty: none)
    std::string ini;                // base .ini bytes ("" + !hasIni: none)
    bool hasIni = false;
    std::array<std::string, kTextLanguages> overlays{};  // [0] unused; "" = none
};

// Throws std::runtime_error for a damaged .MAP / .MIS.
MapDocument importClassic(const ClassicFiles& files, const SpecialTable& t);
// The document's files. `notes` (optional) gets English keys of what the export had to change (spice dropped under
// an object, an object that cannot be written, community encodings used).
ClassicFiles exportClassic(const MapDocument& d, const SpecialTable& t, std::vector<std::string>* notes = nullptr);
// The map alone, as the game's World takes it (the preview, the checks).
formats::MapFile exportMapFile(const MapDocument& d, const SpecialTable& t, std::vector<std::string>* notes = nullptr);

std::uint64_t fnv1a64(const std::vector<std::uint8_t>& bytes);

}  // namespace d2k::editor
