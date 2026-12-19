#pragma once
// Map sources for large maps (docs/large-maps.md). Stage A: a classic .MAP repeated to any size up to 1024.

#include "formats/map.hpp"

namespace d2k::game {

// The base repeated and cropped to w x h. Of the copied start spots (special 0x17) it keeps 8: the first in row-major
// order, then seven times the one farthest (squared distance to the nearest kept one; ties: row-major) from those
// kept; the others become special 0.
formats::MapFile tileMap(const formats::MapFile& base, int w, int h);

}  // namespace d2k::game
