#include "render/minimap.hpp"
#include "render/large_radar.hpp"
#include "render/fog_view.hpp"
#include "render/side_colour.hpp"
#include "render/radar_detail.hpp"
#include "render/tileset.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>

namespace d2k::render {

// The static layers are composited once per change. Markers use screen pixels
// so a large map in a small panel still has visible vehicles and infantry.
struct Minimap::Detail {
    struct Mark {
        float x, y;
        formats::Rgba colour;
        radar::Mark kind;
        bool flash;
    };
    std::vector<Mark> marks;
    std::vector<SDL_Vertex> dots;
    std::vector<int> indices;
    SDL_Texture *canvas = nullptr, *mask = nullptr, *disc = nullptr;
    Ground source;
    int width = 0, height = 0, n = 0;
    std::vector<int> cells, structures;
    std::vector<std::uint8_t> shadow;
    std::vector<formats::Rgba> cover;
    std::array<formats::Rgba, game::kMaxSides> colours{};
    bool valid = false;

    ~Detail() {
        for (auto* t : {canvas, mask, disc}) if (t) SDL_DestroyTexture(t);
    }

    void ensureDisc(SDL_Renderer* r) {
        if (!disc) {
            // A tintable antialiased dot. The dark keyline is part of the
            // texture, so hundreds of units share a single geometry call.
            constexpr int size = 48;
            std::array<formats::Rgba, size * size> ring{};
            for (int i = 0; i < int(ring.size()); ++i) {
                const float d = std::hypot(float(i % size) - 23.5f, float(i / size) - 23.5f);
                const auto a = unsigned(255 * std::clamp((24 - d) / 5, 0.0f, 1.0f));
                const auto c = unsigned(255 * std::clamp((17 - d) / 3, .035f, 1.0f));
                ring[i] = (a << 24) | (c * 0x10101u);
            }
            disc = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, size, size);
            if (disc) {
                SDL_UpdateTexture(disc, nullptr, ring.data(), size * 4);
                SDL_SetTextureBlendMode(disc, SDL_BLENDMODE_BLEND);
                SDL_SetTextureScaleMode(disc, SDL_SCALEMODE_LINEAR);
            }
        }
    }

