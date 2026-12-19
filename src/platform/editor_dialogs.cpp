#include "platform/editor_chrome.hpp"
#include "render/compact_style.hpp"
#include "render/ui_text.hpp"

#include <algorithm>
#include <cmath>

namespace d2k::platform {
using namespace render::compact;
using render::tr;
using render::trf;

namespace {
bool matches(const std::string& value, const std::string& query) {
    return query.empty() || SDL_strcasestr(value.c_str(), query.c_str()) != nullptr;
}
}  // namespace

bool EditorChrome::browserSelected(const Dialog& d) const {
    if (group_ < 0 || group_ >= int(d.lists.size())) return false;
    const auto& g = d.lists[std::size_t(group_)];
    return std::any_of(g.items.begin(), g.items.end(),
                       [&](const auto& it) { return it.enabled && it.selected && matches(it.label, filter_); });
}

void EditorChrome::browser(const Dialog& d, Box area) {
    if (d.lists.empty()) {
        label(area, tr("No maps found"), theme::kDim, 1.15f, Align::Centre);
        return;
    }
    if (group_ < 0 || group_ >= int(d.lists.size())) {
        group_ = 0;
        for (std::size_t i = 0; i < d.lists.size(); ++i)
            for (const auto& item : d.lists[i].items)
                if (item.selected) group_ = int(i);
    }
    const float gap = px(7), bh = px(42), rh = px(34);
    const float cats = std::round(area.w * .30f);
    const Box line{area.x + cats + gap, area.y, area.w - cats - gap, bh - gap};
    const Box search{line.x, line.y, line.w - bh, line.h};
    const bool searching = edit_ && edit_->field.id == filterId;
    if (ui_.hotspot(search, nullptr, false)) {
        Field f;
        f.id = filterId;
        f.kind = Field::Text;
        f.text = filter_;
        beginEdit(f, true, search);
    }
    if (searching) {
        if (edit_->line.value != filter_) browserScroll_ = 0;
        edit_->box = search;
        filter_ = edit_->line.value;
    }
    ui_.textField(search, tr("Find a map"), filter_, searching, true, searching ? &edit_->line : nullptr, space_.scale * 1.1f);
    const Box clear{line.x + line.w - bh + gap, line.y, line.h, line.h};
    if (item(clear, tr("Clear"), !filter_.empty())) {
        finishEdit(false);
        filter_.clear();
        browserScroll_ = 0;
    }
    symbol(clear, editor::kSymNone, filter_.empty() ? theme::kDisabled : kIvory);
    for (std::size_t i = 0; i < d.lists.size(); ++i) {
        const auto& g = d.lists[i];
        const Box b{area.x, area.y + float(i) * bh, cats, bh - gap};
        const auto name = tr(g.label);
        const bool active = int(i) == group_;
        if (item(b, name, true, active)) {
            group_ = int(i);
            browserScroll_ = 0;
        }
        label({b.x + gap, b.y, b.w - px(46), b.h}, name, active ? kAmber : kIvory, 1.06f, Align::Left, active);
        label({b.x + b.w - px(38), b.y, px(31), b.h}, std::to_string(g.items.size()), theme::kDim, 1, Align::Right);
    }
    const auto& group = d.lists[std::size_t(group_)];
    const Box clip{line.x, area.y + bh, line.w - px(9), area.h - bh};
    int count = 0;
    for (const auto& it : group.items)
        if (matches(it.label, filter_)) ++count;
    if (!count) label(clip, tr("No maps found"), theme::kDim, 1.1f, Align::Centre);
    float y = ui_.beginScroll(clip, browserScroll_, rh * float(count), px(6));
    for (const auto& it : group.items) {
        if (!matches(it.label, filter_)) continue;
        const Box b{clip.x, y, clip.w, rh - px(2)};
        y += rh;
        if (item(b, it.label, it.enabled, it.selected, false, true)) {
            send(Action::BrowserRow, it.id);
            if (doubleClick_ && it.enabled)
                if (auto id = editor_ui::dialogAccept(d)) send(Action::DialogButton, id);
        }
        if (b.y + b.h <= clip.y || b.y >= clip.y + clip.h) continue;
        const auto note = std::string(tr(it.note.c_str()));
        const float side = note.empty() ? 0 : std::min(b.w * .36f, ui_.textWidth(note, space_.scale) + gap * 2);
        label({b.x + gap, b.y, b.w - side - gap * 2, b.h}, it.label, it.selected ? kAmber : kIvory, 1.12f, Align::Left, it.selected);
        if (side) label({b.x + b.w - side - gap, b.y, side, b.h}, note, theme::kDim, 1, Align::Right);
    }
    ui_.endScroll();
    doubleClick_ = false;
}

void EditorChrome::dialog(const Model& m) {
    const auto& d = m.dialog;
    const float sw = space_.header.w, sh = space_.footer.y + space_.footer.h;
    const bool browse = d.kind == Dialog::Browser;
    const bool form = !d.fields.empty();
    const float margin = px(20), pad = px(24);
    const float w = std::min(sw - 2 * margin, px(browse ? 895 : form ? 622 : 545));
    const float inner = w - pad * 2;
    const float top = px(61), foot = px(70);
    std::string text = editor_ui::substitute(tr(d.text.c_str()), d.textArgs);

    const auto kind = edit_ ? editor_ui::mapClass(d, edit_->field.id, edit_->line.value) : editor_ui::mapClass(d);
    const bool compatible = kind != editor_ui::MapClass::Invalid;
    switch (kind) {
    case editor_ui::MapClass::Experimental:
        text = tr("Experimental · 2D and Modern AI only");
        break;
    case editor_ui::MapClass::Invalid:
        text = tr("Missions support up to 255 × 255 tiles.");
        break;
    case editor_ui::MapClass::Extended:
        text = tr("OpenD2K only · 2D and 3D");
        break;
    default:
        break;
    }
    const float ts = space_.scale * 1.14f;
    const float body = text.empty() ? 0 : ui_.wrapped(text, {0, 0, inner - px(10), 10000}, kIvory, ts, 0, false) + px(17);
    const float fieldsH = fieldsHeight(d.fields, true);
    const bool progress = d.kind == Dialog::Progress || d.progress > 0;
    const float contentH = browse ? px(495) : std::ceil(std::max(px(52), fieldsH + body + px(2)));
    const float h = std::min(sh - 2 * margin, top + contentH + foot + (progress ? px(8) : 0));
    const Box frame{std::floor((sw - w) * .5f), std::floor((sh - h) * .5f), w, h};
    ui_.fill({0, 0, sw, sh}, {5, 4, 3, 179});
    ui_.fill({frame.x + px(5), frame.y + px(10), w, h}, {0, 0, 0, 117});
    ui_.gradient(frame, {44, 35, 27, 255}, {26, 21, 17, 255});
    ui_.outline(frame, {155, 114, 61, 255}, std::max(1.f, px(1)));
    ui_.fill({frame.x + 1, frame.y + 1, w - 2, px(3)}, d.kind == Dialog::Error ? theme::kBad : theme::kAccent);
    const Box title{frame.x + pad, frame.y + px(7), inner, top - px(10)};
    label(title, tr(d.title), kIvory, 1.75f, Align::Left, true);
    const Box content{title.x, frame.y + top, inner, h - top - foot - (progress ? px(8) : 0)};
    if (browse) browser(d, content);
    else {
        const Box clip{content.x, content.y, inner - px(10), content.h};
        float y = ui_.beginScroll(clip, dialogScroll_, contentH, px(6));
        if (!text.empty()) {
            const auto ink = !compatible || d.kind == Dialog::Error ? theme::kBad : theme::kDim;
            // Each line shares the scroll area's clip, including long messages.
            auto lineY = y;
            for (const auto& t : ui_.textLines(text, clip.w, ts)) {
                ui_.text(t, clip.x, lineY, ink, ts, Align::Left, false);
                lineY += ui_.textHeight(ts);
            }
            y += body;
        }
        fields(d.fields, {clip.x, y, clip.w, 0}, true);
        ui_.endScroll();
    }
    if (progress) {
        const Box bar{content.x, content.y + content.h, inner, px(4)};
        ui_.fill(bar, kLine);
        ui_.fill({bar.x, bar.y, bar.w * std::clamp(d.progress, 0.f, 1.f), bar.h}, kAmber);
    }
    const float buttonsY = frame.y + h - foot;
    ui_.fill({title.x, buttonsY + px(5), inner, 1}, kLine);
    float x = frame.x + w - pad;
    const float gap = px(9);
    const auto cap = std::floor((inner + gap) / float(std::max<std::size_t>(1, d.buttons.size()))) - gap;
    for (auto it = d.buttons.rbegin(); it != d.buttons.rend(); ++it) {
        const auto& btn = *it;
        const bool primary = it == d.buttons.rend() - 1;
        const bool on = btn.enabled && (!primary || (compatible && (!browse || browserSelected(d))));
        const auto t = tr(btn.label);
        const float bw = std::min(cap, std::max(px(114), ui_.textWidth(t, space_.scale * 1.17f) + px(38)));
        x -= bw;
        const Box b{x, buttonsY + px(18), bw, px(36)};
        if (item(b, t, on, false, primary)) send(Action::DialogButton, btn.id);
        const auto ink = !on ? theme::kDisabled : primary ? kInk : btn.id == editor_ui::Core::kBtnDiscard ? theme::kBad : kIvory;
        label({x + gap, b.y, b.w - 2 * gap, b.h}, t, ink, 1.15f, Align::Centre, true);
        x -= gap;
    }
}
}  // namespace d2k::platform
