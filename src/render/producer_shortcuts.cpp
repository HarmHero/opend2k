#include "render/producer_shortcuts.hpp"
#include "render/compact_style.hpp"
#include "render/ui_text.hpp"

namespace d2k::render {

void ProducerStrip::draw(UiSkin& skin, Sidebar& sidebar, const game::World& w, int side, float mx, float my) const {
    using namespace compact;
    const auto& t = *w.rules().templates;
    const auto* hovered = hit(mx, my);
    const float d = std::max(1.f, skin.px(.68f));
    const auto backing = alpha(kInk, 225);
    for (const auto& tile : tiles) {
        const auto& r = tile.area;
        const bool hot = hovered == &tile || open.id == tile.site.id;
        const bool running = tile.queue.active;
        const auto edge = hot ? kAmber : running ? alpha(kIvory, 161) : alpha(kAmber, 109);
        const float bar = std::max(2.f, std::round(r.h * .084f));
        const int factory = tile.site.type;
        skin.fill({r.x - d, r.y - d, r.w + 2 * d, r.h + 2 * d}, alpha(kInk, 182));
        sidebar.drawProducerPortrait(r, w, side, tile.unit >= 0 ? tile.unit : factory, tile.icon,
                                     tile.unit < 0, hot ? 255 : running ? 238 : 199);
        // Keep the producer identifiable as the displayed unit changes.
        using Icon = UiSkin::Icon;
        namespace g = game::group_ids;
        const int group = t.bin.buildings[factory].buildingGroup;
        const auto& groups = t.bin.groupIds;
        const auto icon = group == groups[g::kHeavyFactoryQueue] ? Icon::Vehicles :
                          group == groups[g::kLightFactoryQueue] ? Icon::Wheel :
                          group == groups[g::kHiTechQueue] || group == groups[g::kAtHiTechQueue] ? Icon::Wings : Icon::Infantry;
        const auto ordinal = w.factoryQueues() ? siteNumber(w, side, tile.site.id) : std::string{};
        const auto text = ordinal.substr(0, ordinal.find('/'));
        const float size = std::round(r.h * .34f);
        const float ts = skin.ts() * .82f;
        const float tw = text.empty() ? 0.f : skin.textW(text, ts, true) + 2 * d;
        const float y = r.y + r.h - bar - size - 2 * d;
        skin.fill({r.x, y, size + 2 * d + tw, size + 2 * d}, backing);
        skin.glyph({r.x + d, y + d, size, size}, icon, hot ? kAmber : kIvory, true);
        if (!text.empty()) centre(skin, {r.x + size + d, y, tw, size + 2 * d}, text, kIvory, ts);
        if (tile.infinite || tile.count > 1)
            sidebar.drawQueueCount(r, {tile.count, tile.infinite, -1, tile.repeats}, true);
        if (running) {
            const auto ink = tile.queue.onHold ? kAmber : kReady;
            const auto track = r.y + r.h - bar;
            skin.fill({r.x, track - d, r.w, bar + d}, backing);
            skin.fill({r.x, track, std::round(r.w * tile.queue.fraction), bar}, ink);
            if (tile.queue.onHold) {
                const auto h = std::round(r.h * .38f);
                const SDL_FRect pause{r.x + r.w * .5f - h, r.y + r.h * .5f - .5f * h, 2 * h, h};
                skin.fill(pause, backing);
                centre(skin, pause, tr("HOLD"), ink, skin.ts() * .8f);
            }
        }
        skin.outline(r, edge, hot ? 2 * d : d);
    }
    if (!tiles.empty() && pages > 1) {
        const auto state = [&](int dir) { return arrow(mx, my) == dir ? UiSkin::State::Hot : UiSkin::State::Normal; };
        button(skin, previous, UiSkin::Icon::ChevronLeft, state(-1));
        button(skin, next, UiSkin::Icon::ChevronRight, state(1));
        SDL_FRect label{previous.x + previous.w, previous.y, next.x - previous.x - previous.w, previous.h};
        centre(skin, label, std::to_string(page + 1) + "/" + std::to_string(pages), kIvory, skin.ts() * .81f);
    }
}

void ProducerStrip::tooltip(UiSkin& skin, Sidebar& sidebar, const game::World& w, int side, float mx, float my,
                            float limitX, float limitY) const {
    using namespace compact;
    const auto* tile = hit(mx, my);
    if (!tile || !valid(w, side, tile->site) || open.id >= 0) return;
    auto title = sidebar.buildingName(w, tile->site.type);
    const auto number = siteNumber(w, side, tile->site.id);
    if (!number.empty()) title += "  " + number;
    std::vector<UiSkin::TipLine> lines{{title, kAmber}};
    if (tile->unit >= 0) {
        auto unit = sidebar.unitName(w, tile->unit);
        if (tile->queue.active)
            unit += "   " + std::to_string(int(tile->queue.fraction * 100)) + "%";
        lines.push_back({unit, kIvory});
        lines.push_back({tr("Left-click to repeat once"), kIvory});
        lines.push_back({tr("Right-click for production"), kIvory});
    } else lines.push_back({tr("Production menu"), kIvory});
    skin.tooltip(lines, mx, my, limitX, limitY);
}

}  // namespace d2k::render