    bool allocate(SDL_Renderer* r, int w, int h) {
        if (w == width && h == height) return canvas && mask && disc;
        valid = false;
        width = w;
        height = h;
        n = std::clamp(768 / std::max(w, h), 3, 10);
        if (canvas) SDL_DestroyTexture(canvas);
        if (mask) SDL_DestroyTexture(mask);
        canvas = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_TARGET, w * n, h * n);
        mask = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, w * n, h * n);
        ensureDisc(r);
        if (!canvas || !mask || !disc) return false;
        SDL_SetTextureScaleMode(canvas, SDL_SCALEMODE_LINEAR);
        SDL_SetTextureBlendMode(canvas, SDL_BLENDMODE_BLEND);
        SDL_SetTextureBlendMode(mask, SDL_BLENDMODE_BLEND);
        cells.assign(std::size_t(w) * h, -1);
        structures.assign(cells.size(), -1);
        cover.resize(cells.size() * n * n);
        return true;
    }

    // Coverage is constant across the n pixel rows of a tile. Cache one
    // horizontal sum per tile row, including the vertical filter's halo.
    void soften(const radar::Region& area) {
        const int stride = width * n, h = height * n;
        shadow.resize(height * stride);
        const int radius = 2 * n, range = radius * 2 + 1;
        const int left = area.x0 * n, right = area.x1 * n;
        const int top = area.y0 * n, bottom = area.y1 * n;
        for (int cy = std::max(0, area.y0 - 2); cy < std::min(height, area.y1 + 2); ++cy) {
            auto dark = [&](int x) { return cells[cy * width + std::clamp(x, 0, stride - 1) / n] < 0; };
            int sum = 0;
            for (int x = left - radius; x < left + radius; ++x) sum += dark(x);
            for (int x = left; x < right; ++x) {
                sum += dark(x + radius);
                shadow[cy * stride + x] = std::uint8_t(255 * sum / range);
                sum -= dark(x - radius);
            }
        }
        for (int x = left; x < right; ++x) {
            auto dark = [&](int y) { return shadow[std::clamp(y, 0, h - 1) / n * stride + x]; };
            int sum = 0;
            for (int y = top - radius; y < top + radius; ++y) sum += dark(y);
            for (int y = top; y < bottom; ++y) {
                sum += dark(y + radius);
                auto& p = cover[y * stride + x];
                if (sum && (p >> 24) < 255) {
                    const auto a = std::min(255u, unsigned(sum * 21 / (range * 10)));
                    p = (std::max(a, p >> 24) << 24) | 0x090706u;
                }
                sum -= dark(y - radius);
            }
        }
    }

    void stencil(const game::World& w, const radar::Region& area) {
        using namespace radar;
        const int stride = width * n;
        for (int cy = area.y0; cy < area.y1; ++cy) {
            for (int cx = area.x0; cx < area.x1; ++cx) {
                const int i = cy * width + cx;
                formats::Rgba* origin = cover.data() + (cy * stride + cx) * n;
                if (cells[i] < 0) {
                    for (int y = 0; y < n; ++y) std::fill_n(origin + y * stride, n, 0xFF090706u);
                    continue;
                }
                if (structures[i] >= 0) {
                    // Use the exact occupied cells, including holes and L-shaped
                    // footprints. Adjacent buildings get their own outlines.
                    const auto ink = colours[(structures[i] >> 16) - 1];
                    auto channel = [&](int shift) {
                        return std::min(255u, ((ink >> shift) & 255) * 13 / 10 + 3);
                    };
                    const auto c = 0xFF000000u | channel(0) | (channel(8) << 8) | (channel(16) << 16);
                    const int d = std::max(1, n / 6);
                    const int left = !cx || structures[i - 1] != structures[i] ? d : 0;
                    const int right = cx + 1 == width || structures[i + 1] != structures[i] ? n - d : n;
                    const int top = !cy || structures[i - width] != structures[i] ? d : 0;
                    const int bottom = cy + 1 == height || structures[i + width] != structures[i] ? n - d : n;
                    for (int y = 0; y < n; ++y)
                        for (int x = 0; x < n; ++x)
                            origin[y * stride + x] = y < top || y >= bottom || x < left || x >= right ? 0xFF100D0Bu : c;
                    continue;
                }
                int edges = 0;
                auto edge = [&](int x, int y, int bit) {
                    if (w.inBounds(x, y) && cells[y * width + x] < 0) edges |= bit;
                };
                edge(cx - 1, cy, West);    edge(cx + 1, cy, East);
                edge(cx, cy - 1, North);   edge(cx, cy + 1, South);
                edge(cx - 1, cy - 1, NW);  edge(cx + 1, cy - 1, NE);
                edge(cx - 1, cy + 1, SW);  edge(cx + 1, cy + 1, SE);
                if (!edges) {
                    for (int y = 0; y < n; ++y) std::fill_n(origin + y * stride, n, 0u);
                    continue;
                }
                for (int y = 0; y < n; ++y)
                    for (int x = 0; x < n; ++x)
                        origin[y * stride + x] = (std::uint32_t(fog(x, y, n, edges)) << 24) | 0x090706u;
            }
        }
    }

    // Repaint just the changed area of the atlas fallback. The baked and
    // overhead paths can redraw all terrain in a handful of texture draws.
    bool composite(SDL_Renderer* r, radar::Region area) {
        const SDL_FRect bounds{float(area.x0 * n), float(area.y0 * n),
                               float((area.x1 - area.x0) * n), float((area.y1 - area.y0) * n)};
        SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
        if (!SDL_RenderFillRect(r, &bounds)) return false;
        if (source.overhead) {
            if (!SDL_RenderTexture(r, source.overhead, nullptr, nullptr)) return false;
        } else if (!source.layer || !source.layer->drawOverview(r, n)) {
            const float zoom = n / 32.0f;
            for (int y = area.y0; y < area.y1; ++y) {
                for (int x = area.x0; x < area.x1; ++x) {
                    const int i = y * width + x;
                    const int tile = cells[i] & 0x0FFF;
                    if (cells[i] < 0 || tile >= source.atlas->tileCount() || structures[i] >= 0) continue;
                    const auto src = source.atlas->sourceRect(tile, zoom);
                    const SDL_FRect dst{float(x * n), float(y * n), float(n), float(n)};
                    if (!SDL_RenderTexture(r, source.atlas->texture(zoom), &src, &dst)) return false;
                }
            }
        }
        // Subdue the terrain slightly so team colours remain readable.
        SDL_BlendMode mode;
        SDL_GetRenderDrawBlendMode(r, &mode);
        SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(r, 18, 13, 9, 47);
        const bool ok = SDL_RenderFillRect(r, &bounds);
        SDL_SetRenderDrawBlendMode(r, mode);
        return ok && SDL_RenderTexture(r, mask, &bounds, &bounds);
    }

    template<class SideColour>
    bool update(SDL_Renderer* r, const game::World& w, const Ground& ground, SideColour colour, const game::FogOfWar* fog) {
        if (!allocate(r, w.width(), w.height())) return false;
        radar::Changes dirty(width, height);
        bool paintMask = !valid;
        for (int s = 0; s < game::kMaxSides; ++s) {
            const auto ink = colour(s);
            if (colours[s] != ink) paintMask = true;
            colours[s] = ink;
        }
        if (paintMask) dirty.full();
        for (int i = 0; i < int(cells.size()); ++i) {
            const auto& c = w.cell(i % width, i / width);
            int house = c.flags & game::cell_flags::kBuilding ? 1 + int(c.flags & game::cell_flags::kOwnerMask) : 0;
            if (fog && fog->fogged(i % width, i / width)) house = 1 + fog->rememberedSideAt(i % width, i / width);  // (fog of war)
            const int key = radar::visible(c.shroud) ? (c.tile & 0x0FFF) : -1;
            // Occupied tiles already carry the id used for wall linking.
            // Adjacent structures can change even if the owner stays the same.
            const int site = key >= 0 && house ? (house << 16) | (c.buildingIndex & 0xFFFF) : -1;
            const int prev = cells[i];
            if (key == prev && site == structures[i]) continue;
            // Fog reaches two cells in every direction. Only the neighbours
            // of a structure need new outlines. Spice alone needs no mask.
            const int border = key < 0 || prev < 0 ? 2 : site != structures[i] ? 1 : 0;
            if (border) paintMask = true;
            dirty.add(i % width, i / width, border);
            cells[i] = key;
            structures[i] = site;
        }
        if (ground == source && dirty.regions().empty()) return true;
        valid = false;
        if (paintMask) {
            const bool fog = std::find(cells.begin(), cells.end(), -1) != cells.end();
            for (const auto& area : dirty.regions()) {
                stencil(w, area);
                if (fog) soften(area);
                const SDL_Rect box{area.x0 * n, area.y0 * n, (area.x1 - area.x0) * n, (area.y1 - area.y0) * n};
                const int stride = width * n;
                if (!SDL_UpdateTexture(mask, &box, cover.data() + box.y * stride + box.x, stride * 4)) return false;
            }
        }
        if (ground != source || ground.overhead || ground.layer) dirty.full();
        source = ground;
        auto* old = SDL_GetRenderTarget(r);
        if (!SDL_SetRenderTarget(r, canvas)) return false;
        bool ok = true;
        for (const auto& area : dirty.regions())
            if (!composite(r, area)) { ok = false; break; }
        valid = SDL_SetRenderTarget(r, old) && ok;
        return valid;
    }

    // A dark hairline keeps the frustum readable over pale sand and bright spice.
    void frame(SDL_Renderer* r, const SDL_FRect& dst, const SDL_FPoint* p, int count, float alpha, bool clip = false) {
        const float k = std::clamp(std::max(dst.w, dst.h) / 280, 1.0f, 2.5f);
        const SDL_FColor shade{.065f, .039f, .024f, .84f * alpha}, clear{0, 0, 0, 0};
        const SDL_FColor ink{1, .975f, .853f, alpha};
        const SDL_FColor colours[] = {clear, shade, ink, ink, shade, clear};
        const float offsets[] = {-k - 1.2f, -k, -.52f * k, .52f * k, k, k + 1.2f};
        dots.clear();
        indices.clear();
        for (int i = 1; i < count; ++i) {
            auto a = p[i - 1], b = p[i];
            if (clip && !SDL_GetRectAndLineIntersectionFloat(&dst, &a.x, &a.y, &b.x, &b.y)) continue;
            const float dx = b.x - a.x, dy = b.y - a.y, len = std::hypot(dx, dy);
            if (len < .01f) continue;
            for (int j = 0; j < 6; ++j) {
                const int start = int(dots.size()) - 2;
                for (auto v : {a, b}) {
                    const float x = std::clamp(v.x - offsets[j] * dy / len, dst.x, dst.x + dst.w);
                    const float y = std::clamp(v.y + offsets[j] * dx / len, dst.y, dst.y + dst.h);
                    dots.push_back({{x, y}, colours[j], {}});
                }
                if (j) for (int a : {0, 1, 2, 1, 3, 2}) indices.push_back(start + a);
            }
        }
        if (!indices.empty()) SDL_RenderGeometry(r, nullptr, dots.data(), int(dots.size()), indices.data(), int(indices.size()));
    }

    void draw(SDL_Renderer* r, const SDL_FRect& dst, float scale, float alpha, SDL_Texture* fog) {
        SDL_SetTextureAlphaModFloat(canvas, alpha);
        SDL_RenderTexture(r, canvas, nullptr, &dst);
        if (fog) {  // (fog of war: under the marks)
            SDL_SetTextureAlphaModFloat(fog, alpha);
            SDL_RenderTexture(r, fog, nullptr, &dst);
        }
        drawMarks(r, dst, scale, alpha);
    }

    void drawMarks(SDL_Renderer* r, const SDL_FRect& dst, float scale, float alpha) {
        const float k = std::clamp(std::max(dst.w, dst.h) / 235.0f, .8f, 2.8f);
        dots.clear();
        indices.clear();
        for (const auto& m : marks) {
            const bool worm = m.kind == radar::Mark::Worm;
            const float size = m.kind == radar::Mark::Infantry ? 1.65f : worm ? 3.35f : 2.45f;
            const float radius = std::max(k * size, scale * size * .185f) + (m.flash ? .5f * k : 0);
            const float cx = dst.x + m.x * scale, cy = dst.y + m.y * scale;
            const float x0 = std::max(dst.x, cx - radius), x1 = std::min(dst.x + dst.w, cx + radius);
            const float y0 = std::max(dst.y, cy - radius), y1 = std::min(dst.y + dst.h, cy + radius);
            const auto ink = m.flash ? 0xFFE0FCFFu : worm ? 0xFF78DFFFu : m.colour;
            auto channel = [&](int shift) { return std::min(1.0f, .065f + float((ink >> shift) & 255) / 220.0f); };
            const SDL_FColor tint{channel(0), channel(8), channel(16), alpha};
            const int base = int(dots.size());
            for (float y : {y0, y1})
                for (float x : {x0, x1})
                    dots.push_back({{x, y}, tint, {std::clamp(.5f + (x - cx) / (radius * 2), 0.0f, 1.0f),
                                                   std::clamp(.5f + (y - cy) / (radius * 2), 0.0f, 1.0f)}});
            for (int i : {0, 1, 2, 1, 3, 2}) indices.push_back(base + i);
        }
        if (!dots.empty()) SDL_RenderGeometry(r, disc, dots.data(), int(dots.size()), indices.data(), int(indices.size()));
    }
};

