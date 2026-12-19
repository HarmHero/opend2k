#pragma once
// Cliff chains (spec 6.5 step 3): a bounded best-first search over the pieces whose connection points fit, along a
// planned line (tools/mission/map_tool.py route(), in integers with hashed tie-breaks).

#include "mapgen/compose.hpp"

#include <functional>
#include <vector>

namespace d2k::mapgen::detail {

struct P256 {
    std::int32_t x = 0, y = 0;  // 1/256 cell
};

struct PlacedPiece {
    const Piece* piece = nullptr;
    int x = 0, y = 0;
};

// sd(x256, y256): signed distance to the plateau outline in 1/256 cells (> 0 inside), or null for ridges in the sand.
using SdFn = std::function<int(std::int32_t, std::int32_t)>;

// A chain of pieces of `group` (kRockCliff / kSandCliff) along `pts`, or empty. Reads the grid's chain / halo cells
// (occupied) and never writes.
std::vector<PlacedPiece> routeCliff(const Grid&, const TilesetDescription&, int group, const std::vector<P256>& pts, bool openStart,
                                    bool openEnd, const SdFn& sd, std::uint64_t seed);
// Writes the pieces: tiles, role kCliff, chain group, the halo of sand / rock their neighbours need.
void stampChain(Grid&, const std::vector<PlacedPiece>&);

}  // namespace d2k::mapgen::detail
