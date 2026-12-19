#include "render3d/model_atlas.hpp"

#include "game/world.hpp"
#include "render/frame_probe.hpp"
#include "render/lighting.hpp"
#include "render/map_renderer.hpp"
#include "render/mod_art.hpp"
#include "render/side_colour.hpp"
#include "render3d/gpu.hpp"
#include "render3d/lights.hpp"
#include "render3d/shader_blobs.hpp"

#include <algorithm>
#include <cmath>

namespace d2k::render3d {
namespace {
constexpr auto kColour = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;

SDL_GPUTexture* target(SDL_GPUDevice* dev, int w, int h, SDL_GPUTextureFormat format, SDL_GPUTextureUsageFlags usage,
                       SDL_GPUSampleCount samples = SDL_GPU_SAMPLECOUNT_1) {
    SDL_GPUTextureCreateInfo ci{};
    ci.type = SDL_GPU_TEXTURETYPE_2D;
    ci.format = format;
    ci.usage = usage;
    ci.width = Uint32(w);
    ci.height = Uint32(h);
    ci.layer_count_or_depth = 1;
    ci.num_levels = 1;
    ci.sample_count = samples;
    return SDL_CreateGPUTexture(dev, &ci);
}
}  // namespace

ModelAtlas::ModelAtlas(SDL_Renderer* r, SDL_GPUDevice* dev, const formats::Templates& t,
                             const formats::HouseColours& colours)
    : renderer_(r), dev_(dev), models_(t, colours) {}

ModelAtlas::~ModelAtlas() {
    freeTargets();
    if (comparison_) SDL_ReleaseGPUSampler(dev_, comparison_);
    if (dummyShadow_) SDL_ReleaseGPUTexture(dev_, dummyShadow_);
}

bool ModelAtlas::initTargets(int samples) {
    const auto usage = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
    for (auto format : {SDL_GPU_TEXTUREFORMAT_D32_FLOAT, SDL_GPU_TEXTUREFORMAT_D16_UNORM})
        if (SDL_GPUTextureSupportsFormat(dev_, format, SDL_GPU_TEXTURETYPE_2D, usage)) {
            depthFormat_ = format;
            break;
        }
    if (depthFormat_ == SDL_GPU_TEXTUREFORMAT_INVALID ||
        !SDL_GPUTextureSupportsFormat(dev_, kColour, SDL_GPU_TEXTURETYPE_2D,
                                      SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER)) return false;
#if defined(__ANDROID__) || defined(SDL_PLATFORM_IOS) || defined(SDL_PLATFORM_TVOS)
    (void)samples;
    limit_ = 512;
#else
    for (auto quality : {SDL_GPU_SAMPLECOUNT_4, SDL_GPU_SAMPLECOUNT_2})
        if (samples >= (1 << int(quality)) && SDL_GPUTextureSupportsSampleCount(dev_, kColour, quality) &&
            SDL_GPUTextureSupportsSampleCount(dev_, depthFormat_, quality)) {
            samples_ = quality;
            break;
        }
    if (samples <= 1) limit_ /= 2;
#endif
    // model_fs binds a depth sampler even when its shadow-map branch is disabled.
    dummyShadow_ = target(dev_, 1, 1, depthFormat_, usage);
    SDL_GPUSamplerCreateInfo si{};
    si.min_filter = si.mag_filter = SDL_GPU_FILTER_NEAREST;
    si.address_mode_u = si.address_mode_v = si.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    si.enable_compare = true;
    si.compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL;
    comparison_ = SDL_CreateGPUSampler(dev_, &si);
    if (!dummyShadow_ || !comparison_) return false;
    return true;
}

void ModelAtlas::freeTargets() {
    if (texture_) SDL_DestroyTexture(texture_);
    texture_ = nullptr;
    for (auto* tex : {msaa_, depth_, colour_})
        if (tex) SDL_ReleaseGPUTexture(dev_, tex);
    msaa_ = depth_ = colour_ = nullptr;
    allocated_ = 0;
}

bool ModelAtlas::allocate(int size) {
    if (size <= allocated_) return true;
    freeTargets();
    // Keep an atlas across frames and grow it in small increments as more objects enter view.
    const int h = ((size + 127) / 128) * 128, w = 2 * h;
    colour_ = target(dev_, w, h, kColour, SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET);
    depth_ = target(dev_, w, h, depthFormat_, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET, samples_);
    if (!colour_ || !depth_) return false;
    if (samples_ != SDL_GPU_SAMPLECOUNT_1) {
        msaa_ = target(dev_, w, h, kColour, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET, samples_);
        if (!msaa_) return false;
    }
    const SDL_PropertiesID props = SDL_CreateProperties();
    SDL_SetPointerProperty(props, SDL_PROP_TEXTURE_CREATE_GPU_TEXTURE_POINTER, colour_);
    SDL_SetNumberProperty(props, SDL_PROP_TEXTURE_CREATE_FORMAT_NUMBER, SDL_PIXELFORMAT_ABGR8888);
    SDL_SetNumberProperty(props, SDL_PROP_TEXTURE_CREATE_ACCESS_NUMBER, SDL_TEXTUREACCESS_STATIC);
    SDL_SetNumberProperty(props, SDL_PROP_TEXTURE_CREATE_WIDTH_NUMBER, w);
    SDL_SetNumberProperty(props, SDL_PROP_TEXTURE_CREATE_HEIGHT_NUMBER, h);
    texture_ = SDL_CreateTextureWithProperties(renderer_, props);
    SDL_DestroyProperties(props);
    // Resolving multisampled coverage against transparent black premultiplies the edges.
    if (!texture_ || !SDL_SetTextureBlendMode(texture_, SDL_BLENDMODE_BLEND_PREMULTIPLIED) ||
        !SDL_SetTextureScaleMode(texture_, SDL_SCALEMODE_LINEAR)) return false;
    allocated_ = h;
    return true;
}

bool ModelAtlas::draw(const ModelFrame& f, int edge) {
    if (!allocate(edge)) return false;
    SDL_GPUCommandBuffer* cmd = gpuAcquire(dev_, "Enhanced models");
    if (!cmd) return false;
    if (!models_.uploadPalette(cmd)) {
        SDL_CancelGPUCommandBuffer(cmd);
        return false;
    }
    ModelFrame lit = f;
    PointLightsU lights = *f.lights;
    lit.lights = &lights;
    prepareEffects(cmd, lit, lights);
    SDL_GPUColorTargetInfo colour{};
    colour.texture = msaa_ ? msaa_ : colour_;
    colour.load_op = SDL_GPU_LOADOP_CLEAR;
    colour.store_op = msaa_ ? SDL_GPU_STOREOP_RESOLVE : SDL_GPU_STOREOP_STORE;
    colour.resolve_texture = msaa_ ? colour_ : nullptr;
    SDL_GPUDepthStencilTargetInfo depth{};
    depth.texture = depth_;
    depth.clear_depth = 1;
    depth.load_op = SDL_GPU_LOADOP_CLEAR;
    depth.store_op = SDL_GPU_STOREOP_DONT_CARE;
    depth.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
    depth.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
    SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, &colour, 1, &depth);
    if (!pass) {
        SDL_CancelGPUCommandBuffer(cmd);
        return false;
    }
    const SDL_GPUViewport vp{0, 0, 2.f * edge, float(edge), 0, 1};
    SDL_SetGPUViewport(pass, &vp);
    const int calls = models_.draw(pass, cmd, lit);
    const SDL_Rect bodies{0, 0, edge, edge};
    SDL_SetGPUScissor(pass, &bodies);
    drawEffects(pass, cmd);
    SDL_EndGPURenderPass(pass);
    if (gpuSync3dFence()) {
        auto* fence = gpuSubmitWithFence(cmd, "Enhanced models");
        if (!fence) return false;
        const bool ok = SDL_WaitForGPUFences(dev_, true, &fence, 1);
        SDL_ReleaseGPUFence(dev_, fence);
        return ok && calls > 0;
    }
    return gpuSubmit(cmd, "Enhanced models") && calls > 0;
}

