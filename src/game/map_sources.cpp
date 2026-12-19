#include "game/map_sources.hpp"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>

namespace d2k::game {

formats::MapFile tileMap(const formats::MapFile& base, int w, int h) {
    if (base.width <= 0 || base.height <= 0 || w <= 0 || h <= 0) throw std::invalid_argument("tileMap: empty map");
    formats::MapFile m;
    m.width = w;
    m.height = h;
    m.cells.resize(std::size_t(w) * std::size_t(h));
    std::vector<int> starts;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const std::size_t i = std::size_t(y) * std::size_t(w) + std::size_t(x);
            m.cells[i] = base.at(x % base.width, y % base.height);
            if (m.cells[i].special == 0x17) starts.push_back(int(i));
        }
    std::vector<bool> keep(starts.size(), false);
    std::vector<int> kept;
    for (std::size_t n = 0; n < 8 && n < starts.size(); ++n) {
        std::size_t pick = 0;
        if (!kept.empty()) {
            std::int64_t best = -1;
            for (std::size_t k = 0; k < starts.size(); ++k) {
                if (keep[k]) continue;
                const int x = starts[k] % w, y = starts[k] / w;
                std::int64_t nearest = std::numeric_limits<std::int64_t>::max();
                for (int s : kept) {
                    const std::int64_t dx = x - s % w, dy = y - s / w;
                    nearest = std::min(nearest, dx * dx + dy * dy);
                }
                if (nearest > best) {
                    best = nearest;
                    pick = k;
                }
            }
        }
        keep[pick] = true;
        kept.push_back(starts[pick]);
    }
    for (std::size_t k = 0; k < starts.size(); ++k)
        if (!keep[k]) m.cells[std::size_t(starts[k])].special = 0;
    return m;
}

}  // namespace d2k::game
