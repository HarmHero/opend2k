#include "platform/editor_chrome.hpp"
#include "platform/editor_symbols.hpp"
#include "platform/editor_view.hpp"
#include "render/compact_style.hpp"
#include "render/ui_text.hpp"

#include <algorithm>
#include <cstdlib>
#include <cmath>

namespace d2k::platform {
using namespace render::compact;
using editor_ui::substitute;
using render::tr;
using render::trf;

namespace {
SDL_FRect box(editor::RectF r) { return {r.x, r.y, r.w, r.h}; }
bool inside(const SDL_FRect& r, float x, float y) { return x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h; }
std::string shortcut(const editor::ToolInfo& t) {
    std::string s = tr(t.label);
    if (!t.shortcut.empty()) {
        auto key = t.shortcut;
#ifdef __APPLE__
        if (key.rfind("Ctrl+", 0) == 0) key.replace(0, 5, "Cmd+");
#endif
        s += "   " + key;
    }
    return s;
}
}  // namespace

EditorChrome::EditorChrome(Ui& ui) : ui_(ui) {
    if (const char* flag = std::getenv("D2K_EDITOR_PLAIN"); flag && *flag == '1') plain_ = std::make_unique<EditorPlainChrome>(ui);
}

EditorChrome::~EditorChrome() { finishEdit(false); }

void EditorChrome::send(Action::Kind kind, Id id, int value, const std::string& text, float x, float y) {
    if (kind != Action::None) actions_.push_back({kind, id, value, text, x, y});
}

void EditorChrome::beginEdit(const Field& f, bool dialog, const Box& r) {
    if (edit_ && edit_->field.id == f.id && edit_->dialog == dialog) return;
    finishEdit(true);
    edit_.emplace();
    auto& e = *edit_;
    e.field = f;
    e.box = r;
    e.dialog = dialog;
    const bool number = f.kind == Field::Int;
    e.line.start(number ? std::to_string(f.value) : f.text, number ? 12 : 4096);
    if (number) e.line.all();
    ui_.startText(SDL_GetKeyboardFocus());
}

void EditorChrome::finishEdit(bool commit) {
    if (!edit_) return;
    auto& e = *edit_;
    const auto& f = e.field;
    if (e.field.id == filterId) {
        filter_ = commit ? e.line.value : e.field.text;
    } else if (commit) {
        const auto kind = e.dialog ? Action::DialogField : Action::FieldChanged;
        if (f.kind == Field::Int) {
            const int v = editor_ui::integer(f, e.line.value);
            if (v != f.value) send(kind, f.id, v);
        } else if (e.line.value != f.text) send(kind, f.id, f.value, e.line.value);
    }
    if (auto* w = SDL_GetKeyboardFocus()) SDL_StopTextInput(w);
    edit_.reset();
}

editor::EditorLayout EditorChrome::layout(const Model& m, int width, int height) {
    if (plain_) return plain_->layout(m, width, height);
    if (first_) {
        first_ = false;
        showIssues_ = m.errors > 0;
        ui_.resetFocus();
    }
    if (m.dialog.kind != lastDialog_) {
        finishEdit(false);
        lastDialog_ = m.dialog.kind;
        browserScroll_ = dialogScroll_ = 0;
        group_ = -1;
        filter_.clear();
        doubleClick_ = false;
        keyboard_ = dragOverview_ = overPressed_ = false;
        ui_.resetFocus();
    }
    if (m.paletteTab != lastTab_) {
        lastTab_ = m.paletteTab;
        finishEdit(false);
    }
    space_ = editor_ui::workspace(width, height, showIssues_ && !m.issues.empty());
    return space_.layout();
}

bool EditorChrome::handleEvent(const SDL_Event& e, const Model& m) {
    if (plain_) return plain_->handleEvent(e, m);
    const bool dialog = m.dialog.kind != Dialog::None;
    if (dialog && e.type == SDL_EVENT_MOUSE_BUTTON_UP) doubleClick_ = e.button.clicks == 2;
    if (e.type == SDL_EVENT_WINDOW_FOCUS_LOST) {
        dragOverview_ = overPressed_ = false;
        if (edit_) finishEdit(true);
        return false;
    }
    if (edit_) {
        if (e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_TAB) keyboard_ = true;
        auto& current = *edit_;
        const bool press =
            e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button == SDL_BUTTON_LEFT && inside(current.box, e.button.x, e.button.y);
        if (e.type == SDL_EVENT_MOUSE_BUTTON_UP) current.selecting = false;
        if ((press || (current.selecting && e.type == SDL_EVENT_MOUSE_MOTION)) && current.line.composition.empty()) {
            Ui::ModernScope modern(ui_);
            const float size = space_.scale * (current.dialog ? (current.field.id == filterId ? 1.1f : 1.15f) : 1.06f);
            const float x = (press ? e.button.x : e.motion.x) - current.box.x - 6 * size + current.line.scroll;
            const auto offset = current.line.closest(x, [&](const std::string& s) { return ui_.textWidth(s, size); });
            if (press && e.button.clicks >= 2) current.line.all();
            else current.line.jump(offset, !press || (SDL_GetModState() & SDL_KMOD_SHIFT));
            current.selecting = !(press && e.button.clicks >= 2);
            if (press) overPressed_ = true;
            return true;
        }
        auto result = ui_.editLine(edit_->line, e);
        if (result != Ui::TextResult::None) {
            if (result == Ui::TextResult::Submit || result == Ui::TextResult::Cancel) finishEdit(result == Ui::TextResult::Submit);
            return true;
        }
        if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && !inside(edit_->box, e.button.x, e.button.y)) finishEdit(true);
    }
    if (e.type == SDL_EVENT_KEY_DOWN) {
        const auto key = e.key.key;
        if (key == SDLK_TAB) keyboard_ = true;
        if (dialog) {
            if (key == SDLK_ESCAPE) {
                ui_.takeBack();
                if (auto id = editor_ui::dialogCancel(m.dialog)) send(Action::DialogButton, id);
            } else if (!keyboard_ && (key == SDLK_RETURN || key == SDLK_KP_ENTER)) {
                ui_.takeActivate();
                if (!e.key.repeat && (m.dialog.kind != Dialog::Browser || browserSelected(m.dialog))) {
                    if (auto id = editor_ui::dialogAccept(m.dialog)) send(Action::DialogButton, id);
                }
            } else if (!keyboard_ && key == SDLK_SPACE) ui_.takeActivate();
            return true;
        }
        if (key == SDLK_TAB) return true;
        if (key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_SPACE) {
            if (keyboard_) return true;
            ui_.takeActivate();
        }
        return false;
    }
    if (dialog) {
        if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN || e.type == SDL_EVENT_MOUSE_MOTION) keyboard_ = false;
        return e.type != SDL_EVENT_QUIT;
    }
    float x = 0, y = 0;
    switch (e.type) {
    case SDL_EVENT_MOUSE_MOTION:
        x = e.motion.x;
        y = e.motion.y;
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        x = e.button.x;
        y = e.button.y;
        break;
    case SDL_EVENT_MOUSE_WHEEL:
        x = e.wheel.mouse_x;
        y = e.wheel.mouse_y;
        break;
    default:
        return false;
    }
    keyboard_ = false;
    const bool panel = !space_.viewport.contains(x, y);
    if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
        overPressed_ = panel;
        dragOverview_ = e.button.button == SDL_BUTTON_LEFT && space_.overview.contains(x, y);
    }
    const bool own = panel || overPressed_;
    if (e.type == SDL_EVENT_MOUSE_BUTTON_UP) overPressed_ = false;
    return own;
}

