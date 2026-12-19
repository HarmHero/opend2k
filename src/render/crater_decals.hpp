#pragma once
// Modern craters (render/effects_craters.cpp): the simulation's terrain damage per cell (cell.damage
// > 0x10 on rock / sand, exactly where the original draws its crater sprite) as soft lit dents. Used
// wherever the ground is the designed terrain (Enhanced 2D Designed / Faithful, 3D designed terrain),
// whatever the effects setting: the original crater sprites carry the original sand / rock pixels
// around the hole and showed as pixelated squares on the designed ground (Slon, Discord 2026-12-18).
// The original tiles (Graphics: Original, Terrain Original / Upscaled, the 3D tile terrain, the
// classic view) keep the original sprites. Purely presentational.

#include "game/world.hpp"

#include <cstdint>
#include <vector>

struct SDL_Renderer;
struct SDL_Texture;

namespace d2k::render {

class TileAtlas;
struct Camera;

class CraterDecals {
public:
    explicit CraterDecals(SDL_Renderer* r);
    ~CraterDecals();
    CraterDecals(const CraterDecals&) = delete;
    CraterDecals& operator=(const CraterDecals&) = delete;

    // Each decal is two layers of texture(): the ground layer (u0..v1) tinted `tint`, then the
    // soot layer (u0, sv0, u1, sv1) in white at alpha `soot`; centred on (x, y), size x size world
    // px, not rotated (the shading is lit from the north-west, like the terrain).
    struct Decal {
        float x = 0, y = 0, size = 0;
        float u0 = 0, v0 = 0, u1 = 0, v1 = 0, sv0 = 0, sv1 = 0;
        std::uint32_t tint = 0;
        float soot = 1;
    };
    // The craters of the cell range (tiles); `atlas` gives the cells' material colour (nullptr: a
    // default sand colour).
    void decals(const game::World& w, const TileAtlas* atlas, bool showShroud, int x0, int y0, int x1, int y1,
                std::vector<Decal>& out) const;
    SDL_Texture* texture() const { return tex_; }
    // 2D: the craters of the cell range (tiles) over the baked terrain, instead of the sprites.
    void draw(const game::World& w, const TileAtlas& atlas, const Camera& cam, int x0, int y0, int x1, int y1,
              bool showShroud);

private:
    SDL_Renderer* r_;
    SDL_Texture* tex_ = nullptr;
    std::vector<Decal> scratch_;
    void buildTexture();
};

}  // namespace d2k::render