Minimap::Minimap(SDL_Renderer* r, const formats::R16File& tiles, const formats::HouseColours& colours)
    : r_(r), colours_(colours) {
    tileColour_.resize(tiles.frames.size(), 0xFF000000u);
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
        tileColour_[i] = 0xFF000000u | std::uint32_t(b / n) << 16 | std::uint32_t(g / n) << 8 | std::uint32_t(r / n);
    }
}

Minimap::~Minimap() {
    if (tex_) SDL_DestroyTexture(tex_);
    if (fogTex_) SDL_DestroyTexture(fogTex_);
}

void Minimap::reset(const game::World& w, int side) {
    if (radar::largeMap(w.width(), w.height())) {
        w_ = w.width();
        h_ = w.height();
        large_ = std::make_unique<radar::Large>(tileColour_, w_, h_);
        if (!detail_) detail_ = std::make_unique<Detail>();
        detail_->ensureDisc(r_);
        return;
    }
    large_.reset();
    rebuild(w, side);
}

void Minimap::rebuild(const game::World& w, int side, bool blank, const Ground* ground) {
    if (radar::largeMap(w.width(), w.height())) return;  // the single prepare before the shroud swap owns all large-map reads
    if (!tex_ || w_ != w.width() || h_ != w.height()) {
        if (tex_) SDL_DestroyTexture(tex_);
        w_ = w.width();
        if (fogTex_) SDL_DestroyTexture(fogTex_);
        fogTex_ = nullptr;
        h_ = w.height();
        tex_ = SDL_CreateTexture(r_, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, w_, h_);
        SDL_SetTextureScaleMode(tex_, SDL_SCALEMODE_NEAREST);
    }
    px_.resize(static_cast<std::size_t>(w_) * h_);
    auto& px = px_;
    detailed_ = false;
    fogShown_ = false;
    if (blank) {  // Minimap without radar: Navigate - nothing revealed (the PS1 radar area without a radar)
        std::fill(px.begin(), px.end(), 0xFF000000u);
        SDL_UpdateTexture(tex_, nullptr, px.data(), w_ * 4);
        return;
    }
    auto sideColour = [&](int s) {
        int house = ::d2k::render::sideColour(w, s);
        if (house < 0 || house >= formats::kColourRows) house = 0;
        return colours_[house][8];  // FUN_00461fb0: COLOURS.BIN shade 8
    };
    // Fog of war (render/fog_view.hpp): a fogged cell shows the building the viewer remembers there (none: the ground),
    // the enemy units out of sight are left out, and the fog goes over the image (fogTex_, under the marks).
    const game::FogOfWar* fog = currentFog();
    if (fog && (fog->width() != w_ || fog->height() != h_)) fog = nullptr;
    if (ground && ground->atlas) {
        if (!detail_) detail_ = std::make_unique<Detail>();
        detail_->marks.clear();
        detailed_ = detail_->update(r_, w, *ground, sideColour, fog);
    }
    if (!detailed_) {
        for (int y = 0; y < h_; ++y)
            for (int x = 0; x < w_; ++x) {
                const auto& c = w.cell(x, y);
                const int t = c.tile & 0x0FFF;
                auto& cell = px[static_cast<std::size_t>(y) * w_ + x];
                cell = 0xFF000000u;
                if (!radar::visible(c.shroud)) continue;
                const int owner = fog && fog->fogged(x, y) ? fog->rememberedSideAt(x, y)
                                  : (c.flags & game::cell_flags::kBuilding) ? int(c.flags & game::cell_flags::kOwnerMask) : -1;
                if (owner >= 0) cell = sideColour(owner);
                else if (t < int(tileColour_.size())) cell = tileColour_[t];
            }
    }
    // Units (FUN_00426000): only where the whole shroud byte is 0 (not the low nibble: a "clear"
    // quirk cell keeping its variant hides them); enemy cloaked units hidden; flyers only ornithopters.
    const formats::Rgba worm = 0xFF000000u | (0xa5u << 16) | (0xb5u << 8) | 0xc6u;
    for (int s = 0; s < int(w.sides().size()); ++s) {
        const auto& sd = w.sides()[s];
        const formats::Rgba col = sideColour(s);
        for (int i = sd.firstUnit; i != -1; i = sd.nextObject(i)) {
            const auto& u = sd.units[i];
            const int x = u.tileX(), y = u.tileY();
            if (!u.alive || !w.inBounds(x, y) || (fog && fog->hidesUnit(w, u))) continue;
            const auto& t = w.unitTemplate(u);
            const auto marker = radar::mark(w.cell(x, y).shroud, u.flags, t.specialBehavior, t.isInfantry, s == side);
            if (marker == radar::Mark::None) continue;
            const auto ink = marker == radar::Mark::Worm ? worm : col;
            if (detailed_) {
                detail_->marks.push_back({u.posX / (65536.0f * 32), u.posY / (65536.0f * 32), ink, marker,
                                           radar::flash(u.lastAttacked, w.gameTicks())});
            } else {
                px[static_cast<std::size_t>(y) * w_ + x] = ink;
            }
        }
    }
    if (!detailed_) SDL_UpdateTexture(tex_, nullptr, px.data(), w_ * 4);
    if (fog) {
        if (!fogTex_) {
            fogTex_ = SDL_CreateTexture(r_, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, w_, h_);
            if (fogTex_) SDL_SetTextureBlendMode(fogTex_, SDL_BLENDMODE_BLEND);
        }
        if (fogTex_) {
            SDL_SetTextureScaleMode(fogTex_, detailed_ ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST);
            fogPx_.resize(px_.size());
            const auto grey = std::uint32_t(std::lround(255.0f * kFogDarkness)) << 24;
            for (int y = 0; y < h_; ++y)
                for (int x = 0; x < w_; ++x) {
                    const auto dust = detailed_ ? radarDust(x, y) : grey;
                    fogPx_[std::size_t(y) * std::size_t(w_) + std::size_t(x)] = fog->fogged(x, y) ? dust : 0u;
                }
            SDL_UpdateTexture(fogTex_, nullptr, fogPx_.data(), w_ * 4);
            fogShown_ = true;
        }
    }
}