float EditorChrome::px(float n) const { return std::round(n * space_.scale); }
void EditorChrome::label(Box r, const std::string& text, Colour ink, float size, Align align, bool bold) {
    if (text.empty() || r.w < 3 || r.h < 4) return;
    Ui::BoldScope weight(ui_, bold);
    const float s = std::min(space_.scale * size, r.h * .071f);
    const float x = align == Align::Left ? r.x : align == Align::Right ? r.x + r.w : r.x + r.w * .5f;
    const auto t = ui_.ellipsize(text, r.w, s);
    ui_.text(t, x, r.y + std::round((r.h - ui_.textHeight(s)) * .5f), ink, s, align, false);
}

bool EditorChrome::item(Box r, const std::string& tip, bool enabled, bool active, bool primary, bool quiet) {
    const bool hover = !behindModal_ && ui_.overField(r);
    const bool focused = enabled && keyboard_ && !behindModal_ && ui_.focus() == ui_.widgetCount();
    const bool hot = hover || focused;
    if (hot && !tip.empty()) hint_ = tip;
    const bool hit = enabled && !behindModal_ && ui_.hotspot(r, nullptr, false);
    if (!quiet || hot || active || primary) {
        const bool strong = primary && enabled;
        Colour a = strong ? Colour{237, 177, 88, 255} : active ? Colour{92, 65, 33, 255} : Colour{48, 39, 30, 255};
        Colour b = strong ? Colour{203, 137, 57, 255} : active ? Colour{65, 46, 26, 255} : Colour{37, 30, 24, 255};
        if (enabled && hot) {
            a = strong ? kAmber : Colour{105, 77, 43, 255};
            b = strong ? Colour{236, 163, 72, 255} : Colour{70, 50, 31, 255};
        }
        if (!enabled) a = b = Colour{33, 28, 23, 255};
        if (hover && enabled && ui_.mouseDown()) std::swap(a, b);
        ui_.gradient(r, a, b);
        const auto edge = active || strong || (enabled && hot) ? kAmber : Colour{83, 68, 49, 255};
        ui_.outline(r, edge, std::max(1.f, px(active ? 1.5f : .65f)));
    }
    return hit;
}

