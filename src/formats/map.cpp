#include "formats/map.hpp"

#include "formats/io.hpp"

#include <algorithm>
#include <array>
#include <fstream>

namespace d2k::formats {

MapInfo inspectMap(const std::string& path, bool countStarts) {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in) return {};
    const std::streamoff length = in.tellg();
    if (length < 4) return {};
    in.seekg(0);
    std::uint8_t hd[4];
    if (!in.read(reinterpret_cast<char*>(hd), 4)) return {};
    MapInfo result;
    result.width = hd[0] | (hd[1] << 8);
    result.height = hd[2] | (hd[3] << 8);
    const auto cells = std::int64_t(result.width) * result.height;
    result.complete = cells > 0 && length >= 4 + cells * 4;
    // The cataloguer only needs eight flags. Check the entire grid's length
    // first so finding eight early cannot make a partial download selectable.
    if (!countStarts || !result.complete || cells > 1024 * 1024) return result;
    std::array<std::uint8_t, 16 * 1024> buf;
    for (std::size_t remain = std::size_t(cells) * 4; remain;) {
        const auto size = std::min(remain, buf.size());
        if (!in.read(reinterpret_cast<char*>(buf.data()), std::streamsize(size))) return {};
        for (std::size_t i = 0; i < size; i += 4)
            if (buf[i + 2] == 0x17 && !buf[i + 3] && ++result.starts == 8) return result;
        remain -= size;
    }
    return result;
}

MapFile parseMap(std::span<const std::uint8_t> data) {
    ByteReader rd(data);
    MapFile m;
    m.width = rd.u16();
    m.height = rd.u16();
    // Up to 1024 (large maps, docs/large-maps.md: test maps above 255 are .MAP files too); the size policy decides
    // what is played (game/map_policy.hpp).
    if (m.width <= 0 || m.height <= 0 || m.width > 1024 || m.height > 1024)
        throw std::runtime_error("MAP: invalid dimensions");
    m.cells.resize(static_cast<std::size_t>(m.width) * m.height);
    for (auto& c : m.cells) {
        c.tile = rd.u16();
        c.special = rd.u16();
    }
    // Some community maps carry trailing bytes after the cell grid: ignored by the game, kept for writeMap (the
    // map editor's identical re-save, docs/map-editor.md).
    if (rd.remaining() > 0) {
        auto rest = rd.bytes(rd.remaining());
        m.trailing.assign(rest.begin(), rest.end());
    }
    return m;
}

MapFile loadMap(const std::string& path) { return parseMap(readFile(path)); }

std::vector<std::uint8_t> writeMap(const MapFile& m) {
    std::vector<std::uint8_t> out;
    out.reserve(4 + m.cells.size() * 4);
    auto u16 = [&](unsigned v) {
        out.push_back(static_cast<std::uint8_t>(v & 0xff));
        out.push_back(static_cast<std::uint8_t>((v >> 8) & 0xff));
    };
    u16(static_cast<unsigned>(m.width));
    u16(static_cast<unsigned>(m.height));
    for (const MapCell& c : m.cells) {
        u16(c.tile);
        u16(c.special);
    }
    out.insert(out.end(), m.trailing.begin(), m.trailing.end());
    return out;
}

}  // namespace d2k::formats
