#pragma once

#include "render/model_sheet.hpp"
#include "render3d/models.hpp"

namespace d2k::render {
struct Camera;
struct ModArt;
struct SpriteShadowWarp;
}

namespace d2k::render3d {

// GPU targets shared by the two Enhanced sprite passes. Both render on
// the SDL device, with premultiplied colour and a separate shadow tile.
class ModelAtlas {
protected:
    ModelAtlas(SDL_Renderer* r, SDL_GPUDevice* dev, const formats::Templates& t, const formats::HouseColours& colours);
    virtual ~ModelAtlas();
    ModelAtlas(const ModelAtlas&) = delete;
    ModelAtlas& operator=(const ModelAtlas&) = delete;
    bool initTargets(int samples);
    void frame(ModelFrame& f, PointLightsU& lights, const game::World& world, int playerSide, float phase, float dt);
    bool renderTiles(ModelFrame& f, render::ModelSheet& sheet, const render::SpriteShadowWarp& shadows);
    SDL_Renderer* renderer_;
    SDL_GPUDevice* dev_;
    ModelRenderer models_;
    int limit_ = 1024;
    bool failed_ = false;
private:
    virtual void prepareEffects(SDL_GPUCommandBuffer*, ModelFrame&, PointLightsU&) {}
    virtual void drawEffects(SDL_GPURenderPass*, SDL_GPUCommandBuffer*) {}
    bool allocate(int size);
    void freeTargets();
    bool draw(const ModelFrame& f, int edge);
    SDL_Texture* texture_ = nullptr;
    SDL_GPUTexture* colour_ = nullptr;
    SDL_GPUTexture* depth_ = nullptr;
    SDL_GPUTexture* msaa_ = nullptr;
    SDL_GPUTexture* dummyShadow_ = nullptr;
    SDL_GPUSampler* comparison_ = nullptr;
    SDL_GPUTextureFormat depthFormat_ = SDL_GPU_TEXTUREFORMAT_INVALID;
    SDL_GPUSampleCount samples_ = SDL_GPU_SAMPLECOUNT_1;
    int allocated_ = 0;
};

}  // namespace d2k::render3d
