#include "platform/uil_pages.hpp"

#include "platform/movies.hpp"
#include "platform/ui.hpp"

namespace d2k::platform {

namespace {

bool hasBackground(const formats::UilPage& p) {
    for (const auto& w : p.widgets)
        if (w.kind == "BACKGROUND") return true;
    return false;
}

const formats::UilWidget* findButton(const formats::UilPage& p, const std::string& name) {
    for (const auto& w : p.widgets)
        if (w.kind == "BUTTON" && w.name == name) return &w;
    return nullptr;
}

}  // namespace

UilPageStack::UilPageStack(SDL_Renderer* r, Ui& ui, Settings& settings) : r_(r), ui_(ui), settings_(settings), res_(r) {}

UilPageStack::~UilPageStack() {
    if (textInput_) SDL_StopTextInput(SDL_GetRenderWindow(r_));
}

std::string UilPageStack::pageFile(const std::string& menu) const { return res_.menuFile(menu); }

const formats::UilPage* UilPageStack::page(const std::string& menu) const {
    return res_.page(pageFile(menu));
}

void UilPageStack::setStack(const std::vector<std::string>& menus) {
    movieMenu_.clear();
    stack_.clear();
    states_.clear();
    view_.reset();
    for (const std::string& m : menus) {
        stack_.push_back(m);
        enter(m, states_[m] = UilState{});
    }
    navigated_ = true;
}

void UilPageStack::jump(const std::string& menu) {
    navigated_ = true;
    if (special(menu)) return;
    stack_.push_back(menu);
    view_.reset();
    enter(menu, states_[menu] = UilState{});
    // A page that is just a movie: play it, then its end command (at once when it cannot play).
    if (const formats::UilPage* p = page(menu)) {
        for (const auto& w : p->widgets) {
            if (w.kind != "MOVIE") continue;
            // The main menu's "Replay intro" (MVE_REPLAYINTRO1/2) plays even with cutscenes off.
            const bool asked = menu.rfind("MVE_REPLAYINTRO", 0) == 0;
            if (movies_ && movies_->play(w.name, 0, asked)) {
                movieMenu_ = menu;
                movieCommands_ = w.commands();
                return;
            }
            run(menu, w.commands());
            return;
        }
    }
}

void UilPageStack::back() {
    navigated_ = true;
    if (!stack_.empty()) {
        states_.erase(stack_.back());
        stack_.pop_back();
    }
    view_.reset();
    if (stack_.empty()) { stackEmpty(); return; }
    // The original builds the page again (its Init commands read the globals again).
    enter(current(), states_[current()] = UilState{});
}

void UilPageStack::quitTo(const std::string& menu) {
    stack_.clear();
    states_.clear();
    jump(menu);
}

void UilPageStack::press(const std::string& menu, const std::string& button) {
    const formats::UilPage* p = page(menu);
    if (!p) return;
    if (const formats::UilWidget* w = findButton(*p, button)) run(menu, w->commands());
}

void UilPageStack::run(const std::string& menu, const std::vector<std::string>& cmds) {
    for (const std::string& c : cmds) {
        const auto sp = c.find(' ');
        const std::string op = c.substr(0, sp);
        const std::string arg = sp == std::string::npos ? std::string() : c.substr(sp + 1);
        if (op == "JumpToMenu") {
            jump(arg);
        } else if (op == "BackMenu") {
            back();
        } else if (op == "BackMenuAndJumpTo") {
            if (!stack_.empty()) {
                states_.erase(stack_.back());
                stack_.pop_back();
            }
            jump(arg);
        } else if (op == "QuitAndJumpToMenu") {
            quitTo(arg);
        } else if (op == "PlaySample") {
            if (arg != "BUTTON") sounds_.push_back({arg, false});  // BUTTON: the click already
        } else {
            command(menu, op, arg);
        }
        if (navigated_) return;  // the page this list belonged to is gone
    }
}

std::string UilPageStack::escapeButton(const std::string& menu) const {
    const formats::UilPage* p = page(menu);
    if (!p) return {};
    UilOverrides ov;
    const_cast<UilPageStack*>(this)->overrides(menu, ov);
    for (const char* n : {"cancel", "no", "resume", "done", "continue", "ok"}) {
        if (findButton(*p, n) && !ov.hidden.count(n) && !ov.disabled.count(n)) return n;
    }
    return {};
}

std::string UilPageStack::enterButton(const std::string& menu) const {
    const formats::UilPage* p = page(menu);
    if (!p) return {};
    UilOverrides ov;
    const_cast<UilPageStack*>(this)->overrides(menu, ov);
    for (const auto& w : p->widgets) {
        if (w.kind != "BUTTON" || ov.hidden.count(w.name) || ov.disabled.count(w.name)) continue;
        for (const auto& c : w.commands())
            if (c == "EnterActions") return w.name;
    }
    for (const char* n : {"ok", "yes", "yesAbort", "yesDelete", "start", "loadGame", "saveGame", "deleteGame", "done",
                          "continue", "resume"}) {
        if (findButton(*p, n) && !ov.hidden.count(n) && !ov.disabled.count(n)) return n;
    }
    return {};
}

void UilPageStack::drawPages(const UiStage& st) {
    navigated_ = false;
    if (!movieMenu_.empty() && !(movies_ && movies_->active())) {  // the movie is over
        const std::string menu = std::move(movieMenu_);
        const std::vector<std::string> cmds = std::move(movieCommands_);
        movieMenu_.clear();
        run(menu, cmds);
        if (stack_.empty()) return;
    }
    if (stack_.empty()) return;
    // Dialogs (pages without a background) are drawn over the pages below them.
    int first = int(stack_.size()) - 1;
    while (first > 0) {
        const formats::UilPage* p = page(stack_[std::size_t(first)]);
        if (p && hasBackground(*p)) break;
        --first;
    }
    const int top = int(stack_.size()) - 1;
    for (int i = first; i <= top; ++i) {
        const std::string menu = stack_[std::size_t(i)];
        const formats::UilPage* p = page(menu);
        if (!p) {
            if (i == top) {
                UilView::text(ui_, st, "Missing page " + pageFile(menu) + ".uil (Esc: back)", 20, 20, {220, 200, 160, 255});
                if (ui_.takeBack() || ui_.clicked()) back();
            }
            continue;
        }
        UilOverrides ov;
        overrides(menu, ov);
        UilState& s = states_[menu];
        if (i != top) {
            ov.inert = true;
            UilView passive;
            passive.draw(res_, ui_, *p, st, ov, &s);
            drawExtra(menu, st, false);
            continue;
        }
        const std::string released = view_.draw(res_, ui_, *p, st, ov, &s);
        const UilEvents ev = view_.events();
        drawExtra(menu, st, true);
        if (navigated_) break;  // drawExtra navigated (e.g. a click on the credits)
        // Edit boxes get SDL text input while focused.
        const bool wantText = !s.focus.empty();
        if (wantText != textInput_) {
            textInput_ = wantText;
            if (wantText) SDL_StartTextInput(SDL_GetRenderWindow(r_));
            else SDL_StopTextInput(SDL_GetRenderWindow(r_));
        }
        if (!ev.checked.empty() || !ev.changed.empty() || !ev.selected.empty() || !ev.activated.empty() ||
            !ev.edited.empty())
            widgetEvent(menu, ev, s);
        if (navigated_) break;
        if (!released.empty()) {
            press(menu, released);
        } else if (ui_.takeActivate()) {
            const std::string b = enterButton(menu);
            if (!b.empty()) {
                ui_.addClickSound();
                press(menu, b);
            }
        } else if (ui_.takeBack()) {
            const std::string b = escapeButton(menu);
            if (!b.empty()) {
                ui_.addClickSound();
                press(menu, b);
            }
        }
        break;
    }
    if (stack_.empty() && textInput_) {
        textInput_ = false;
        SDL_StopTextInput(SDL_GetRenderWindow(r_));
    }
}

std::vector<std::string> UilPageStack::wrapLines(const std::string& s, float w) const {
    return ui_.textLines(s, w);
}

}  // namespace d2k::platform