SDL_FRect Minimap::placement(const SDL_FRect& area, bool fitArea) const {
    if (large_) {
        auto view = large_->view;
        view.place({area.x, area.y, area.w, area.h});
        const auto& d = view.destination();
        return {float(d.x), float(d.y), float(d.w), float(d.h)};
    }
    if (w_ <= 0 || h_ <= 0) return area;
    // Whole texels per tile when at least 1:1 fits (crisp), else the exact fit.
    float s = std::min(area.w / w_, area.h / h_);
    if (!fitArea && s >= 1.0f) s = std::floor(s);
    const float mw = w_ * s, mh = h_ * s;
    return SDL_FRect{std::round(area.x + (area.w - mw) / 2), std::round(area.y + (area.h - mh) / 2), mw, mh};
}

void Minimap::drawLarge(const SDL_FRect& area, const Camera& cam, int viewW, int viewH, float alpha, bool background,
                        const std::vector<SDL_FPoint>* footprint) {
    auto& view = large_->view;
    view.place({area.x, area.y, area.w, area.h});
    if (!view.ready()) return;
    double x0 = cam.x / 32., y0 = cam.y / 32.;
    double x1 = x0 + viewW / (32. * cam.zoom), y1 = y0 + viewH / (32. * cam.zoom);
    if (footprint && !footprint->empty()) {
        x0 = y0 = std::max(w_, h_);
        x1 = y1 = 0;
        for (auto p : *footprint) {
            x0 = std::min(x0, p.x / 32.);
            y0 = std::min(y0, p.y / 32.);
            x1 = std::max(x1, p.x / 32.);
            y1 = std::max(y1, p.y / 32.);
        }
    }
    view.track((x0 + x1) / 2, (y0 + y1) / 2);
    const auto& d = view.destination();
    const SDL_FRect dst{float(d.x), float(d.y), float(d.w), float(d.h)};
    if (background || !large_->active()) {
        SDL_SetRenderDrawColor(r_, 0, 0, 0, Uint8(200 * alpha));
        SDL_RenderFillRect(r_, &area);
    }
    if (large_->active()) {
        large_->drawTerrain(r_, alpha);
        const auto& src = view.source();
        detail_->marks.clear();
        for (const auto& m : large_->units()) {
            const double x = m.x - src.x, y = m.y - src.y;
            if (x < 0 || y < 0 || x >= src.w || y >= src.h) continue;
            detail_->marks.push_back({float(x), float(y), m.colour, m.kind, m.flash});
        }
        if (detail_->disc) detail_->drawMarks(r_, dst, float(view.scale()), alpha);
    }
    // Clip each segment so that panning away from the camera leaves no
    // stray lines pinned against an edge of the radar.
    auto pt = [&](double x, double y) {
        const auto p = view.project(std::clamp(x, 0., double(w_)), std::clamp(y, 0., double(h_)));
        return SDL_FPoint{float(p.x), float(p.y)};
    };
    if (footprint) {
        if (footprint->size() < 2) return;
        std::vector<SDL_FPoint> pts;
        pts.reserve(footprint->size() + 1);
        for (const auto p : *footprint) pts.push_back(pt(p.x / 32., p.y / 32.));
        pts.push_back(pts.front());
        detail_->frame(r_, dst, pts.data(), int(pts.size()), alpha, true);
    } else {
        const SDL_FPoint pts[] = {pt(x0, y0), pt(x1, y0), pt(x1, y1), pt(x0, y1), pt(x0, y0)};
        detail_->frame(r_, dst, pts, 5, alpha, true);
    }
}

