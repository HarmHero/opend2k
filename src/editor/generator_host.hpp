#pragma once
// The generator socket (spec 6.13; the generator itself is built on branch generator-007, spec
// docs/superpowers/specs/2026-12-18-map-generator-design.md 6.13). The editor's side: one host object, polled once per
// frame, that turns the generator's option rows into generic Fields, shows its preview and report, and hands every
// result back as ONE Command (one undo step).
//
// Until src/mapgen lands, the host has no backend: available() is false and the Generate button is disabled with
// the reason shown. The generator plugs in by implementing GeneratorBackend (an adapter over mapgen::Generator,
// mapgen::optionRows, mapgen::scatter / stamp) and calling GeneratorHost::setBackend - no editor or chrome change.

#include "editor/document.hpp"
#include "editor/history.hpp"
#include "editor/ui_model.hpp"

#include <memory>
#include <string>
#include <vector>

namespace d2k::editor {

// What the generator offers the editor (its adapter implements this).
class GeneratorBackend {
public:
    virtual ~GeneratorBackend() = default;
    virtual std::vector<Field> fields() const = 0;  // optionRows() as generic fields, with the current values
    virtual void set(ItemId field, int value, const std::string& text) = 0;
    virtual void reroll(int layer) = 0;
    virtual bool poll() = 0;                       // true when the preview or the report changed
    virtual std::vector<std::string> report() const = 0;  // lines (translated by the backend's own table)
    virtual float progress() const = 0;
    virtual void cancel() = 0;
    // A whole new map for `current` (bake into a scratch document), done off the editor's thread; null until done.
    virtual void accept(const MapDocument& current) = 0;
    virtual void scatter(const MapDocument& current, int layer, CellRect r) = 0;
    virtual void stamp(const MapDocument& current, int landform, int x, int y, int size) = 0;
    virtual std::unique_ptr<MapDocument> takeDocument() = 0;
    virtual std::string mapCode() const = 0;
};

class GeneratorHost {
public:
    bool available() const { return backend_ != nullptr; }
    void setBackend(std::unique_ptr<GeneratorBackend> b) { backend_ = std::move(b); }
    std::vector<Field> fields() const { return backend_ ? backend_->fields() : std::vector<Field>{}; }
    void set(ItemId field, int value, const std::string& text) {
        if (backend_) backend_->set(field, value, text);
    }
    void reroll(int layer) {
        if (backend_) backend_->reroll(layer);
    }
    bool poll() { return backend_ && backend_->poll(); }
    std::vector<std::string> report() const { return backend_ ? backend_->report() : std::vector<std::string>{}; }
    float progress() const { return backend_ ? backend_->progress() : 0.f; }
    void cancel() {
        if (backend_) backend_->cancel();
    }
    void accept(const MapDocument& d) {
        if (backend_) backend_->accept(d), lastWhole_ = true;
    }
    void scatter(const MapDocument& d, int layer, CellRect r) {
        if (backend_) backend_->scatter(d, layer, r), lastWhole_ = false;
    }
    void stamp(const MapDocument& d, int landform, int x, int y, int size) {
        if (backend_) backend_->stamp(d, landform, x, y, size), lastWhole_ = false;
    }
    // The finished result as one command for the history (null until the work is done). The whole-map Accept writes
    // the recipe as [OpenD2K] MapCode= (a note for "make another like this"; a saved map is cells, never a recipe).
    std::unique_ptr<Command> takeResult(const MapDocument& current);

private:
    std::unique_ptr<GeneratorBackend> backend_;
    bool lastWhole_ = false;
};

}  // namespace d2k::editor
