#pragma once
// Decoration props in Enhanced 2D (docs/decoration-props.md): the top-down sprite rendered from each prop's model
// (models/props/<id>.png of an art pack, render/decor_assets.hpp), drawn on the ground after the terrain and before
// every object, centred on the prop's footprint, turned by its yaw. A sprite is 64 px per cell (2 per world px) and
// may be larger than the footprint (shadow, overhang). Props without a sprite are not in the layer (their tiles stay).

#include "render/decor_props.hpp"

#include <map>
#include <string>

struct SDL_Renderer;
struct SDL_Texture;

namespace d2k::game {
class World;
}

namespace d2k::render::decor {

class Sprites {
public:
    explicit Sprites(SDL_Renderer* r) : r_(r) {}
    ~Sprites();
    Sprites(const Sprites&) = delete;
    Sprites& operator=(const Sprites&) = delete;
    // The layer to draw (nullptr = nothing); loads the sprites of its props (firstPack: searched first).
    void setLayer(const Layer* layer, const std::string& firstPack = {});
    // camX / camY: world px at the view's top-left, zoom: screen px per world px.
    void draw(const game::World& w, float camX, float camY, float zoom, int viewW, int viewH) const;

private:
    struct Tex {
        SDL_Texture* t = nullptr;
        int w = 0, h = 0;
    };
    SDL_Renderer* r_;
    const Layer* layer_ = nullptr;
    std::map<std::string, Tex> tex_;
};

}  // namespace d2k::render::decor
