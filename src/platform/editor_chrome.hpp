#pragma once
#include "platform/editor_layout.hpp"
#include "platform/editor_plain_chrome.hpp"
#include "platform/ui.hpp"
#include "platform/ui_line.hpp"

#include <array>
#include <optional>

namespace d2k::platform {
class EditorView;

// Visual controls for EditorScreen. The editor owns the document, the tools
// and every modal decision. Only interaction state stays here between frames.
class EditorChrome {
public:
    explicit EditorChrome(Ui& ui);
    ~EditorChrome();
    editor::EditorLayout layout(const editor::EditorModel& model, int width, int height);
    bool handleEvent(const SDL_Event& event, const editor::EditorModel& model);
    void draw(const editor::EditorModel& model, EditorView& view, const SDL_FRect& camCells);
    std::vector<editor::EditorAction> takeActions() {
        if (plain_) return plain_->takeActions();
        std::vector<editor::EditorAction> result;
        result.swap(actions_);
        return result;
    }
    bool typing() const { return plain_ ? plain_->typing() : edit_.has_value(); }
    // (editorfix-007, plain panels: UI scale and the Copies tab; Astra's chrome sizes itself and shows the clips from
    // EditorModel::clips, so for it these only forward to the plain fallback.)
    void setScale(float s) { if (plain_) plain_->setScale(s); }
    void showCopies(bool on) { if (plain_) plain_->showCopies(on); }

private:
    using Box = SDL_FRect;
    using Action = editor::EditorAction;
    using Model = editor::EditorModel;
    using Field = editor::Field;
    using Dialog = editor::Dialog;
    using Id = editor::ItemId;

    struct Editing {
        Field field;
        bool dialog = false;
        bool selecting = false;
        Box box{};
        LineEdit line;
    };
    void beginEdit(const Field& f, bool dialog, const Box& box);
    void finishEdit(bool commit);
    void send(Action::Kind kind, Id id = 0, int value = 0, const std::string& text = {}, float x = 0, float y = 0);
    void header(const Model& m);
    void sidebar(const Model& m);
    void palette(const Model& m, EditorView& view);
    void mission(const Model& m, Box clip);  // the Mission tab (paletteTab 3)
    void issues(const Model& m);
    void footer(const Model& m);
    void overview(const Model& m, EditorView& view, const Box& cam);
    void dialog(const Model& m);
    void browser(const Dialog& d, Box content);
    bool browserSelected(const Dialog& d) const;
    static constexpr Id filterId = ~Id(0);
    std::string filter_;
    bool doubleClick_ = false;
    float fieldHeight(const Field& f, bool wide) const;
    float fieldsHeight(const std::vector<Field>& fields, bool wide) const;
    float fields(const std::vector<Field>& fields, Box area, bool wide);
    void paletteGroup(const editor::PaletteGroup& group, EditorView& view, Box area, float& y, bool paint);
    void tile(const editor::PaletteItem& item, EditorView& view, Box r, editor::PaletteGroup::Layout layout);
    void issueMark(Box r, editor::Issue::Severity severity);

    float px(float n) const;
    void label(Box r, const std::string& text, Colour ink, float size = 1, Align align = Align::Left, bool bold = false);
    bool item(Box r, const std::string& tip, bool enabled, bool active = false, bool primary = false, bool quiet = false);
    void section(Box r, const char* text, const std::string& detail = {});
    void arrow(Box r, int dir, Colour ink);
    void symbol(Box r, editor::Symbol sym, Colour ink, bool saveCopy = false);
    Ui& ui_;
    std::unique_ptr<EditorPlainChrome> plain_;
    editor_ui::Workspace space_{};
    std::vector<Action> actions_;
    std::optional<Editing> edit_;
    std::string hint_;
    std::array<float, 4> paletteScroll_{};
    float toolsScroll_ = 0, issuesScroll_ = 0, dialogScroll_ = 0, browserScroll_ = 0;
    int group_ = -1;
    int lastTab_ = -1;
    Id lastTool_ = 0;
    bool showIssues_ = false, dragOverview_ = false, overPressed_ = false, keyboard_ = false;
    bool first_ = true, behindModal_ = false;
    Dialog::Kind lastDialog_ = Dialog::None;
};
}  // namespace d2k::platform