void EditorChrome::arrow(Box r, int dir, Colour ink) {
    const float x = r.x + r.w * .5f, y = r.y + r.h * .5f;
    const float w = px(3), h = px(5);
    SDL_SetRenderDrawColor(ui_.renderer(), ink.r, ink.g, ink.b, ink.a);
    for (int i = 0; i < std::max(1, int(px(1.6f))); ++i) {
        const float dx = float(dir) * w, a = x + float(i);
        SDL_RenderLine(ui_.renderer(), a - dx, y - h, a + dx, y);
        SDL_RenderLine(ui_.renderer(), a + dx, y, a - dx, y + h);
    }
}

void EditorChrome::symbol(Box r, editor::Symbol sym, Colour ink, bool saveCopy) {
    const float edge = std::min({r.h, r.w, px(23)});
    editorSymbol(ui_, {r.x + std::round((r.w - edge) / 2), r.y + std::round((r.h - edge) / 2), edge, edge}, sym, ink, saveCopy);
}
void EditorChrome::section(Box r, const char* text, const std::string& detail) {
    const std::string t = tr(text);
    const float bar = std::max(1.f, px(2));
    ui_.fill({r.x, r.y + r.h * .28f, bar, r.h * .44f}, theme::kAccent);
    const float right = detail.empty() ? 0 : std::min(r.w * .4f, ui_.textWidth(detail, space_.scale) + px(8));
    label({r.x + px(8), r.y, r.w - px(8) - right, r.h}, t, kAmber, 1.08f, Align::Left, true);
    if (right) label({r.x + r.w - right, r.y, right, r.h}, detail, theme::kDim, .98f, Align::Right);
}
void EditorChrome::header(const Model& m) {
    const auto r = box(space_.header);
    ui_.gradient(r, {42, 33, 25, 255}, {29, 24, 20, 255});
    ui_.fill({0, r.h - 1, r.w, 1}, kLine);
    const float pad = px(12), gap = px(4), bh = px(34);
    const float maxTitle = std::min(px(300), std::floor(r.w * .225f));
    std::vector<float> widths;
    widths.reserve(m.actions.size());
    const float icon = std::min(px(36), std::floor((r.w - maxTitle - pad) / float(std::max<std::size_t>(1, m.actions.size()))) - gap);
    float used = 0;
    for (const auto& a : m.actions) {
        // Save becomes Save a copy on an imported document. Keep Open and
        // New in the same place when the user switches documents.
        float tw = ui_.textWidth(tr(a.label), space_.scale * 1.12f);
        if (a.id == editor_ui::Core::kBtnSave)
            tw = std::max({tw, ui_.textWidth(tr("Save"), space_.scale * 1.12f), ui_.textWidth(tr("Save a copy"), space_.scale * 1.12f)});
        const float w = icon + tw + px(13);
        widths.push_back(w);
        used += w + gap;
    }
    // Never cut an action off the end of the bar. Drop labels as a group
    // for paired actions first. Their icons and shortcut hints remain.
    using editor_ui::Core;
    for (const auto id : {Core::kBtnUndo, Core::kBtnRedo, Core::kBtnClose, Core::kBtnSaveCopy, Core::kBtnNew, Core::kBtnOpen,
                          Core::kBtnGenerate, Core::kBtnValidate, Core::kBtnSave, Core::kBtnTest}) {
        if (used + maxTitle + pad <= r.w) break;
        for (std::size_t i = 0; i < widths.size(); ++i)
            if (m.actions[i].id == id) {
                used -= widths[i] - icon;
                widths[i] = icon;
            }
    }
    float x = std::round(r.w - used - pad + gap);
    const float tw = std::min(x - 2 * pad, px(360));
    const auto name = m.title.empty() ? std::string(tr("Map editor")) : m.title == "Untitled" && !m.modified ? tr("Untitled") : m.title;
    const auto offset = m.modified ? px(12) : 0;
    if (m.modified) ui_.fill({pad, px(15), px(6), px(6)}, kAmber);
    label({pad + offset, px(5), tw - offset, px(24)}, name, kIvory, 1.43f, Align::Left, true);
    const auto size = std::to_string(m.width) + " × " + std::to_string(m.height);
    label({pad, px(28), tw, px(19)}, size + "   ·   " + (m.experimental ? std::string(tr("Experimental")) : m.tileset), theme::kDim, .99f);
    if (ui_.overField({0, 0, x, r.h}) && !m.where.empty()) hint_ = m.where;
    for (std::size_t i = 0; i < m.actions.size(); ++i) {
        const auto& a = m.actions[i];
        const auto cmd = editor_ui::command(a.id);
        const bool primary = cmd == Action::Test;
        const bool enabled = a.enabled && !m.busy && (!primary || m.canTest);
        const auto b = Box{x, px(10), widths[i], bh};
        auto help = shortcut(a);
        if (cmd == Action::Undo && *m.undoLabel) help += "  ·  " + std::string(tr(m.undoLabel));
        if (cmd == Action::Redo && *m.redoLabel) help += "  ·  " + std::string(tr(m.redoLabel));
        if (primary && !enabled && m.errors > 0) help = tr("Fix the errors in the list before testing.");
        if (item(b, help, enabled, false, primary)) {
            if (cmd == Action::Validate) {
                showIssues_ = true;
                issuesScroll_ = 0;
            }
            send(cmd);
        }
        const auto c = !enabled ? theme::kDisabled : primary ? kInk : kIvory;
        symbol({x, b.y, icon, b.h}, editor::Symbol(a.icon.a), c, cmd == Action::SaveCopy);
        if (b.w > icon)
            label({x + icon, b.y, b.w - icon - px(4), b.h}, tr(a.label), c, 1.1f, a.id == Core::kBtnSave ? Align::Centre : Align::Left,
                  primary);
        x += b.w + gap;
    }
}

