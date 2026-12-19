#include "render/production_menu.hpp"
#include "render/compact_style.hpp"
#include "render/ui_text.hpp"

namespace d2k::render {

std::vector<BuildRingItem> siteItems(const Sidebar& sidebar, const game::World& w, int side, int id) {
    const auto kind = sitePage(w, side, id);
    if (kind == BuildRingPage::Count) return {};
    auto list = sidebar.ringItems(kind, w, side);
    if (kind == BuildRingPage::Units) {
        std::erase_if(list, [&](const auto& it) {
            return it.kind != BuildRingItem::Unit || !w.canProduceAt(side, it.type, id);
        });
        if (w.factoryQueues())
            for (auto& it : list) it.factory = id;
    }
    return list;
}

void ProductionMenu::draw(UiSkin& skin, Sidebar& sidebar, const game::World& world, int side, int building, SDL_FRect view, SDL_FRect object,
                          std::span<const ProductionSite> neighbours, float mouseX, float mouseY, bool keyboard) {
    using namespace compact;
    using I = UiSkin::Icon;
    using S = UiSkin::State;
    const auto& b = world.sides()[side].buildings[building];
    if (building_ != building || type_ != b.type) page_ = 0;
    type_ = b.type;
    kind_ = sitePage(world, side, building);
    const bool units = kind_ == BuildRingPage::Units;
    const bool yard = kind_ == BuildRingPage::Buildings;
    const bool port = kind_ == BuildRingPage::Starport;
    const auto buildingOrder = world.buildingQueue(side);
    building_ = building;
    badges_.clear();
    // The ring, this menu and the full sidebar use the same prerequisites,
    // house variants, costs, and art pack icons.
    options_ = siteItems(sidebar, world, side, building);
    const int count = int(options_.size());
    layout_ = ProductionLayout::place(view, object, count, skin.k(), neighbours);
    const auto& l = layout_;
    const int n = l.capacity();
    if (!n) return;
    pages_ = (count + n - 1) / n;
    page_ = std::clamp(page_, 0, pages_ - 1);
    const int start = page_ * n;
    const auto panel = l.panel;
    const auto oldScale = skin.k();
    skin.setScale(l.scale);
    const float d = std::max(1.f, skin.px(.55f));
    const auto warm = alpha(kAmber, 188);
    auto hot = [&](SDL_FRect rc) { return l.inside(rc, mouseX, mouseY); };
    // A short bracket ends just outside the projected footprint. The entire
    // gap still belongs to the map for movement and rally commands.
    const float cy = std::round(object.y + object.h * .5f);
    // Dock buttons lie beyond the map view. Never draw the bracket
    // through the other producers on the way to a pinned menu.
    if (object.x < view.x + view.w && cy > panel.y && cy < panel.y + panel.h) {
        const float x = panel.x > object.x ? object.x + object.w : panel.x + panel.w;
        const float end = panel.x > object.x ? panel.x : object.x;
        if (end > x) {
            skin.fill({x, cy, end - x, d}, warm);
            skin.fill({panel.x > object.x ? x : end - d, cy - 3 * d, d, 7 * d}, warm);
        }
    }
    const float shadow = skin.px(2);
    skin.fill({panel.x + shadow, panel.y + shadow, panel.w, panel.h}, {0, 0, 0, 61});
    skin.fill(panel, alpha(kInk, Uint8(166 + 81 * skin.panelOpacity())));
    skin.outline(panel, alpha(kAmber, 105), d);
    skin.fill({panel.x, panel.y, panel.w * .28f, d}, kAmber);
    const bool primary = units && world.primaryProducer(side, options_.front().type) == building;
    if (units && !primary) {
        // Long translations can use part of the title strip. Keep the
        // hit target and the painted button on the same rectangle.
        auto& button = layout_.primary;
        const float ideal = std::ceil(skin.textW(tr("Make primary"), skin.ts() * .94f, true)) + 4 * l.gap;
        const float extra = std::max(0.f, std::min(ideal, std::floor(panel.w * .55f)) - button.w);
        button.x -= extra;
        button.w += extra;
    }
    const auto pr = l.primary;
    const bool ready = yard && buildingOrder.active && buildingOrder.ready;
    const float endTitle = port ? l.cancel().x : yard && !ready ? panel.x + panel.w - l.gap : pr.x;
    const SDL_FRect title{l.footer.x, pr.y, endTitle - l.footer.x - l.gap, pr.h};
    auto name = sidebar.buildingName(world, b.type);
    if (units && world.factoryQueues()) {
        const auto number = siteNumber(world, side, building);
        if (!number.empty()) name += "  " + number;
    }
    const float titleScale = fit(skin, name, skin.ts() * 1.15f, title.w - 2 * d);
    skin.label(name, title.x + d, std::round(pr.y + (pr.h - skin.textH(titleScale)) * .5f), kIvory, titleScale, true);
    if (port) {
        const bool picked = world.starportPickedTotal(side) > 0 && !world.starportBusy(side);
        auto state = [&](SDL_FRect r) { return !picked ? S::Disabled : hot(r) ? S::Hot : S::Normal; };
        button(skin, l.cancel(), I::Close, state(l.cancel()));
        button(skin, pr, I::None, state(pr), tr("PURCHASE"));
    } else if (ready) {
        button(skin, pr, I::None, hot(pr) ? S::Hot : S::Lit, tr("Place now"));
    } else if (primary) {
        const float sideLen = std::round(pr.h * .58f);
        const auto text = tr("Primary");
        const auto scale = fit(skin, text, skin.ts(), pr.w - sideLen - 3 * d);
        const float x = pr.x + pr.w - skin.textW(text, scale, true) - d;
        skin.glyph({x - sideLen - d, std::round(pr.y + (pr.h - sideLen) / 2), sideLen, sideLen}, I::Pin, kAmber, true);
        skin.label(text, x, std::round(pr.y + (pr.h - skin.textH(scale)) / 2), kAmber, scale, true);
    } else if (units) {
        skin.fill(pr, alpha(kAmber, hot(pr) ? 76 : 29));
        skin.outline(pr, hot(pr) ? kAmber : warm, d);
        centre(skin, pr, tr("Make primary"), kAmber, skin.ts() * .94f);
    }
    int over = -1;
    const BuildRingItem* card = nullptr;
    auto itemName = [&](int type) {
        return yard ? sidebar.buildingName(world, type) : sidebar.unitName(world, type);
    };
    game::QueueState active;
    if (yard) active = buildingOrder;
    for (int i = 0; i < count; ++i) {
        const auto& it = options_[i];
        const int factory = world.factoryQueues() ? building : game::kNoIndex;
        if (units && !active.active) active = world.unitQueueFor(side, it.type, factory);
        if (i < start || i >= start + n) continue;
        const auto cell = l.cell(i - start);
        const bool hover = l.hit(mouseX, mouseY) == i - start;
        if (hover) {
            over = it.type;
            if (!port) card = &it;
        }
        sidebar.drawRingIcon(cell, it, world, side, hover, true);
        if (l.single) {
            const auto label = l.cell(1);
            skin.fill(label, alpha(kAmber, hover ? 44 : 15));
            centre(skin, label, itemName(it.type), hover ? kAmber : kIvory, skin.ts());
        }
    }
    SDL_FRect foot = l.footer;
    if (pages_ > 1) {
        previous_ = {foot.x, foot.y, foot.h, foot.h};
        next_ = {foot.x + foot.w - foot.h, foot.y, foot.h, foot.h};
        auto drawArrow = [&](SDL_FRect r, I icon, bool enabled) {
            button(skin, r, icon, !enabled ? S::Disabled : hot(r) ? S::Hot : S::Normal);
        };
        drawArrow(previous_, I::ChevronLeft, page_ > 0);
        drawArrow(next_, I::ChevronRight, page_ + 1 < pages_);
        foot.x += foot.h;
        foot.w -= 2 * foot.h;
    }
    const auto mode = world.factoryQueues() ? tr("Independent") : tr("Shared");
    // A hover may describe another unit. Never show the current order's
    // percentage next to the name of the hovered unit.
    const bool showOrder = active.active && (over < 0 || over == active.type || l.single);
    const auto ink = active.onHold ? kAmber : kReady;
    std::string info = yard ? tr("Buildings") : mode, right;
    if (showOrder) {
        if (!l.single) info = itemName(active.type);
        right = active.onHold ? tr("HOLD") : active.ready ? tr("READY") :
                std::to_string(int(active.fraction * 100)) + "%";
    } else {
        if (over >= 0 && !l.single) info = itemName(over);
        if (pages_ > 1) right = std::to_string(page_ + 1) + "/" + std::to_string(pages_);
    }
    if (port) {
        const int picks = world.starportPickedTotal(side);
        const bool busy = world.starportBusy(side);
        info = busy ? tr("FRIGATE ON ITS WAY") : hot(l.cancel()) ? tr("CANCEL") :
               over >= 0 ? itemName(over) : tr("ORDER");
        if (!busy) right = std::to_string(picks) + "/" + std::to_string(world.starportOrderCap(side)) +
                           "   $" + std::to_string(world.starportOrderValue(side));
    }
    const float ts = skin.ts() * .93f;
    const float tw = skin.textW(right, ts, true);
    const float leftScale = fit(skin, info, ts, foot.w - tw - 4 * d);
    skin.label(info, foot.x + d, std::round(foot.y + (foot.h - skin.textH(leftScale)) / 2),
               over >= 0 || active.active ? kIvory : Colour{222, 203, 174, 255}, leftScale, true);
    if (!right.empty())
        skin.label(right, foot.x + foot.w - tw - d, std::round(foot.y + (foot.h - skin.textH(ts)) / 2), ink, ts, true);
    if (active.active)
        skin.fill({panel.x, panel.y + panel.h - 2 * d, std::round(panel.w * active.fraction), 2 * d}, ink);
    // Only the player's own matching workshops. Show where the work is
    // happening, including a shared order that will leave a different bay.
    // Avoid a second label if the menu already describes the only producer.
    auto badge = [&](const game::QueueState& q, int id, SDL_FRect area, const BuildRingItem& it) {
        const auto rc = l.badge(view, area);
        if (rc.w <= 0) return;
        for (const auto& shown : badges_)
            if (SDL_HasRectIntersectionFloat(&shown.area, &rc)) return;
        badges_.push_back({id, rc});
        const Colour ink = q.onHold ? kAmber : kReady;
        const float portrait = std::round(rc.h * 1.24f);
        const float bar = std::max(2.f, skin.px(1.35f));
        skin.fill(rc, {18, 14, 11, 222});
        sidebar.drawUnitPortrait({rc.x, rc.y, portrait, rc.h - bar}, it, world, side);
        std::string number = std::to_string(int(q.fraction * 100)) + "%";
        if (q.onHold) number = tr("HOLD");
        if (q.ready) number = tr("READY");
        centre(skin, {rc.x + portrait, rc.y, rc.w - portrait, rc.h - bar}, number, kIvory, skin.ts());
        skin.outline(rc, hot(rc) ? kAmber : kLine, d);
        skin.fill({rc.x, rc.y + rc.h - bar, std::round(rc.w * q.fraction), bar}, ink);
    };
    bool sibling = false;
    if (units)
        for (const auto& other : neighbours)
            if (world.canProduceAt(side, options_.front().type, other.building)) sibling = true;
    if (sibling) {
        for (const auto& q : world.unitQueues(side)) {
            const auto it = std::find_if(options_.begin(), options_.end(), [&](const auto& o) { return o.type == q.type; });
            if (it == options_.end()) continue;
            int id = q.factory;
            if (id == game::kNoIndex) {
                const auto* shared = world.unitProducer(side, q.type);
                if (!shared) continue;
                id = shared->index;
            }
            if (id == building) badge(q, id, object, *it);
            else for (const auto& other : neighbours)
                if (other.building == id) badge(q, id, other.area, *it);
        }
    }
    // Keep details off the portraits so the next icon remains a clear target.
    if (card) {
        const auto facts = sidebar.buildCostLine(world, side, card->type, yard, card->cost);
        if (!facts.empty()) {
            std::vector<UiSkin::TipLine> lines;
            if (keyboard) sidebar.productionHints(lines, world, side, card->type, yard, false);
            const float hintScale = std::max(1.f, ts * .90f);
            const float pad = 2 * l.gap;
            const float row = std::ceil(skin.textH(hintScale) + l.gap);
            float width = std::max(panel.w, std::ceil(skin.textW(facts, ts, true)) + 2 * pad);
            for (const auto& line : lines) width = std::max(width, std::ceil(skin.textW(line.text, hintScale)) + 2 * pad);
            const float height = foot.h + (lines.empty() ? 0.f : row * lines.size() + pad);
            const auto band = l.details(view, object, width, height);
            const float ratio = std::min(band.w / width, band.h / height);
            skin.fill(band, alpha(kInk, 244));
            skin.outline(band, alpha(kAmber, 135), d);
            centre(skin, {band.x + d, band.y, band.w - 2 * d, foot.h * ratio}, facts, kIvory, ts * ratio);
            float y = band.y + foot.h * ratio;
            if (!lines.empty()) skin.fill({band.x + pad, y, band.w - 2 * pad, d}, alpha(kAmber, 74));
            y += l.gap * ratio;
            for (const auto& line : lines) {
                const float s = fit(skin, line.text, hintScale * ratio, band.w - 2 * d, false);
                const float x = band.x + (band.w - skin.textW(line.text, s)) * .5f;
                skin.label(line.text, std::round(x), std::round(y + (row * ratio - skin.textH(s)) * .5f), line.colour, s);
                y += row * ratio;
            }
        }
    }
    skin.setScale(oldScale);
}

bool ProductionMenu::scroll(float x, float y, float wheel) {
    if (!contains(x, y)) return false;
    if (!layout_.inside(layout_.panel, x, y)) return true;
    page_ = std::clamp(page_ + (wheel < 0) - (wheel > 0), 0, pages_ - 1);
    return true;
}

ProductionMenu::Choice ProductionMenu::click(float x, float y, int button, const Sidebar& sidebar,
                                              const game::World& w, int side, const BuildRingSite* pinned) {
    if (!contains(x, y) || sitePage(w, side, building_) != kind_) return {};
    const auto& b = w.sides()[side].buildings[building_];
    if (b.type != type_ || (pinned ? !pinned->matches(b) : selectedSite(w, side) != building_)) return {};
    if (button == SDL_BUTTON_LEFT) {
        for (const auto& badge : badges_)
            if (layout_.inside(badge.area, x, y) && w.productionBuilding(side, badge.building)) return {{}, -1, badge.building};
        if (layout_.inside(layout_.primary, x, y)) {
            if (kind_ == BuildRingPage::Units) return {{}, building_};
            if (kind_ == BuildRingPage::Starport) return {sidebar.ringPurchase(w, side)};
            const auto q = w.buildingQueue(side);
            if (q.active && q.ready) return {{SidebarAction::BeginPlacement, q.type}};
        }
        if (kind_ == BuildRingPage::Starport && layout_.inside(layout_.cancel(), x, y) &&
            w.starportPickedTotal(side) > 0 && !w.starportBusy(side)) return {{SidebarAction::StarportCancel}};
        if (pages_ > 1 && layout_.inside(previous_, x, y)) scroll(x, y, 1);
        if (pages_ > 1 && layout_.inside(next_, x, y)) scroll(x, y, -1);
    } else if (button != SDL_BUTTON_RIGHT) return {};
    const int hit = layout_.hit(x, y);
    const int index = page_ * layout_.capacity() + hit;
    if (hit < 0 || index >= int(options_.size())) return {};
    const auto& original = options_[index];
    // Match the visible item, even if a prerequisite changed since draw.
    for (const auto& it : siteItems(sidebar, w, side, building_)) {
        if (it.kind != original.kind || it.type != original.type) continue;
        if (it.factory != game::kNoIndex && (pinned ? pinned->id : w.selectedProducer(side, it.type)) != it.factory) return {};
        return {sidebar.ringClick(it, button, w, side)};
    }
    return {};
}

}  // namespace d2k::render