void Minimap::draw(const SDL_FRect& area, const Camera& cam, int viewW, int viewH, float alpha, bool background,
                   const std::vector<SDL_FPoint>* footprint, bool fitArea) {
    if (large_) return drawLarge(area, cam, viewW, viewH, alpha, background, footprint);
    if (!tex_) return;
    const SDL_FRect dst = placement(area, fitArea || detailed_);
    scale_ = dst.w / w_;
    const float mw = dst.w, mh = dst.h;
    dx_ = dst.x;
    dy_ = dst.y;

    if (background) {
        SDL_SetRenderDrawColor(r_, 0, 0, 0, Uint8(200 * alpha));
        SDL_RenderFillRect(r_, &area);
    }
    if (detailed_) {
        detail_->draw(r_, dst, scale_, alpha, fogShown_ ? fogTex_ : nullptr);
    } else {
        SDL_SetTextureScaleMode(tex_, scale_ == std::floor(scale_) ? SDL_SCALEMODE_NEAREST : SDL_SCALEMODE_PIXELART);
        SDL_SetTextureAlphaModFloat(tex_, alpha);
        SDL_RenderTexture(r_, tex_, nullptr, &dst);
        SDL_SetTextureAlphaModFloat(tex_, 1.0f);
        if (fogShown_ && fogTex_) {  // (fog of war; the classic minimap's units are pixels of tex_: hidden ones left out)
            SDL_SetTextureAlphaModFloat(fogTex_, alpha);
            SDL_RenderTexture(r_, fogTex_, nullptr, &dst);
        }
    }

    // Camera rectangle (world pixels -> minimap pixels: /32 * scale).
    const float k = scale_ / 32.0f;
    SDL_SetRenderDrawColor(r_, 255, 255, 255, Uint8(230 * std::min(1.0f, alpha * 1.3f)));
    if (footprint) {  // 3D: the frustum's ground polygon (kept inside the map)
        if (footprint->size() < 2) return;
        std::vector<SDL_FPoint> pts;
        pts.reserve(footprint->size() + 1);
        for (const SDL_FPoint& p : *footprint)
            pts.push_back({std::clamp(std::round(dx_ + p.x * k), dx_, dx_ + mw - 1),
                           std::clamp(std::round(dy_ + p.y * k), dy_, dy_ + mh - 1)});
        pts.push_back(pts.front());
        if (detailed_) detail_->frame(r_, dst, pts.data(), int(pts.size()), alpha);
        else SDL_RenderLines(r_, pts.data(), int(pts.size()));
        return;
    }
    SDL_FRect view{std::round(dx_ + cam.x * k), std::round(dy_ + cam.y * k), std::round(viewW / cam.zoom * k),
                   std::round(viewH / cam.zoom * k)};
    {  // (the view may reach past the map: draw the part over the map)
        const float x0 = std::clamp(view.x, dx_, dx_ + mw), y0 = std::clamp(view.y, dy_, dy_ + mh);
        const float x1 = std::clamp(view.x + view.w, dx_, dx_ + mw), y1 = std::clamp(view.y + view.h, dy_, dy_ + mh);
        view = {x0, y0, std::min(x1 - x0, mw), std::min(y1 - y0, mh)};
    }
    if (detailed_) {
        const SDL_FPoint p[] = {{view.x, view.y}, {view.x + view.w, view.y}, {view.x + view.w, view.y + view.h},
                                {view.x, view.y + view.h}, {view.x, view.y}};
        detail_->frame(r_, dst, p, 5, alpha);
    } else {
        SDL_RenderRect(r_, &view);
    }
}

bool Minimap::worldToScreen(float wx, float wy, float& sx, float& sy) const {
    if (large_) {
        const auto p = large_->view.project(wx / 32., wy / 32.);
        if (!large_->view.contains(p.x, p.y)) return false;
        sx = float(p.x);
        sy = float(p.y);
        return true;
    }
    if (w_ <= 0 || scale_ <= 0) return false;
    sx = dx_ + wx / 32.0f * scale_;
    sy = dy_ + wy / 32.0f * scale_;
    return true;
}

bool Minimap::screenToWorld(float sx, float sy, float& wx, float& wy) const {
    if (large_) {
        if (!large_->view.contains(sx, sy)) return false;
        const auto p = large_->view.tileAt(sx, sy);
        wx = float(p.x * 32);
        wy = float(p.y * 32);
        return true;
    }
    const float mx = (sx - dx_) / scale_, my = (sy - dy_) / scale_;
    if (mx < 0 || my < 0 || mx >= w_ || my >= h_) return false;
    wx = mx * 32.0f;
    wy = my * 32.0f;
    return true;
}

}  // namespace d2k::render
