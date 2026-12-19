#include "render/veterancy_ui.hpp"

#include "render/ui_skin.hpp"
#include "render/ui_text.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace d2k::render {

void drawVeteranMarker(SDL_Renderer* r, VeteranMarker mark, float x, float y, float z, bool bar) {
    if (!mark.rank || mark.rank > game::veterancy::kRanks) return;
    // Bevelled, outlined chevrons. One untextured draw per stack at either
    // resolution. A promotion lifts the newest stripe and sheds a glint.
    std::array<SDL_Vertex, 36 * game::veterancy::kRanks + 24> vertices;
    int n = 0;
    auto quad = [&](SDL_FPoint a, SDL_FPoint b, SDL_FPoint c, SDL_FPoint d, SDL_FColor left, SDL_FColor right) {
        const SDL_Vertex va{a, left, {}}, vb{b, right, {}}, vc{c, right, {}}, vd{d, left, {}};
        for (auto v : {va, vb, vc, va, vc, vd}) vertices[n++] = v;
    };
    const float age = float(mark.age) / kPromotionTicks;
    const float flare = (1 - age) * (1 - age);
    const float s = (bar ? 1.f : .85f) * z;
    const float cx = std::round(x + (bar ? 8 * s : 0));
    const float bottom = std::round(y + (bar ? 3 : -1) * s);
    const SDL_FColor edge{.055f, .039f, .03f, .96f}, sun{1.f, .96f, .73f, 1};
    const SDL_FColor gold{1, .77f + .18f * flare, .26f + .45f * flare, 1};
    const SDL_FColor bronze{.88f, .47f + .35f * flare, .10f + .5f * flare, 1};
    auto stripe = [&](float h, float half, float slope, float thickness, SDL_FColor l, SDL_FColor m, SDL_FColor rt) {
        const float xl = cx - half * s, xr = cx + half * s;
        const float cy = bottom - h * s, sy = cy + slope * s, t = thickness * s;
        quad({xl, sy}, {cx, cy}, {cx, cy + t}, {xl, sy + t}, l, m);
        quad({cx, cy}, {xr, sy}, {xr, sy + t}, {cx, cy + t}, m, rt);
    };
    for (int i = 0; i < mark.rank; ++i) {
        const float lift = i == mark.rank - 1 ? 4 * flare : 0;
        const float h = 5.f + 4 * i + lift;
        stripe(h + 1.2f, 6, 3.4f, 4.5f, edge, edge, edge);
        stripe(h, 5, 2.8f, 2.2f, gold, sun, bronze);
        stripe(h, 5, 2.8f, .65f, sun, sun, gold);
    }
    if (mark.promoting()) {
        const float t = std::sqrt(age);
        const float top = bottom - (5.f + 4 * (mark.rank - 1) + 4 * flare) * s;
        const SDL_FColor glint{1, .92f, .61f, 1 - age};
        for (int j : {-2, -1, 1, 2}) {
            const float dx = cx + j * (1 + t * 5) * s;
            const float dy = top - (1 + t * (16 - 5 * std::abs(j))) * s;
            float h = (1 - age) * s;
            quad({dx - h, dy}, {dx, dy - 2 * h}, {dx + h, dy}, {dx, dy + 2 * h}, glint, glint);
        }
    }
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(r, nullptr, vertices.data(), n, nullptr, 0);
}

