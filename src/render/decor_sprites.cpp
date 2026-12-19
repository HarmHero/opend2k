#include "render/decor_sprites.hpp"

#include "game/world.hpp"
#include "render/decor_assets.hpp"

#include <SDL3/SDL.h>

#include <algorithm>

namespace d2k::render::decor {

Sprites::~Sprites() {
    for (auto& [id, t] : tex_)
        if (t.t) SDL_DestroyTexture(t.t);
}

void Sprites::setLayer(const Layer* layer, const std::string& firstPack) {
    layer_ = layer;
    if (!layer) return;
    for (const auto& in : layer->instances()) {
        const std::string id = in.def().prop;
        if (tex_.count(id)) continue;
        Tex& t = tex_[id];
        const std::string path = propSpritePath(id, firstPack);
        if (path.empty()) continue;
        if (SDL_Surface* s = SDL_LoadPNG(path.c_str())) {
            t.t = SDL_CreateTextureFromSurface(r_, s);
            t.w = s->w, t.h = s->h;
            SDL_DestroySurface(s);
            if (t.t) {
                SDL_SetTextureBlendMode(t.t, SDL_BLENDMODE_BLEND);
                SDL_SetTextureScaleMode(t.t, SDL_SCALEMODE_LINEAR);
            }
        }
        SDL_Log("Decoration props (2D): %s %s", id.c_str(), t.t ? "sprite loaded" : "sprite not readable");
    }
}

void Sprites::draw(const game::World& w, float camX, float camY, float zoom, int viewW, int viewH) const {
    if (!layer_ || layer_->empty()) return;
    const TileFn tileAt = [&w](int x, int y) { return int(w.cell(x, y).tile & 0x0FFF); };
    for (const auto& in : layer_->instances()) {
        const auto it = tex_.find(in.def().prop);
        if (it == tex_.end() || !it->second.t) continue;
        if (!layer_->standing(in, tileAt)) continue;
        const float s = in.scale() * 0.5f * zoom;  // 2 sprite px per world px
        const float dw = float(it->second.w) * s, dh = float(it->second.h) * s;
        const float cx = (in.centreX() - camX) * zoom, cy = (in.centreY() - camY) * zoom;
        if (cx + dw < 0 || cy + dh < 0 || cx - dw > float(viewW) || cy - dh > float(viewH)) continue;
        const SDL_FRect dst{cx - dw * 0.5f, cy - dh * 0.5f, dw, dh};
        SDL_RenderTextureRotated(r_, it->second.t, nullptr, &dst, double(in.def().yaw), nullptr, SDL_FLIP_NONE);
    }
}

}  // namespace d2k::render::decor
