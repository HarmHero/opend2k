#pragma once

#include "render/infantry_sheet.hpp"
#include "render3d/model_atlas.hpp"

namespace d2k::render {
struct Camera;
struct ModArt;
struct SpriteShadowWarp;
}

namespace d2k::render3d {

// Enhanced 2D only. Render the visible rigs once into a transparent sheet on the
// existing GPU device. MapRenderer composites each square at its usual position
// in the display list, including between the back and front parts of a building.
class InfantryAtlas : private ModelAtlas {
public:
    static std::unique_ptr<InfantryAtlas> create(SDL_Renderer* renderer, const formats::Templates& t,
                                                 const formats::HouseColours& colours, const render::ModArt& mod,
                                                 const std::string& pack, int samples,
                                                 const std::string& previous = {});  // ModelRenderer::setPreviousPack
    const render::InfantrySheet* prepare(const game::World& world, const render::Camera& cam, int width, int height,
                                         int playerSide, float scale, float phase, float dt,
                                         const render::SpriteShadowWarp& shadows);
    const render::InfantrySheet* sources() const { return failed_ ? nullptr : &sheet_; }
    void reset() { models_.settle(); }

private:
    using ModelAtlas::ModelAtlas;
    bool init(const render::ModArt& mod, const std::string& pack, int samples, const std::string& previous);
    bool gather(const ModelFrame& f, const render::Camera& cam, int width, int height);

    render::InfantrySheet sheet_;
    struct Occupant {
        int side, index;
        render::InfantrySheet::Door door;
        std::optional<render::InfantrySheet::Offset> tip;
    };
    std::vector<Occupant> units_;
};

}  // namespace d2k::render3d