void drawVeteranCard(SDL_Renderer* r, UiSkin& skin, const game::World& w, const game::Unit& u,
                     const std::string& name, const SDL_FRect& area, float x, float y, bool docked) {
    const auto step = w.veteranStep(u);
    if (!step || area.w <= 0 || area.h <= 0) return;
    constexpr const char* ranks[] = {"Recruit", "Trained", "Veteran", "Elite"};
    static_assert(std::size(ranks) == game::veterancy::kRanks + 1);
    const int rank = w.veteranRank(u);
    const auto bonus = w.veteranBonuses(u);
    const std::string title = tr(ranks[rank]);
    struct Row { std::string label, value; };
    std::array<Row, 6> rows;
    int n = 0;
    if (rank != game::veterancy::kRanks)
        rows[n++] = {tr("Next rank"), std::to_string(u.experience) + " / " + std::to_string((rank + 1) * step)};
    else rows[n++] = {tr("Recovers up to 50% health"), {}};
    auto effect = [&](const char* label, int amount) {
        if (amount) rows[n++] = {tr(label), (amount > 0 ? "+" : "") + std::to_string(amount) + "%"};
    };
    effect("Range", bonus.range);
    effect("Move speed", bonus.speed);
    effect("Damage", bonus.damage);
    effect("Damage taken", -bonus.armour);
    effect("Attack interval", -bonus.recovery);
    // Size to the translated text, shrinking only if the safe area requires it.
    const float k = skin.k(), pad = skin.px(7), gap = skin.px(12);
    const float icon = rank ? skin.px(17) : 0;
    float content = std::max(skin.px(144), icon + skin.textW(title, 0, true) + gap + skin.textW(name));
    for (int i = 0; i < n; ++i)
        content = std::max(content, skin.textW(rows[i].label) + (rows[i].value.empty() ? 0 : gap + skin.textW(rows[i].value)));
    const float fit = std::min({1.f, (area.w - 2 * pad) / content,
                                (area.h - 2 * pad - gap) / ((n + 1) * (skin.lineH() + skin.px(2)))});
    if (fit < .45f) return;
    const float ts = skin.ts() * fit, lh = skin.textH(ts) + skin.px(2) * fit;
    const float width = std::ceil(content * fit + 2 * pad), height = std::ceil((n + 1) * lh + gap + 2 * pad);
    if (area.w < width || area.h < height) return;
    if (docked) {
        x = area.x;
        y = area.y;
    } else {
        const float offset = skin.px(17);
        x += x + width + offset <= area.x + area.w ? offset : -width - offset;
        y += y + height + offset <= area.y + area.h ? offset : -height - offset;
    }
    x = std::round(std::clamp(x, area.x, area.x + area.w - width));
    y = std::round(std::clamp(y, area.y, area.y + area.h - height));
    const float border = std::max(1.f, std::round(.65f * k));
    const SDL_FRect rect{x, y, width, height};
    skin.fill({x + border, y + 2 * border, width, height}, {0, 0, 0, 120});
    skin.fill(rect, {24, 21, 19, 238});
    skin.outline(rect, {178, 136, 73, 220}, border);
    const float left = x + pad, right = x + width - pad;
    float top = y + pad;
    if (rank) drawVeteranMarker(r, {rank}, left - k * fit, top + .68f * lh, k * fit, true);
    skin.label(title, left + icon * fit, top, UiSkin::kGold, ts, true);
    skin.label(name, right - skin.textW(name, ts), top, UiSkin::kSand, ts);
    top += lh + skin.px(3);
    const float seg = (right - left - 2 * border * (game::veterancy::kRanks - 1)) / game::veterancy::kRanks;
    for (int i = 0; i < game::veterancy::kRanks; ++i) {
        const float fill = i < rank ? 1.f : i > rank ? 0.f : float(u.experience % step) / float(step);
        SDL_FRect meter{left + i * (seg + 2 * border), top, seg, std::max(2.f, skin.px(3))};
        skin.fill(meter, {83, 73, 60, 255});
        if (fill > 0) {
            meter.w *= fill;
            skin.fill(meter, i < rank ? UiSkin::kGold : skin.accent());
        }
    }
    top += gap - skin.px(3);
    for (int i = 0; i < n; ++i) {
        skin.label(rows[i].label, left, top, UiSkin::kSand, ts);
        if (!rows[i].value.empty())
            skin.label(rows[i].value, right - skin.textW(rows[i].value, ts), top, i ? UiSkin::kGood : UiSkin::kGold, ts);
        top += lh;
    }
}

}  // namespace d2k::render
