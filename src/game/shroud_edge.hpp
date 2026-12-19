#pragma once

#include <cstdint>

namespace d2k::game {

// Eight neighbours in row-major order, NW in the low bit, skipping the
// centre. Returns the edge id and its checkerboard variant, without revealing
// a cell or touching the simulation.
std::uint8_t shroudEdgeFrame(int x, int y, std::uint8_t covered);

}  // namespace d2k::game