void ModelAtlas::frame(ModelFrame& f, PointLightsU& lights, const game::World& world, int playerSide, float phase, float dt) {
    f.world = &world;
    f.time = double(world.gameTicks()) / 20.0;
    f.frameDt = dt;
    f.playerSide = playerSide;
    f.colorFormat = kColour;
    f.depthFormat = depthFormat_;
    f.samples = samples_;
    f.shadowMap = dummyShadow_;
    f.shadowSampler = comparison_;
    const float warm[] = {1.36f, 1.32f, 1.23f};
    const float shade[] = {.90f, .96f, 1.02f};
    lights.setScene(warm, shade, warm, 1.16f);
    f.lights = &lights;
    f.ambient = .43f;
    f.diffuse = .77f;
    f.eye = {0, 100000.f * models_.sheet_->sine, 100000.f * models_.sheet_->cosine};
    f.sun = normalize(Vec3{-.67f, .78f, .29f});
    f.fogStart = 500000.f;
    f.fogEnd = 600000.f;
    f.shroudOn = false;
    models_.setTickPhase(phase);
}

bool ModelAtlas::renderTiles(ModelFrame& f, render::ModelSheet& sheet, const render::SpriteShadowWarp& shadows) {
    sheet.castX = shadows.active ? shadows.sx * shadows.cast : .585f;
    sheet.castY = shadows.active ? shadows.sy * shadows.cast : .151f;
    // Fixed orthographic view, north at the top. Slots are laid out on the
    // ground plane. The right half is reserved for the silhouettes, drawn first.
    const float inv = 1.f / (sheet.grid * sheet.cellSpan);
    f.viewProj.m[0] = inv;
    f.viewProj.m[5] = 2 * inv * sheet.cosine;
    f.viewProj.m[9] = -2 * inv * sheet.sine;
    f.viewProj.m[6] = -.37f * inv * sheet.sine;
    f.viewProj.m[10] = -.37f * inv * sheet.cosine;
    f.viewProj.m[12] = -1;
    f.viewProj.m[13] = 1;
    f.viewProj.m[14] = .8f;
    f.mapW = f.mapH = 2.f / inv;
    if (!draw(f, sheet.edge)) {
        failed_ = true;
        SDL_Log("Enhanced models: using pack frames after a GPU failure: %s", SDL_GetError());
        return false;
    }
    sheet.texture = texture_;
    return true;
}

}  // namespace d2k::render3d
