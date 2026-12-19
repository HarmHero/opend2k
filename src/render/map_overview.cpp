#include "render/map_overview.hpp"

#include "game/world.hpp"
#include "formats/map.hpp"

#include <algorithm>
#include <cstring>

namespace d2k::render {

namespace {

// Radar_Rebuild 0x462140 colours, 0xRRGGBB cut to 5 bits a channel (GetColor16bit; classic_sidebar.cpp rgb24).
constexpr std::uint32_t rgb24(std::uint32_t rgb) {
    auto q = [](std::uint32_t c) { c >>= 3; return (c << 3) | (c >> 2); };
    return 0xFF000000u | (q(rgb & 0xff) << 16) | (q((rgb >> 8) & 0xff) << 8) | q((rgb >> 16) & 0xff);
}
constexpr std::uint32_t kSpice = rgb24(0x646464), kSand = rgb24(0x1e1e1e), kDrive = rgb24(0x3c3232),
                        kRock = rgb24(0x464646);
static_assert(kSpice == 0xFF636363u && kSand == 0xFF181818u && kDrive == 0xFF313139u && kRock == 0xFF424242u);

std::uint8_t maskOf(std::uint8_t shroud) {
    if ((shroud & 0xF) == 1) return 0;
    return shroud == 0 ? 255 : 128;
}

}  // namespace

MapOverview::Preview MapOverview::preview(const formats::MapFile& map, const std::vector<std::uint32_t>& colours) {
    Preview out;
    if (map.width <= 0 || map.height <= 0 || std::uint64_t(map.width) * map.height != map.cells.size()) return out;
    int& step = out.cellsPerTexel;
    while ((std::max(map.width, map.height) - 1) / step >= 1024) step *= 2;
    out.width = (map.width - 1) / step + 1;
    out.height = (map.height - 1) / step + 1;
    out.pixels.resize(std::size_t(out.width) * out.height);
    // Gather one strip at a time. Full cell order matters for start numbers,
    // even when starts in different columns share one reduced texel.
    struct Sum { unsigned red, green, blue, n; };
    std::vector<Sum> sums(std::size_t(out.width));
    for (int y = 0; y < map.height; ++y) {
        for (int x = 0; x < map.width; ++x) {
            const auto& c = map.at(x, y);
            const auto index = c.tile & 0x0fffu;
            auto colour = index < colours.size() ? colours[index] : 0xff000000u;
            if (c.special == 1) colour = 0xff2f7fd8u;
            else if (c.special == 2) colour = 0xff1f5fb0u;
            else if (c.special == 0x17 && out.spawns.size() < 8) out.spawns.push_back({x, y});
            if (step == 1) {
                out.pixels[std::size_t(y) * out.width + x] = colour;
                continue;
            }
            auto& a = sums[x / step];
            a.red += colour & 255;
            a.green += (colour >> 8) & 255;
            a.blue += (colour >> 16) & 255;
            ++a.n;
        }
        if (step == 1 || ((y + 1) % step && y + 1 != map.height)) continue;
        for (int i = 0; i < out.width; ++i) {
            auto& a = sums[i];
            out.pixels[std::size_t(y / step) * out.width + i] =
                0xff000000u | (a.blue / a.n) << 16 | (a.green / a.n) << 8 | a.red / a.n;
            a = {};
        }
    }
    return out;
}

MapOverview::MapOverview(std::vector<std::uint32_t> tileColours, SideColour sideColour)
    : tileColours_(std::move(tileColours)), sideColour_(std::move(sideColour)) {}

void MapOverview::forgetWorld() { newGeneration_ = true; }

void MapOverview::blockRect(int bx, int by, SDL_Rect& r) const {
    r.x = bx * kBlock;
    r.y = by * kBlock;
    r.w = std::min(kBlock, w_ - r.x);
    r.h = std::min(kBlock, h_ - r.y);
}

void MapOverview::update(const game::World& w, int viewer) {
    const int W = w.width(), H = w.height();
    const auto viewers = viewer < 0 ? w.humanMask() : static_cast<std::uint8_t>(w.humanMask() & (1u << (viewer & 7)));
    const bool fresh = newGeneration_ || !ready_ || W != w_ || H != h_ || viewers_ != viewers;
    ++counter_;
    if (fresh) {
        ++generation_;
        generationStart_ = counter_;
        newGeneration_ = false;
        viewers_ = viewers;
        w_ = W;
        h_ = H;
        bw_ = (W + kBlock - 1) / kBlock;
        bh_ = (H + kBlock - 1) / kBlock;
        const std::size_t n = std::size_t(W) * std::size_t(H);
        tiles_.assign(n, 0);
        radar_.assign(n, 0);
        unseen_.assign(n, 0);
        for (int s = 0; s < kSides; ++s) {
            if (viewers_ & (1u << s)) explored_[s].assign(n, 0);
            else explored_[s].clear();
        }
        blockRev_.assign(std::size_t(bw_) * bh_, counter_);
        for (auto& r : exploredRev_) r.assign(std::size_t(bw_) * bh_, counter_);
        exploredSideRev_.fill(counter_);
    }
    namespace cf = game::cell_flags;
    std::array<std::uint32_t, kSides> sideCol{};
    for (int s = 0; s < kSides; ++s) sideCol[std::size_t(s)] = sideColour_ ? sideColour_(s) : 0xFF000000u;
    // The fallback still walks the flat map. Skip the seven unused planes
    // for a single viewer. Before the swap the primary mask is in the cell.
    const int primary = w.mySide() & 7;
    std::array<int, kSides> others{};
    int count = 0;
    for (int s = 0; s < kSides; ++s)
        if (s != primary && !explored_[s].empty()) others[count++] = s;
    const bool own = !explored_[primary].empty();
    for (int by = 0; by < bh_; ++by)
        for (int bx = 0; bx < bw_; ++bx) {
            bool pxChanged = false;
            std::array<bool, kSides> maskChanged{};
            const int x0 = bx * kBlock, y0 = by * kBlock;
            const int x1 = std::min(W, x0 + kBlock), y1 = std::min(H, y0 + kBlock);
            for (int y = y0; y < y1; ++y)
                for (int x = x0; x < x1; ++x) {
                    const std::size_t i = std::size_t(y) * std::size_t(W) + std::size_t(x);
                    const game::Cell& c = w.cell(x, y);
                    const std::uint32_t f = c.flags;
                    std::uint32_t t, r;
                    if (sideColour_ && (f & cf::kBuilding)) {
                        t = r = sideCol[f & cf::kOwnerMask];
                    } else {
                        const std::size_t ti = c.tile & 0x0FFFu;
                        t = ti < tileColours_.size() ? tileColours_[ti] : 0xFF000000u;
                        r = (f & cf::kSpiceMask) ? kSpice : (f & cf::kSand) ? kSand : (f & cf::kDriveOn) ? kDrive : kRock;
                    }
                    if (tiles_[i] != t || radar_[i] != r) {
                        tiles_[i] = t;
                        radar_[i] = r;
                        pxChanged = true;
                    }
                    const auto setMask = [&](int side, std::uint8_t raw) {
                        const auto mask = maskOf(raw);
                        auto& e = explored_[side][i];
                        if (e != mask) {
                            e = mask;
                            maskChanged[side] = true;
                        }
                    };
                    if (own) setMask(primary, c.shroud);
                    for (int k = 0; k < count; ++k) {
                        const int side = others[k];
                        setMask(side, w.shroudOf(side, x, y));
                    }
                }
            const std::size_t b = std::size_t(by) * std::size_t(bw_) + std::size_t(bx);
            bool any = pxChanged;
            for (int s = 0; s < kSides; ++s)
                if (maskChanged[std::size_t(s)]) {
                    any = true;
                    exploredRev_[std::size_t(s)][b] = counter_;
                    exploredSideRev_[std::size_t(s)] = counter_;
                }
            if (any) blockRev_[b] = counter_;
        }
    ready_ = true;
}

const std::uint32_t* MapOverview::pixels(Palette p) const {
    const auto& v = p == Palette::Tiles ? tiles_ : radar_;
    return v.empty() ? nullptr : v.data();
}

const std::uint8_t* MapOverview::explored(int side) const {
    const auto& v = explored_[std::size_t(side & 7)];
    if (!v.empty()) return v.data();
    return unseen_.empty() ? nullptr : unseen_.data();
}

std::uint64_t MapOverview::exploredRevision(int side) const { return exploredSideRev_[std::size_t(side & 7)]; }

std::uint64_t MapOverview::changes(std::uint64_t since, std::vector<SDL_Rect>& dirty) const {
    if (!ready_) return counter_;
    if (since == 0 || since < generationStart_) {
        dirty.push_back(SDL_Rect{0, 0, w_, h_});
        return counter_;
    }
    for (int by = 0; by < bh_; ++by)
        for (int bx = 0; bx < bw_; ++bx)
            if (blockRev_[std::size_t(by) * std::size_t(bw_) + std::size_t(bx)] > since) {
                SDL_Rect r;
                blockRect(bx, by, r);
                dirty.push_back(r);
            }
    return counter_;
}

std::uint64_t MapOverview::exploredChanges(int side, std::uint64_t since, std::vector<SDL_Rect>& dirty) const {
    if (!ready_) return counter_;
    if (since == 0 || since < generationStart_) {
        dirty.push_back(SDL_Rect{0, 0, w_, h_});
        return counter_;
    }
    const auto& rev = exploredRev_[std::size_t(side & 7)];
    for (int by = 0; by < bh_; ++by)
        for (int bx = 0; bx < bw_; ++bx)
            if (rev[std::size_t(by) * std::size_t(bw_) + std::size_t(bx)] > since) {
                SDL_Rect r;
                blockRect(bx, by, r);
                dirty.push_back(r);
            }
    return counter_;
}

MapOverview::OverviewWindow MapOverview::window(int side, int cellX, int cellY, int cells, Palette p) {
    OverviewWindow out;
    if (cells <= 0) return out;
    auto origin = [cells](int centre, int size) {
        if (size < cells) return -(cells - size) / 2;
        return std::clamp(centre - cells / 2, 0, size - cells);
    };
    out.originX = origin(cellX, w_);
    out.originY = origin(cellY, h_);
    out.cells = cells;
    out.revision = counter_;
    const std::size_t n = std::size_t(cells) * std::size_t(cells);
    winPx_.assign(n, 0xFF000000u);
    winMask_.assign(n, 0);
    const std::uint32_t* src = pixels(p);
    const std::uint8_t* mask = explored(side);
    if (src && mask)
        for (int y = 0; y < cells; ++y) {
            const int my = out.originY + y;
            if (my < 0 || my >= h_) continue;
            const int x0 = std::max(0, -out.originX), x1 = std::min(cells, w_ - out.originX);
            if (x1 <= x0) continue;
            const std::size_t s = std::size_t(my) * std::size_t(w_) + std::size_t(out.originX + x0);
            const std::size_t d = std::size_t(y) * std::size_t(cells) + std::size_t(x0);
            std::memcpy(&winPx_[d], src + s, std::size_t(x1 - x0) * sizeof(std::uint32_t));
            std::memcpy(&winMask_[d], mask + s, std::size_t(x1 - x0));
        }
    out.pixels = winPx_.data();
    out.explored = winMask_.data();
    return out;
}

}  // namespace d2k::render
