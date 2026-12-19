#pragma once
// Dune 2000 .MAP files: u16 width, u16 height, then width*height cells of
// (u16 tile index into the BLOX tileset, u16 special value: spice, spawns, ...).

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace d2k::formats {

// Inspect a flat .MAP without allocating its grid. The header is available
// even for unsupported dimensions, so pickers can explain the device limit.
struct MapInfo {
    int width = 0, height = 0;
    int starts = 0;
    bool complete = false;
};
MapInfo inspectMap(const std::string& path, bool countStarts = true);

struct MapCell {
    std::uint16_t tile = 0;
    std::uint16_t special = 0;
};

struct MapFile {
    int width = 0, height = 0;
    std::vector<MapCell> cells;  // row-major
    // Bytes after the cell grid (one community map has them): kept so writeMap gives the file back unchanged.
    std::vector<std::uint8_t> trailing;
    const MapCell& at(int x, int y) const { return cells[static_cast<std::size_t>(y) * width + x]; }
};

MapFile parseMap(std::span<const std::uint8_t> data);
MapFile loadMap(const std::string& path);
// The original .MAP layout (u16 width, u16 height, then tile / special per cell), then `trailing`.
std::vector<std::uint8_t> writeMap(const MapFile& m);

}  // namespace d2k::formats
