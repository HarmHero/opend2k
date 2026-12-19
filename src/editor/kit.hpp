#pragma once
// The tileset kit (spec 6.3): what the editor knows about a tileset, as data (no art). Until the generator's
// tileset description lands (src/mapgen, branch generator-007; the kit then becomes a view of it), the kit is:
//   - the plain sand / rock / dune tile lists and the piece table of tools/mission/tile_rules.py (our own table of
//     tile numbers, the same for every BLOX tileset; positions per D2kEditor's tileset files, MIT), checked against
//   - the player's own TILEATRn.BIN (passability, buildability: always the player's table).
// A tileset the table does not fit (a mod's own) falls back to classes derived from the attributes alone.
//
// The class brush recomposes borders (the fallback of spec 6.3, the editor walking the border itself): a rock or dune
// area gets the 1 x 1 border pieces of groups 3 / 4 on its outline, chosen by which of the 8 neighbours lie outside.

#include "editor/document.hpp"
#include "formats/tileatr.hpp"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace d2k::editor {

enum class TerrainClass : std::uint8_t { Sand, Rock, Dunes, RockBorder, DuneBorder, Cliff, Other };

struct PaintGroup {
    const char* label;  // English key: "Sand", "Rock", "Dunes"
    TerrainClass cls;
    std::vector<std::uint16_t> tiles;
};

// One piece of the piece table: group (1 rock cliff, 2 sand cliff, 3 rock border, 4 dune border), the direction key
// (the D2kEditor keyboard letter), the variant, its size and tiles (row-major).
struct Piece {
    int group = 0;
    char key = 0;
    int variant = 0;
    int w = 1, h = 1;
    std::vector<std::uint16_t> tiles;
};

struct PieceGroup {
    const char* label;
    int group;
    std::vector<int> pieces;  // indexes into TilesetKit::pieces()
};

class TilesetKit {
public:
    TilesetKit() = default;
    // `tileCount`: tiles in the tileset sheet (0 = unknown, 800 assumed).
    TilesetKit(const formats::TileAtr& attributes, int tileCount);

    TerrainClass classOf(std::uint16_t tile) const;
    bool isBorderOf(TerrainClass area, std::uint16_t tile) const;
    std::span<const PaintGroup> paintGroups() const { return paint_; }
    std::span<const Piece> pieces() const { return pieces_; }
    std::span<const PieceGroup> pieceGroups() const { return groups_; }
    // A variant of the paint group for the cell: a hash of (x, y, seed), so a stroke over a cell twice gives the same.
    std::uint16_t pick(int paintGroup, int x, int y, std::uint32_t seed) const;
    int paintGroupOf(TerrainClass c) const;
    // The piece that faces the other way for a mirror (spec 6.5): left-right swaps E / D and the corners, top-bottom
    // 3 / C. -1 when there is none.
    int partner(int piece, bool mirrorX, bool mirrorY) const;
    const formats::TileAtr& attributes() const { return atr_; }
    int tileCount() const { return tileCount_; }
    bool fromTable() const { return fromTable_; }  // the compiled table fits this tileset

    std::uint32_t flags(std::uint16_t tile) const { return atr_.flagsFor(tile); }
    bool sand(std::uint16_t tile) const { return (flags(tile) & 0x10000u) != 0; }
    bool buildable(std::uint16_t tile) const { return (flags(tile) & 0x8000u) != 0; }
    bool drivable(std::uint16_t tile) const { return (flags(tile) & 0x2000u) != 0; }
    bool walkable(std::uint16_t tile) const { return (flags(tile) & 0x4000u) != 0; }

    // The border piece for an area cell whose outside neighbours are `outside` (bit order: TL T TR L R BL B BR),
    // for an area of class Rock or Dunes; -1 = plain (interior), -2 = cannot be expressed with 1 x 1 pieces (the cell
    // should leave the area).
    int borderPiece(TerrainClass area, unsigned outside) const;

private:
    formats::TileAtr atr_{};
    int tileCount_ = 800;
    bool fromTable_ = false;
    std::vector<TerrainClass> cls_;
    std::vector<PaintGroup> paint_;
    std::vector<Piece> pieces_;
    std::vector<PieceGroup> groups_;
    std::vector<int> border3_, border4_;  // [key index] -> piece (1 x 1, variant 0)
};

// Terrain access for the composer (the document through an EditCommand, or a plain buffer in tests).
class ComposeTarget {
public:
    virtual ~ComposeTarget() = default;
    virtual int width() const = 0;
    virtual int height() const = 0;
    virtual std::uint16_t tile(int x, int y) const = 0;  // outside the map: the nearest cell inside
    virtual void setTile(int x, int y, std::uint16_t t) = 0;
};

// Makes `cells` of class `cls` (Sand, Rock or Dunes) with variant tiles, then recomposes the borders in the
// rectangle around them (one cell more). Cells of class Cliff / Other are left alone unless `overwrite`.
// Returns the number of cells changed.
int paintClass(ComposeTarget& t, const TilesetKit& kit, std::span<const std::pair<int, int>> cells, TerrainClass cls,
               std::uint32_t seed, bool overwrite);
// Recomposes the rock and dune borders inside `r` (the cells of `r` only; their neighbours are read).
int recomposeBorders(ComposeTarget& t, const TilesetKit& kit, CellRect r, std::uint32_t seed);

}  // namespace d2k::editor
