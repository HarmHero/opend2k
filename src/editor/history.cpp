#include "editor/history.hpp"

#include <algorithm>

namespace d2k::editor {

// ---- EditCommand --------------------------------------------------------------------------------------------

void EditCommand::mark(int x, int y) { touched_ = touched_.unite({x, y, 1, 1}); }

void EditCommand::setCell(MapDocument& d, int x, int y, CellData c) {
    if (!d.inside(x, y)) return;
    const CellData before = d.cell(x, y);
    width_ = d.width();
    const std::uint32_t index = std::uint32_t(y) * std::uint32_t(d.width()) + std::uint32_t(x);
    if (cellSlot_.size() != std::size_t(d.width()) * std::size_t(d.height())) cellSlot_.assign(std::size_t(d.width()) * std::size_t(d.height()), 0);
    if (const std::uint32_t slot = cellSlot_[index]) {
        cells_[slot - 1].after = c;
    } else {
        if (before == c) return;
        cells_.push_back({index, before, c});
        cellSlot_[index] = std::uint32_t(cells_.size());
    }
    MapDocument::Writer{d}.setCell(x, y, c);
    mark(x, y);
}

void EditCommand::addObject(MapDocument& d, MapObject o) {
    MapDocument::Writer w{d};
    if (o.id == 0) o.id = w.newId();
    w.insert(o);
    objAfter_.push_back(o);
    mark(o.x, o.y);
}

void EditCommand::removeObject(MapDocument& d, std::uint32_t id) {
    const MapObject* o = d.object(id);
    if (!o) return;
    const MapObject copy = *o;
    // Added in this command: forget it instead of recording a removal.
    auto added = std::find_if(objAfter_.begin(), objAfter_.end(), [&](const MapObject& a) { return a.id == id; });
    const bool wasBefore = std::any_of(objBefore_.begin(), objBefore_.end(), [&](const MapObject& b) { return b.id == id; });
    if (added != objAfter_.end()) objAfter_.erase(added);
    if (!wasBefore && added == objAfter_.end()) objBefore_.push_back(copy);
    MapDocument::Writer{d}.erase(id);
    mark(copy.x, copy.y);
}

void EditCommand::changeObject(MapDocument& d, const MapObject& o) {
    const MapObject* cur = d.object(o.id);
    if (!cur) return;
    const MapObject copy = *cur;
    auto added = std::find_if(objAfter_.begin(), objAfter_.end(), [&](const MapObject& a) { return a.id == o.id; });
    const bool wasBefore = std::any_of(objBefore_.begin(), objBefore_.end(), [&](const MapObject& b) { return b.id == o.id; });
    if (!wasBefore && added == objAfter_.end()) objBefore_.push_back(copy);
    if (added != objAfter_.end()) *added = o;
    else objAfter_.push_back(o);
    MapDocument::Writer w{d};
    w.erase(o.id);
    w.insert(o);
    mark(copy.x, copy.y);
    mark(o.x, o.y);
}

bool EditCommand::emptyChange() const {
    if (!objBefore_.empty() || !objAfter_.empty()) return false;
    return std::all_of(cells_.begin(), cells_.end(), [](const CellChange& c) { return c.before == c.after; });
}

void EditCommand::apply(MapDocument& d) {
    MapDocument::Writer w{d};
    for (const CellChange& c : cells_) w.setCell(int(c.index % std::uint32_t(d.width())), int(c.index / std::uint32_t(d.width())), c.after);
    for (const MapObject& o : objBefore_) w.erase(o.id);
    for (const MapObject& o : objAfter_) w.insert(o);
}

void EditCommand::revert(MapDocument& d) {
    MapDocument::Writer w{d};
    for (auto it = cells_.rbegin(); it != cells_.rend(); ++it)
        w.setCell(int(it->index % std::uint32_t(d.width())), int(it->index / std::uint32_t(d.width())), it->before);
    for (const MapObject& o : objAfter_) w.erase(o.id);
    for (const MapObject& o : objBefore_) w.insert(o);
}

std::size_t EditCommand::bytes() const {
    return sizeof(*this) + cells_.size() * sizeof(CellChange) + (objBefore_.size() + objAfter_.size()) * sizeof(MapObject);
}

// ---- MetaCommand / ReplaceCommand ---------------------------------------------------------------------------

void MetaCommand::put(MapDocument& d, const DocumentMeta& m) {
    MapDocument::Writer w{d};
    w.setKind(m.kind);
    w.setMission(m.mis);
    w.setIni(m.ini, m.hadIni);
    for (int l = 0; l < kTextLanguages; ++l) w.setOverlay(l, m.overlays[std::size_t(l)]);
}
void MetaCommand::apply(MapDocument& d) { put(d, after_); }
void MetaCommand::revert(MapDocument& d) { put(d, before_); }
std::size_t MetaCommand::bytes() const {
    auto sz = [](const DocumentMeta& m) {
        std::size_t n = m.mis.bytes().size() + m.ini.text().size();
        for (const auto& o : m.overlays) n += o.text().size();
        return n;
    };
    return sizeof(*this) + sz(before_) + sz(after_);
}

void ReplaceCommand::apply(MapDocument& d) {
    const Provenance p = d.provenance();
    const std::uint32_t rev = d.revision();
    d = after_;
    d.setProvenance(p);
    MapDocument::Writer w{d};
    while (d.revision() <= rev) w.touch();
    w.touchTerrain();
    w.touchObjects();
}
void ReplaceCommand::revert(MapDocument& d) {
    const Provenance p = d.provenance();
    const std::uint32_t rev = d.revision();
    d = before_;
    d.setProvenance(p);
    MapDocument::Writer w{d};
    while (d.revision() <= rev) w.touch();
    w.touchTerrain();
    w.touchObjects();
}
std::size_t ReplaceCommand::bytes() const {
    auto sz = [](const MapDocument& m) { return m.cells().size() * sizeof(CellData) + m.objects().size() * sizeof(MapObject) + m.mission().bytes().size(); };
    return sizeof(*this) + sz(before_) + sz(after_);
}

// ---- History ------------------------------------------------------------------------------------------------

void History::run(MapDocument& d, std::unique_ptr<Command> c) {
    c->apply(d);
    push(std::move(c));
}

void History::push(std::unique_ptr<Command> c) {
    if (saved_ > long(at_)) saved_ = -1;  // the saved state was in the redo part, now gone
    for (std::size_t i = at_; i < steps_.size(); ++i) bytes_ -= steps_[i]->bytes();
    steps_.resize(at_);
    bytes_ += c->bytes();
    lastTouched_ = c->touched();
    steps_.push_back(std::move(c));
    at_ = steps_.size();
    trim();
}

void History::trim() {
    while (steps_.size() > kMinSteps && bytes_ > kBudget) {
        bytes_ -= steps_.front()->bytes();
        steps_.erase(steps_.begin());
        --at_;
        saved_ = saved_ > 0 ? saved_ - 1 : -1;
    }
}

EditCommand& History::beginStroke(const char* label) {
    stroke_ = std::make_unique<EditCommand>(label);
    return *stroke_;
}

void History::endStroke() {
    if (!stroke_) return;
    std::unique_ptr<EditCommand> s = std::move(stroke_);
    if (!s->emptyChange()) push(std::move(s));
}

void History::cancelStroke(MapDocument& d) {
    if (!stroke_) return;
    stroke_->revert(d);
    lastTouched_ = stroke_->touched();
    stroke_.reset();
}

bool History::undo(MapDocument& d) {
    if (stroke_) endStroke();
    if (!canUndo()) return false;
    --at_;
    steps_[at_]->revert(d);
    lastTouched_ = steps_[at_]->touched();
    return true;
}

bool History::redo(MapDocument& d) {
    if (!canRedo()) return false;
    steps_[at_]->apply(d);
    lastTouched_ = steps_[at_]->touched();
    ++at_;
    return true;
}

}  // namespace d2k::editor
