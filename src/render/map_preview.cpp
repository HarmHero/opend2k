#include "render/map_preview.hpp"
#include "render/map_overview.hpp"
#include "render/radar_view.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <exception>

namespace d2k::render {

void MapPreview::clear() {
    if (tex_) SDL_DestroyTexture(tex_);
    tex_ = nullptr;
    w_ = h_ = 0;
    spawns_.clear();
}

MapPreview::~MapPreview() {
    if (tex_) SDL_DestroyTexture(tex_);
}

void MapPreview::build(const formats::MapFile& map, const std::string& tilesetPath) {
    auto it = tileColours_.find(tilesetPath);
    if (it == tileColours_.end()) {
        std::vector<formats::Rgba> colours;
        try {
            const auto tiles = formats::loadR16(tilesetPath);
            colours.resize(tiles.frames.size(), 0xFF000000u);
            for (std::size_t i = 0; i < tiles.frames.size(); ++i) {
                const auto px = formats::decodeFrame(tiles, tiles.frames[i], false);
                if (px.empty()) continue;
                std::uint64_t r = 0, g = 0, b = 0;
                for (auto c : px) {
                    r += c & 0xFF;
                    g += (c >> 8) & 0xFF;
                    b += (c >> 16) & 0xFF;
                }
                const auto n = px.size();
                colours[i] = 0xFF000000u | std::uint32_t(b / n) << 16 | std::uint32_t(g / n) << 8 | std::uint32_t(r / n);
            }
        } catch (const std::exception& e) {
            SDL_Log("Map preview: %s", e.what());
        }
        it = tileColours_.emplace(tilesetPath, std::move(colours)).first;
    }
    auto image = MapOverview::preview(map, it->second);
    if (image.pixels.empty()) {
        clear();
        return;
    }
    if (!tex_ || w_ != map.width || h_ != map.height || step_ != image.cellsPerTexel) {
        clear();
        w_ = map.width;
        h_ = map.height;
        step_ = image.cellsPerTexel;
        tex_ = SDL_CreateTexture(r_, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, image.width, image.height);
        if (tex_) SDL_SetTextureScaleMode(tex_, radar::largeMap(w_, h_) ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST);
    }
    spawns_ = std::move(image.spawns);
    if (tex_ && !SDL_UpdateTexture(tex_, nullptr, image.pixels.data(), image.width * 4)) clear();
}

SDL_FRect MapPreview::drawTerrain(const SDL_FRect& area) const {
    if (!tex_ || w_ <= 0 || h_ <= 0 || area.w <= 0 || area.h <= 0) return {};
    const float s = std::min(area.w / w_, area.h / h_);
    const float mw = w_ * s, mh = h_ * s;
    const SDL_FRect dst{std::round(area.x + (area.w - mw) / 2), std::round(area.y + (area.h - mh) / 2), mw, mh};
    const SDL_FRect src{0, 0, float(w_) / step_, float(h_) / step_};
    SDL_RenderTexture(r_, tex_, step_ > 1 ? &src : nullptr, &dst);
    return dst;
}

void MapPreview::draw(const SDL_FRect& area) const {
    const auto dst = drawTerrain(area);
    if (dst.w <= 0) return;
    const float s = dst.w / w_;
    const float d = std::max(4.0f, s * 3);
    for (const auto& sp : spawns_) {
        const float cx = dst.x + (sp[0] + 0.5f) * s, cy = dst.y + (sp[1] + 0.5f) * s;
        const SDL_FRect o{cx - d / 2 - 1, cy - d / 2 - 1, d + 2, d + 2};
        SDL_SetRenderDrawColor(r_, 0, 0, 0, 220);
        SDL_RenderFillRect(r_, &o);
        const SDL_FRect in{cx - d / 2, cy - d / 2, d, d};
        SDL_SetRenderDrawColor(r_, 255, 230, 120, 255);
        SDL_RenderFillRect(r_, &in);
    }
}

}  // namespace d2k::render