void EditorChrome::sidebar(const Model& m) {
    const auto r = box(space_.left);
    ui_.fill(r, kInk);
    ui_.fill({r.w - 1, r.y, 1, r.h}, kLine);
    const float pad = px(11), gap = px(4), step = px(43);
    const float width = r.w - 2 * pad;
    const int cols = std::max(3, std::min(5, int((width + gap) / px(39))));
    const auto rows = (int(m.tools.size()) + cols - 1) / cols;
    const float tall = px(32) + float(rows) * step + px(37) + fieldsHeight(m.toolOptions, false) + fieldsHeight(m.symmetry, false) + px(38) +
                       fieldsHeight(m.layers, false) + px(12);
    const Box clip{pad, r.y + gap, width, r.h - 2 * gap};
    float y = ui_.beginScroll(clip, toolsScroll_, tall, px(5));
    section({pad, y, width, px(32)}, "Tools");
    y += px(32);
    std::string current, key;
    const float pitch = (width + gap) / float(cols);
    for (std::size_t i = 0; i < m.tools.size(); ++i) {
        const auto& t = m.tools[i];
        const Box b{pad + std::round(float(int(i) % cols) * pitch), y + step * float(int(i) / cols), std::floor(pitch) - gap, step - gap};
        auto tip = shortcut(t);
        if (!t.enabled && (t.icon.a == editor::kSymUnit || t.icon.a == editor::kSymBuilding))
            tip += "   ·   " + std::string(tr("Mission maps only"));
        if (item(b, tip, t.enabled, t.active)) send(Action::Tool, t.id);
        symbol(b, editor::Symbol(t.icon.a), !t.enabled ? theme::kDisabled : t.active ? kAmber : kIvory);
        if (t.active) {
            current = tr(t.label);
            key = t.shortcut;
        }
    }
    y += step * float(rows);
    label({pad, y, width - px(26), px(32)}, current, kAmber, 1.17f, Align::Left, true);
    if (!key.empty()) label({pad + width - px(25), y, px(25), px(32)}, key, theme::kDim, 1, Align::Right);
    y += px(37);
    y = fields(m.toolOptions, {pad, y, width, 0}, false);
    y = fields(m.symmetry, {pad, y, width, 0}, false);
    section({pad, y + px(6), width, px(32)}, "Layers");
    y += px(38);
    fields(m.layers, {pad, y, width, 0}, false);
    ui_.endScroll();
}

