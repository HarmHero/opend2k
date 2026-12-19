#pragma once
// Undo / redo (spec 6.6). Everything that changes a document is a Command; a stroke (pointer Down to Up) is one
// step. Budget: 64 MB and at least 100 steps; the oldest steps go first. The history is not saved and survives Save
// and Test; "modified" = not at the saved mark.

#include "editor/document.hpp"

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

namespace d2k::editor {

class Command {
public:
    virtual ~Command() = default;
    virtual void apply(MapDocument&) = 0;
    virtual void revert(MapDocument&) = 0;
    virtual const char* label() const = 0;  // English key ("Paint", "Spice", ...)
    virtual std::size_t bytes() const = 0;
    virtual CellRect touched() const = 0;
};

// Cells and objects, before and after. Most commands are this one: strokes, object edits, paste, fill, eraser,
// a generator result.
class EditCommand final : public Command {
public:
    struct CellChange {
        std::uint32_t index;
        CellData before, after;
    };
    explicit EditCommand(const char* label) : label_(label) {}
    // Recording while the change is made (the document is changed at once; apply() is then a redo).
    void setCell(MapDocument& d, int x, int y, CellData c);
    void addObject(MapDocument& d, MapObject o);       // o.id 0 = a new id
    void removeObject(MapDocument& d, std::uint32_t id);
    void changeObject(MapDocument& d, const MapObject& o);  // same id, new content / place
    bool emptyChange() const;

    void apply(MapDocument& d) override;
    void revert(MapDocument& d) override;
    const char* label() const override { return label_; }
    std::size_t bytes() const override;
    CellRect touched() const override { return touched_; }
    const std::vector<CellChange>& cellChanges() const { return cells_; }

private:
    void mark(int x, int y);
    const char* label_;
    std::vector<CellChange> cells_;
    std::vector<std::uint32_t> cellSlot_;  // index -> position in cells_ + 1 (lazy, for merging in a stroke)
    std::vector<MapObject> objBefore_, objAfter_;  // removed or changed originals / added or changed results
    CellRect touched_;
    int width_ = 0;
};

// The mission image, the .ini texts, the kind: swapped whole (they are small).
class MetaCommand final : public Command {
public:
    MetaCommand(const char* label, DocumentMeta before, DocumentMeta after)
        : label_(label), before_(std::move(before)), after_(std::move(after)) {}
    void apply(MapDocument& d) override;
    void revert(MapDocument& d) override;
    const char* label() const override { return label_; }
    std::size_t bytes() const override;
    CellRect touched() const override { return {}; }

private:
    static void put(MapDocument& d, const DocumentMeta& m);
    const char* label_;
    DocumentMeta before_, after_;
};

// A whole-document replacement (a generator Accept on a new map, Resize later): before and after documents.
class ReplaceCommand final : public Command {
public:
    ReplaceCommand(const char* label, MapDocument before, MapDocument after)
        : label_(label), before_(std::move(before)), after_(std::move(after)) {}
    void apply(MapDocument& d) override;
    void revert(MapDocument& d) override;
    const char* label() const override { return label_; }
    std::size_t bytes() const override;
    CellRect touched() const override { return {0, 0, after_.width(), after_.height()}; }

private:
    const char* label_;
    MapDocument before_, after_;
};

class History {
public:
    static constexpr std::size_t kBudget = 64u << 20;
    static constexpr std::size_t kMinSteps = 100;

    // Runs a command that has NOT been applied yet and records it.
    void run(MapDocument& d, std::unique_ptr<Command> c);
    // Records a command that is already applied (an EditCommand recorded while the change was made).
    void push(std::unique_ptr<Command> c);
    // A stroke: one EditCommand that the tool fills while the pointer moves.
    EditCommand& beginStroke(const char* label);
    bool inStroke() const { return stroke_ != nullptr; }
    EditCommand* stroke() { return stroke_.get(); }
    void endStroke();                 // pushes it (nothing when empty)
    void cancelStroke(MapDocument& d);  // reverts what the stroke did

    bool undo(MapDocument& d);
    bool redo(MapDocument& d);
    bool canUndo() const { return at_ > 0; }
    bool canRedo() const { return at_ < steps_.size(); }
    const char* undoLabel() const { return canUndo() ? steps_[at_ - 1]->label() : ""; }
    const char* redoLabel() const { return canRedo() ? steps_[at_]->label() : ""; }
    void markSaved() { saved_ = long(at_); }
    bool modified() const { return saved_ != long(at_); }
    std::size_t size() const { return steps_.size(); }
    std::size_t bytes() const { return bytes_; }
    void clear() {
        steps_.clear();
        at_ = 0;
        bytes_ = 0;
        saved_ = 0;
        stroke_.reset();
    }
    // The rectangle the last undo / redo touched (the view refreshes it).
    CellRect lastTouched() const { return lastTouched_; }

private:
    void trim();
    std::vector<std::unique_ptr<Command>> steps_;
    std::size_t at_ = 0, bytes_ = 0;
    long saved_ = 0;  // -1: the saved state was dropped from the history
    std::unique_ptr<EditCommand> stroke_;
    CellRect lastTouched_;
};

}  // namespace d2k::editor
