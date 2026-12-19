#pragma once
// The composer (spec 6.16): "these cells are sand, rock or dunes: give me tiles". Used by the generator (steps 4 and
// 5 of 6.5) and, through ComposeTarget, by the editor's class brush.

#include "mapgen/description.hpp"

#include <cstdint>
#include <span>
#include <vector>

namespace d2k::mapgen {

enum class Ground : std::uint8_t { Sand, Rock, Dunes };

struct CellPos {
    int x = 0, y = 0;
};

// The editor's document or a generator buffer.
class ComposeTarget {
  public:
    virtual ~ComposeTarget() = default;
    virtual int width() const = 0;
    virtual int height() const = 0;
    virtual std::uint16_t tile(int x, int y) const = 0;  // outside the map: the nearest cell inside
    virtual void setTile(int x, int y, std::uint16_t) = 0;
    virtual bool locked(int x, int y) const = 0;
};

// A plain tile of the class on each cell; the variant is the weighted hash of (seed, x, y).
void paintClass(ComposeTarget&, const TilesetDescription&, std::span<const CellPos> cells, Ground, std::uint32_t seed);
struct ComposeResult {
    int changed = 0;
    std::vector<CellPos> noPiece;
};
// Reads the class of every cell in the rectangle (and one around it) from its tile and writes the border pieces.
// regular = false: the shape stays as drawn, cells without a piece are returned; true: cells are filled or removed
// until every cell has its piece (the generator's way).
ComposeResult recomposeBorders(ComposeTarget&, const TilesetDescription&, int x0, int y0, int x1, int y1, bool regular,
                               std::uint32_t seed);
// The class of a tile; fixed = a cliff piece or a decoration (never rewritten).
Ground groundOf(const TilesetDescription&, std::uint16_t tile, bool* fixed);

namespace detail {

enum Role : std::uint8_t { kSand, kRock, kDune, kRockEdge, kDuneEdge, kCliff, kDiag, kDecor };

// The generator's working grid.
struct Grid {
    int w = 0, h = 0;
    std::vector<std::uint16_t> tile, special;
    std::vector<std::uint8_t> role, key;   // key: the border key of an edge cell
    std::vector<std::uint8_t> rock, dune;  // masks
    std::vector<std::uint8_t> chain;       // 0, kRockCliff, kSandCliff: the group of the cliff piece on the cell
    std::vector<std::uint8_t> halo;        // 0, 'S', 'R': what a cliff piece needs next to it
    std::vector<std::uint8_t> lockOut, lockIn;
    void init(int W, int H) {
        w = W;
        h = H;
        const std::size_t n = std::size_t(W) * std::size_t(H);
        tile.assign(n, 0);
        special.assign(n, 0);
        role.assign(n, kSand);
        key.assign(n, 0);
        rock.assign(n, 0);
        dune.assign(n, 0);
        chain.assign(n, 0);
        halo.assign(n, 0);
        lockOut.assign(n, 0);
        lockIn.assign(n, 0);
    }
    bool inside(int x, int y) const { return x >= 0 && y >= 0 && x < w && y < h; }
    std::size_t at(int x, int y) const { return std::size_t(y) * std::size_t(w) + std::size_t(x); }
};

// Mask "likeness": rock counts rock-cliff cells and clamps outside the map; dunes do not continue outside.
bool rockLike(const Grid&, int x, int y);
bool duneLike(const Grid&, int x, int y);
// Make every cell of a mask one a border tile exists for (map_tool.py regularize, in integers and inside a box).
void regularize(Grid&, bool dunes, int x0, int y0, int x1, int y1);
void dropSmall(Grid&, bool dunes, int least, int x0, int y0, int x1, int y1);
// Edge key of a mask cell: 0 = interior, '?' = no tile.
char edgeKey(const Grid&, bool dunes, int x, int y);
// Tiles for every cell in the box that is not a cliff or decoration: borders by case, plain variants by hash.
void assignTiles(Grid&, const TilesetDescription&, std::uint64_t seed, int x0, int y0, int x1, int y1);
void diagonals(Grid&, const TilesetDescription&, bool dunes, std::uint64_t seed, int x0, int y0, int x1, int y1);
// Swap variants of plain / border cells until the pairs of the description hold (bounded rounds). Returns the bad
// joins left.
int repairJoins(Grid&, const TilesetDescription&, std::uint64_t seed, int x0, int y0, int x1, int y1);
int badPairsAt(const Grid&, const TilesetDescription&, int x, int y, std::uint16_t t);
std::uint16_t pickWeighted(std::span<const std::uint16_t> tiles, std::span<const std::uint8_t> weights, std::uint64_t h);

}  // namespace detail
}  // namespace d2k::mapgen