void EditorChrome::overview(const Model& m, EditorView& view, const Box& cam) {
    const auto r = box(space_.overview);
    const float step = px(30), gap = px(4);
    Box line{r.x, r.y - step - gap * 2, r.w, step};
    section({line.x, line.y, line.w - step * 3, step}, "Overview");
    for (int i = 0; i < 3; ++i) {
        const Box b{r.x + r.w - float(3 - i) * step, line.y + gap * .5f, step - gap, step - gap};
        const auto title = tr(i == 0 ? "Zoom out" : i == 1 ? "Zoom in" : "Fit");
        if (item(b, title, !m.busy)) send(Action::Zoom, 0, 0, {}, i == 0 ? .8f : i == 1 ? 1.25f : 0.f);
        if (i < 2) {
            ui_.fill({b.x + b.w * .26f, b.y + b.h * .46f, b.w * .48f, px(2)}, kIvory);
            if (i == 1) ui_.fill({b.x + b.w * .46f, b.y + b.h * .26f, px(2), b.h * .48f}, kIvory);
        } else {
            ui_.outline({b.x + b.w * .22f, b.y + b.h * .28f, b.w * .56f, b.h * .44f}, kIvory, std::max(1.f, px(1.5f)));
        }
    }
    ui_.fill(r, {12, 10, 8, 255});
    if (view.ready()) {
        // Constrain the camera rectangle to the fitted thumbnail even if
        // the map is smaller than the viewport along one or both axes.
        Box visible = cam;
        visible.x = std::clamp(cam.x, 0.f, float(m.width));
        visible.y = std::clamp(cam.y, 0.f, float(m.height));
        visible.w = std::clamp(cam.x + cam.w - visible.x, 0.f, float(m.width) - visible.x);
        visible.h = std::clamp(cam.y + cam.h - visible.y, 0.f, float(m.height) - visible.y);
        view.drawOverview(r, visible);
    } else label(r, tr("Overview"), theme::kDim, 1, Align::Centre);
    ui_.outline(r, kLine);
    if (!behindModal_ && dragOverview_) {
        float cx, cy;
        if (view.overviewToCell(r, ui_.mouseX(), ui_.mouseY(), cx, cy)) send(Action::CentreOn, 0, 0, {}, cx, cy);
        if (!ui_.mouseDown()) dragOverview_ = false;
    }
    if (ui_.overField(r)) hint_ = tr("Centre camera");
}

void EditorChrome::issueMark(Box r, editor::Issue::Severity severity) {
    const auto ink = severity == editor::Issue::Error ? theme::kBad : severity == editor::Issue::Warning ? kAmber : theme::kDim;
    ui_.fill({r.x, r.y + r.h * .25f, px(3), r.h / 2}, ink);
    label(r, severity == editor::Issue::Note ? "i" : "!", ink, 1.15f, Align::Centre, true);
}

