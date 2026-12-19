#pragma once
// The map editor's plain chrome (spec 6.16): the core's own panels drawn with the immediate-mode Ui toolkit, no
// styling, behind the same interface Astra's EditorChrome implements. It is what the core is developed and tested
// with, and the fallback if the real chrome is late (owner 2026-12-18, answer 7: ship it then).

#include "editor/ui_model.hpp"

#include <SDL3/SDL.h>

#include <string>
#include <vector>

namespace d2k::platform {

class Ui;
class EditorView;

class EditorPlainChrome {
public:
    explicit EditorPlainChrome(Ui& ui) : ui_(ui) {}
    // The size of the panels and their text (1 = the design size at 1.5 x UI scale; the screen passes the UI scale
    // setting times the display density, so the text follows the rest of the Enhanced UI on 1x and Retina screens).
    void setScale(float s) { scale_ = s; }
    editor::EditorLayout layout(const editor::EditorModel& m, int outputW, int outputH);
    // True: the event is the chrome's (over a panel, or typing into a field).
    bool handleEvent(const SDL_Event& e, const editor::EditorModel& m);
    void draw(const editor::EditorModel& m, EditorView& view, const SDL_FRect& camCells);
    std::vector<editor::EditorAction> takeActions() {
        std::vector<editor::EditorAction> a;
        a.swap(actions_);
        return a;
    }
    bool typing() const { return editing_ != 0; }
    void showCopies(bool on) { copiesTab_ = on; }

private:
    void fields(const std::vector<editor::Field>& fs, float x, float& y, float w, bool dialog);
    void palette(const editor::EditorModel& m, EditorView& view, const SDL_FRect& r);
    void copies(const editor::EditorModel& m, EditorView& view, float x, float& y, float w);
    float sm() const;  // the small text (status, notes): never below the body text of a 1x screen
    void issues(const editor::EditorModel& m, const SDL_FRect& r);
    void mission(const editor::EditorModel& m, float x, float& y, float w);
    void dialog(const editor::EditorModel& m, EditorView& view);
    void push(editor::EditorAction a) { actions_.push_back(std::move(a)); }
    Ui& ui_;
    editor::EditorLayout layout_;
    std::vector<editor::EditorAction> actions_;
    int w_ = 0, h_ = 0;
    float s_ = 1, scale_ = 1;
    bool copiesTab_ = false;
    editor::Dialog::Kind lastDialog_ = editor::Dialog::None;  // the palette's fourth tab (the chrome's own state)
    float dialogContentH_ = 0, paletteContentH_ = 0, issuesContentH_ = 0;
    editor::ItemId editing_ = 0;  // the text field being typed into
    std::string editText_;
    bool editDialog_ = false;
    float paletteScroll_ = 0, issuesScroll_ = 0, propsScroll_ = 0, dialogScroll_ = 0, scriptScroll_ = 0;
};

}  // namespace d2k::platform
