#pragma once
#include "render/map_overview.hpp"
#include "render/radar_detail.hpp"
#include "render/radar_view.hpp"
#include "game/fog.hpp"
#include "formats/bintables.hpp"
#include <SDL3/SDL_render.h>

namespace d2k::render::radar {

// A private copy of the current viewer's masked terrain. No unit or building is
// burned into it. Rectangles refer to overview texels, not world tiles.
class Image {
public:
    const std::vector<SDL_Rect>& sync(const MapOverview& source, int side, const game::FogOfWar* fog);
    const std::uint32_t* pixels() const { return pixels_.data(); }
    int width() const { return w_; }
    int height() const { return h_; }
    int step() const { return step_; }
    bool visible(int x, int y, bool unit) const;
    std::uint32_t rememberedRadar(int x, int y) const;

private:
    int w_ = 0, h_ = 0, mapW_ = 0, mapH_ = 0, step_ = 1, viewer_ = -1;
    std::uint64_t generation_ = 0, last_ = 0, fogFrame_ = 0;
    std::vector<SDL_Rect> dirty_;
    std::vector<std::uint32_t> pixels_, known_, radar_;
    std::vector<std::uint8_t> mask_;
};

// A session owns one source for both graphics modes. No SDL texture is needed
// for the 1:1 radar. Unit marks remain separate from incremental terrain uploads.
struct Dot {
    double x, y;
    std::uint32_t colour;
    Mark kind;
    bool flash;
};

class Large {
public:
    Large(const std::vector<std::uint32_t>& tiles, int width, int height);
    ~Large();
    Large(const Large&) = delete;
    Large& operator=(const Large&) = delete;
    // Called with the canonical shroud planes, before the per-view swap.
    void prepare(const game::World& w, int viewer, const formats::HouseColours& colours, const game::FogOfWar* fog, bool enabled);
    void invalidate();
    void drawTerrain(SDL_Renderer* r, float alpha);
    void classic(int centreX, int centreY, std::vector<std::uint32_t>& dst);
    bool active() const { return active_; }
    const std::vector<Dot>& units() const { return units_; }
    View view;
    Pointer pointer;
    Aim aim;

private:
    struct Cell {
        int x, y;
        std::uint32_t colour;
    };
    void objects(const game::World& w, const formats::HouseColours& colours, const game::FogOfWar* fog);
    MapOverview source_;
    Image image_;
    SDL_Texture* texture_ = nullptr;
    std::vector<SDL_Rect> pending_;
    bool uploadAll_ = true, active_ = false;
    std::vector<Dot> units_;
    std::vector<Cell> buildings_;
    std::vector<SDL_Vertex> boxes_;
    int side_ = -1;
    std::uint32_t tick_ = 0;
};
}  // namespace d2k::render::radar
