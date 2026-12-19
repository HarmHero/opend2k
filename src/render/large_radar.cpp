#include "render/large_radar.hpp"

#include <algorithm>
#include "render/fog_view.hpp"
#include "render/side_colour.hpp"

namespace d2k::render::radar {
namespace {
constexpr std::uint32_t black = 0xff000000u;
constexpr std::uint32_t darken(std::uint32_t p) { return black | ((p & 0x00fefefeu) >> 1); }
std::uint32_t rememberedTerrain(std::uint32_t ground, int x, int y) {
    const auto dust = radarDust(x, y);
    const auto a = dust >> 24;
    auto mix = [&](int k) { return (((ground >> k & 255) * (255 - a) + (dust >> k & 255) * a + 127) / 255) << k; };
    return black | mix(16) | mix(8) | mix(0);
}
}  // namespace

bool Image::visible(int x, int y, bool unit) const {
    if (x < 0 || y < 0 || x >= mapW_ || y >= mapH_) return false;
    const auto value = mask_[std::size_t(y / step_) * w_ + x / step_];
    // Partial texels are black on reduced maps. At 1:1, an edge variant
    // reveals terrain but must not give away a unit dot.
    return value == 255 || (!unit && step_ == 1 && value != 0);
}

std::uint32_t Image::rememberedRadar(int x, int y) const {
    // The 1:1 window moves independently of the enhanced texture.
    // Never use live spice flags to fill its unseen portion.
    if (radar_.empty() || step_ != 1 || !visible(x, y, false)) return black;
    return radar_[std::size_t(y) * w_ + x];
}

const std::vector<SDL_Rect>& Image::sync(const MapOverview& source, int side, const game::FogOfWar* fog) {
    dirty_.clear();
    if (!source.ready()) return dirty_;
    const bool reset = viewer_ != side || generation_ != source.generation() || w_ != source.width() || h_ != source.height() ||
                       step_ != source.cellsPerTexel();
    if (reset) {
        viewer_ = side;
        generation_ = source.generation();
        last_ = fogFrame_ = 0;
        w_ = source.width();
        h_ = source.height();
        mapW_ = source.mapWidth();
        mapH_ = source.mapHeight();
        step_ = std::max(1, source.cellsPerTexel());
        const auto count = std::size_t(w_) * h_;
        pixels_.assign(count, black);
        known_.assign(count, 0);
        mask_.assign(count, 0);
    }
    if (reset || !fog) radar_.clear();
    const auto* radar = fog && step_ == 1 ? source.pixels(MapOverview::Palette::OriginalRadar) : nullptr;
    if (radar && radar_.empty()) radar_.resize(pixels_.size());
    const auto frame = fog ? fog->frame() : 0;
    const bool missedFog = frame != fogFrame_ && (!frame || !fogFrame_ || frame != fogFrame_ + 1);
    // changes() includes mask changes. Convert the cell bounds once, rounding
    // the end up when a dirty cell straddles the last reduced texel.
    last_ = source.changes(missedFog ? 0 : last_, dirty_);
    for (auto& d : dirty_) {
        const int right = std::min(w_, (d.x + d.w + step_ - 1) / step_);
        const int bottom = std::min(h_, (d.y + d.h + step_ - 1) / step_);
        d.x /= step_;
        d.y /= step_;
        d.w = right - d.x;
        d.h = bottom - d.y;
    }
    if (fog && !missedFog && frame != fogFrame_) {
        constexpr int block = MapOverview::kBlock;
        const int columns = (w_ + block - 1) / block;
        std::vector<std::uint8_t> touched(std::size_t(columns) * ((h_ + block - 1) / block));
        for (auto span : fog->changes()) {
            const int by = span.y / step_ / block;
            for (int bx = span.x0 / step_ / block; bx <= (span.x1 - 1) / step_ / block; ++bx) {
                const int x = bx * block, y = by * block;
                if (x >= w_ || y >= h_) continue;
                auto& used = touched[std::size_t(by) * columns + bx];
                if (used) continue;
                used = 1;
                const SDL_Rect box{x, y, std::min(w_ - x, block), std::min(h_ - y, block)};
                if (!std::any_of(dirty_.begin(), dirty_.end(),
                                 [&](const auto& r) { return r.x <= x && r.y <= y && r.x + r.w >= x + box.w && r.y + r.h >= y + box.h; }))
                    dirty_.push_back(box);
            }
        }
    }
    fogFrame_ = frame;
    const auto* tiles = source.pixels();
    const auto* explored = source.explored(side);
    for (const auto& d : dirty_)
        for (int y = d.y; y < d.y + d.h; ++y)
            for (int x = d.x; x < d.x + d.w; ++x) {
                const std::size_t i = std::size_t(y) * w_ + x;
                const auto mask = mask_[i] = explored[i];
                if (!mask || (step_ > 1 && mask != 255)) {
                    pixels_[i] = black;
                    known_[i] = 0;
                    if (radar) radar_[i] = 0;
                    continue;
                }
                bool grey = false;
                if (fog) {
                    for (int ty = y * step_; ty < std::min((y + 1) * step_, mapH_) && !grey; ++ty)
                        for (int tx = x * step_; tx < std::min((x + 1) * step_, mapW_); ++tx)
                            if (fog->fogged(tx, ty)) {
                                grey = true;
                                break;
                            }
                }
                // A scout leaving sight must not show later changes under fog.
                if (!grey || !known_[i]) known_[i] = tiles[i];
                if (radar && (!grey || !radar_[i])) radar_[i] = radar[i];
                pixels_[i] = grey ? rememberedTerrain(known_[i], x * step_, y * step_) : known_[i];
            }
    return dirty_;
}

Large::Large(const std::vector<std::uint32_t>& tiles, int w, int h) : source_(tiles, {}) { view.reset(w, h); }
Large::~Large() {
    if (texture_) SDL_DestroyTexture(texture_);
}

void Large::invalidate() {
    active_ = false;
    side_ = -1;
    source_.forgetWorld();
    uploadAll_ = true;
    pending_.clear();
    units_.clear();
    buildings_.clear();
    view.fit();
    pointer = {};
    aim = {};
}
void Large::prepare(const game::World& w, int viewer, const formats::HouseColours& colours, const game::FogOfWar* fog, bool enabled) {
    if (!enabled) {
        active_ = false;
        units_.clear();
        buildings_.clear();
        return;
    }
    if (!active_ || tick_ != w.gameTicks() || side_ != viewer || !source_.ready()) {
        source_.update(w, viewer);
        tick_ = w.gameTicks();
    }
    side_ = viewer;
    active_ = source_.ready();
    if (!active_) return;
    const auto& changes = image_.sync(source_, viewer, fog);
    // When the 1:1 radar has been up for a long time a full refresh on
    // switching styles is cheaper than keeping an unbounded update history.
    if (!uploadAll_) {
        if (changes.size() + pending_.size() > 128) uploadAll_ = true;
        else pending_.insert(pending_.end(), changes.begin(), changes.end());
    }
    objects(w, colours, fog);
}

void Large::objects(const game::World& w, const formats::HouseColours& colours, const game::FogOfWar* fog) {
    units_.clear();
    buildings_.clear();
    auto sideInk = [&](int side) {
        const int row = sideColour(w, side);
        return colours[row >= 0 && row < formats::kColourRows ? row : 0][8];
    };
    auto structure = [&](const game::Building& b) {
        const auto mask = w.buildingTemplate(b).tilesOccupiedSolid;
        const auto ink = sideInk(b.side);
        for (int i = 0; i < 16; ++i) {
            if (!(mask & (1u << i))) continue;
            const int x = b.tileX + i % 4, y = b.tileY + i / 4;
            if (!image_.visible(x, y, false)) continue;
            const bool grey = fog && fog->fogged(x, y);
            buildings_.push_back({x, y, grey ? darken(ink) : ink});
        }
    };
    for (int s = 0; s < int(w.sides().size()); ++s) {
        const auto& sd = w.sides()[s];
        for (int i = sd.firstBuilding; i != -1; i = sd.nextObject(i)) {
            const auto& b = sd.buildings[i];
            if (b.alive && !(fog && fog->hidesBuilding(w, b))) structure(b);
        }
        const auto ink = sideInk(s);
        for (int i = sd.firstUnit; i != -1; i = sd.nextObject(i)) {
            const auto& u = sd.units[i];
            if (!u.alive || !image_.visible(u.tileX(), u.tileY(), true) || (fog && fog->hidesUnit(w, u))) continue;
            const auto& t = w.unitTemplate(u);
            const auto kind = mark(0, u.flags, t.specialBehavior, t.isInfantry, s == side_);
            if (kind == Mark::None) continue;
            units_.push_back({u.posX / (65536. * 32), u.posY / (65536. * 32), ink, kind, flash(u.lastAttacked, w.gameTicks())});
        }
    }
    if (fog)
        for (const auto& b : fog->ghosts()) structure(b);
}

void Large::classic(int centreX, int centreY, std::vector<std::uint32_t>& dst) {
    constexpr int n = kClassicSpan;
    dst.assign(n * n, black);
    if (!active_) return;
    const auto win = source_.window(side_, centreX, centreY, n, MapOverview::Palette::OriginalRadar);
    if (!win.pixels || !win.explored) return;
    const auto* fog = currentFog();
    for (int y = 0; y < n; ++y)
        for (int x = 0; x < n; ++x) {
            const int i = y * n + x;
            if (!win.explored[i]) continue;
            const int tx = win.originX + x, ty = win.originY + y;
            dst[i] = fog && fog->fogged(tx, ty) ? darken(image_.rememberedRadar(tx, ty)) : win.pixels[i];
        }
    auto dot = [&](int x, int y, std::uint32_t colour, bool unit) {
        x -= win.originX;
        y -= win.originY;
        if (x < 0 || y < 0 || x >= n || y >= n) return;
        const int i = y * n + x;
        if (win.explored[i] >= (unit ? 255 : 1)) dst[i] = colour;
    };
    for (const auto& b : buildings_) dot(b.x, b.y, b.colour, false);
    for (const auto& u : units_) dot(int(u.x), int(u.y), u.kind == Mark::Worm ? 0xFFA5B5C6u : u.colour, true);
}

void Large::drawTerrain(SDL_Renderer* r, float alpha) {
    if (!active_ || !view.ready()) return;
    if (!texture_) {
        texture_ = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, image_.width(), image_.height());
        if (!texture_) return;
        SDL_SetTextureBlendMode(texture_, SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(texture_, SDL_SCALEMODE_LINEAR);
        uploadAll_ = true;
    }
    const int stride = image_.width();
    if (uploadAll_) {
        if (!SDL_UpdateTexture(texture_, nullptr, image_.pixels(), stride * 4)) return;
        uploadAll_ = false;
    } else
        for (const auto& d : pending_) {
            if (!SDL_UpdateTexture(texture_, &d, image_.pixels() + std::size_t(d.y) * stride + d.x, stride * 4)) {
                uploadAll_ = true;
                return;
            }
        }
    pending_.clear();
    auto rect = [](Rect b) { return SDL_FRect{float(b.x), float(b.y), float(b.w), float(b.h)}; };
    const SDL_FRect src = rect(view.texels(image_.step())), dst = rect(view.destination());
    SDL_SetTextureAlphaModFloat(texture_, alpha);
    SDL_RenderTexture(r, texture_, &src, &dst);
    // At full-map scale a building can be smaller than one pixel. Batch the
    // occupied cells, clipped to the fitted area, then draw the moving units.
    boxes_.clear();
    const float h = std::max(.9f, float(view.scale()) * .51f);
    for (const auto& b : buildings_) {
        const auto pt = view.project(b.x + .5, b.y + .5);
        const float x0 = std::max(dst.x, float(pt.x) - h), x1 = std::min(dst.x + dst.w, float(pt.x) + h);
        const float y0 = std::max(dst.y, float(pt.y) - h), y1 = std::min(dst.y + dst.h, float(pt.y) + h);
        if (x1 <= x0 || y1 <= y0) continue;
        const SDL_FColor c{(b.colour & 255u) / 255.f, ((b.colour >> 8) & 255u) / 255.f, ((b.colour >> 16) & 255u) / 255.f, alpha};
        for (int k : {0, 1, 2, 1, 3, 2}) boxes_.push_back({{k & 1 ? x1 : x0, k & 2 ? y1 : y0}, c, {}});
    }
    if (!boxes_.empty()) SDL_RenderGeometry(r, nullptr, boxes_.data(), int(boxes_.size()), nullptr, 0);
}
}  // namespace d2k::render::radar