void EditorChrome::issues(const Model& m) {
    const auto tray = box(space_.issues);
    if (tray.h <= 0) return;
    ui_.fill(tray, {28, 23, 19, 255});
    ui_.fill({tray.x, tray.y, tray.w, 1}, kLine);
    const float pad = px(12), rh = px(30);
    section({tray.x + pad, tray.y, tray.w - rh - pad * 2, rh}, "Check map");
    Box close{tray.x + tray.w - rh, tray.y + px(2), rh - px(4), rh - px(4)};
    if (item(close, tr("Close"), true, false, false, true)) showIssues_ = false;
    symbol(close, editor::kSymNone, theme::kDim);
    const Box list{tray.x + pad, tray.y + rh, tray.w - 2 * pad, tray.h - rh - px(4)};
    float y = ui_.beginScroll(list, issuesScroll_, rh * float(m.issues.size()), px(6));
    for (std::size_t i = 0; i < m.issues.size(); ++i, y += rh) {
        const auto& issue = m.issues[i];
        const auto sentence = substitute(tr(issue.text), issue.args);
        const Box b{list.x, y, list.w, rh - px(2)};
        if (item(b, sentence, issue.located, false, false, true)) send(Action::JumpTo, Id(i));
        if (y + rh < list.y || y > list.y + list.h) continue;
        issueMark({b.x, y, rh, b.h}, issue.severity);
        const auto extra = issue.located ? px(86) : pad;
        label({b.x + rh, b.y, b.w - rh - extra, b.h}, sentence, kIvory, 1.06f);
        if (issue.located)
            label({b.x + b.w - extra, b.y, extra - px(6), b.h}, std::to_string(issue.x) + ", " + std::to_string(issue.y), kAmber, 1,
                  Align::Right);
    }
    ui_.endScroll();
}

void EditorChrome::footer(const Model& m) {
    const Box bottom = box(space_.footer);
    ui_.fill(bottom, {35, 28, 21, 255});
    ui_.fill({0, bottom.y, bottom.w, 1}, kLine);
    const auto note = substitute(tr(m.status), m.statusArgs);
    const auto summary = trf("Errors %d · Warnings %d", m.errors, m.warnings);
    const auto w = std::min(bottom.w * .36f, ui_.textWidth(summary, space_.scale * 1.04f) + px(30));
    const Box b{bottom.w - w, bottom.y + 1, w, bottom.h - 1};
    if (item(b, summary, !m.issues.empty(), space_.issues.h > 0, false, true)) showIssues_ = !showIssues_;
    label(b, summary, m.errors ? theme::kBad : m.warnings ? kAmber : kReady, 1.04f, Align::Centre, true);
    const float available = b.x - px(24);
    if (!hint_.empty()) label({px(12), bottom.y, available, bottom.h}, hint_, kAmber, 1.05f);
    else {
        const auto split = m.message.empty() ? available : std::min(available * .5f, ui_.textWidth(note, space_.scale * 1.02f) + px(6));
        label({px(12), bottom.y, split, bottom.h}, note, theme::kDim, 1.02f);
        if (!m.message.empty()) label({px(18) + split, bottom.y, available - split - px(6), bottom.h}, m.message, kIvory, 1.02f);
    }
}

void EditorChrome::draw(const Model& m, EditorView& view, const Box& cam) {
    if (plain_) return plain_->draw(m, view, cam);
    Ui::ModernScope modern(ui_);
    const float oldText = ui_.textScale, oldBody = ui_.bodyScale;
    ui_.textScale = space_.scale * 1.08f;
    ui_.bodyScale = space_.scale;
    hint_.clear();
    behindModal_ = m.dialog.kind != Dialog::None;
    if (behindModal_) ui_.holdInput();
    header(m);
    sidebar(m);
    ui_.fill(box(space_.right), kInk);
    ui_.fill({space_.right.x, space_.right.y, 1, space_.right.h}, kLine);
    palette(m, view);
    overview(m, view, cam);
    issues(m);
    footer(m);
    if (behindModal_) {
        ui_.restoreInput();
        behindModal_ = false;
        dialog(m);
    }
    ui_.textScale = oldText;
    ui_.bodyScale = oldBody;
}
}  // namespace d2k::platform
