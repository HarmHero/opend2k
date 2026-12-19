#include "editor/mapgen_backend.hpp"

#include "formats/ini_doc.hpp"
#include "formats/mis_image.hpp"

#include <algorithm>
#include <chrono>
#include <random>

namespace d2k::editor {

namespace {
const char* const kStyles[] = {"Classic", "Open desert", "Broken land", "Highlands", "Spice rich"};
const char* const kLayoutLabels[] = {"Free", "Mirror left-right", "Mirror top-bottom", "Half turn", "Mirror both ways", "Quarter turn", "Eight-way"};
const char* const kKits[] = {"MCV + army", "Outpost", "Base", "Full base"};
}  // namespace

MapgenBackend::MapgenBackend(AttributesFn attributes, const SpecialTable* specials, int maxSide)
    : attributes_(std::move(attributes)), specials_(specials), maxSide_(std::clamp(maxSide, 32, 1024)) {
    recipe_.seed = std::uint32_t(std::random_device{}() & 0x7fffffff);
    restart();
}

MapgenBackend::~MapgenBackend() { stop(); }

void MapgenBackend::stop() {
    if (!job_.valid()) return;
    job_.wait();
    job_ = {};  // (not get(): a generator exception must not escape a destructor)
}

void MapgenBackend::finish() {
    if (job_.valid()) job_.wait();
    poll();
}

void MapgenBackend::setRecipe(const mapgen::Recipe& r) {
    recipe_ = r;
    restart();
}

std::vector<Field> MapgenBackend::fields() const {
    std::vector<Field> out;
    auto add = [&](Field::Kind k, ItemId id, const char* label, int v, int lo, int hi, std::vector<std::string> choices = {},
                   const char* help = "") {
        Field f;
        f.kind = k, f.id = id, f.label = label, f.value = v, f.lo = lo, f.hi = hi, f.choices = std::move(choices), f.help = help;
        out.push_back(std::move(f));
    };
    add(Field::Choice, kFieldStyle, "Style", style_, 0, mapgen::kStyleCount - 1, {std::begin(kStyles), std::end(kStyles)},
        "Sets the terrain and spice sliders to a ready mix.");
    add(Field::Int, kFieldWidth, "Width", recipe_.width, 32, maxSide_);
    add(Field::Int, kFieldHeight, "Height", recipe_.height, 32, maxSide_);
    const auto rows = mapgen::optionRows();
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const mapgen::OptionRow& r = rows[i];
        const std::string id = r.id;
        if (id == "size" || id == "start-area" || id == "props") continue;  // width / height above; nothing to set below 1024
        const ItemId fid = kFieldRowBase + ItemId(i);
        const int v = mapgen::optionValue(recipe_, id);
        switch (r.kind) {
        case mapgen::OptionKind::Slider:
        case mapgen::OptionKind::Number:
        case mapgen::OptionKind::Size: add(Field::Int, fid, r.label, v, r.min, r.max, {}, r.hint); break;
        case mapgen::OptionKind::Switch: add(Field::Toggle, fid, r.label, v, 0, 1, {}, r.hint); break;
        case mapgen::OptionKind::Choice: {
            std::vector<std::string> ch;
            if (id == "layout") ch.assign(std::begin(kLayoutLabels), std::end(kLayoutLabels));
            else if (id == "bases") ch.assign(std::begin(kKits), std::end(kKits));
            else
                for (const char* c : r.choices) ch.push_back(c);
            add(Field::Choice, fid, id == "bases" ? "Start kit" : r.label, v, 0, int(ch.size()) - 1, std::move(ch), r.hint);
            break;
        }
        case mapgen::OptionKind::Seed: {
            Field f;
            f.kind = Field::Seed, f.id = fid, f.label = r.label, f.value = v, f.text = std::to_string(v), f.help = r.hint;
            out.push_back(std::move(f));
            break;
        }
        }
    }
    Field code;
    code.kind = Field::Text, code.id = kFieldCode, code.label = "Map code", code.text = mapgen::mapCode(recipe_);
    code.help = "Type a map code to make the same map again.";
    out.push_back(std::move(code));
    if (!codeError_.empty()) {
        Field e;
        e.kind = Field::Info, e.label = "Map code", e.text = codeError_;
        out.push_back(std::move(e));
    }
    Field region;
    region.kind = Field::Info, region.id = kFieldRegion, region.label = "Fill only a selected part: not supported by the generator yet.";
    region.enabled = false;
    out.push_back(std::move(region));
    return out;
}

void MapgenBackend::set(ItemId field, int value, const std::string& text) {
    codeError_.clear();
    if (field == kFieldStyle) {
        style_ = std::clamp(value, 0, mapgen::kStyleCount - 1);
        const mapgen::Options st = mapgen::styleOptions(style_);
        mapgen::Options& o = recipe_.options;
        o.rock = st.rock, o.cliffs = st.cliffs, o.dunes = st.dunes, o.rough = st.rough, o.featureSize = st.featureSize;
        o.spice = st.spice, o.thickSpice = st.thickSpice, o.spiceFields = st.spiceFields, o.homeSpice = st.homeSpice, o.blooms = st.blooms;
    } else if (field == kFieldWidth) {
        recipe_.width = std::uint16_t(std::clamp(value, 32, maxSide_));
    } else if (field == kFieldHeight) {
        recipe_.height = std::uint16_t(std::clamp(value, 32, maxSide_));
    } else if (field == kFieldCode) {
        mapgen::Recipe r;
        std::string why;
        if (!mapgen::parseRecipe(text, r, &why)) {
            codeError_ = why.empty() ? std::string("not a map code") : why;
            return;
        }
        recipe_ = r;
    } else if (field >= kFieldRowBase && field < kFieldRowBase + mapgen::optionRows().size()) {
        const mapgen::OptionRow& r = mapgen::optionRows()[field - kFieldRowBase];
        int v = value;
        if (r.kind == mapgen::OptionKind::Seed && !text.empty()) v = int(std::strtoul(text.c_str(), nullptr, 10) & 0x7fffffff);
        mapgen::setOptionValue(recipe_, r.id, v);
    } else {
        return;
    }
    // Keep the recipe valid for its size (players per area, square maps for the quarter turn ...).
    const mapgen::Limits lim = mapgen::limitsFor(recipe_.width, recipe_.height, maxSide_);
    recipe_ = mapgen::nearestValid(recipe_, lim, nullptr);
    restart();
}

void MapgenBackend::reroll(int layer) {
    if (layer < 0) recipe_.seed = std::uint32_t(std::random_device{}() & 0x7fffffff);
    else if (layer < int(mapgen::Layer::kCount)) ++recipe_.reroll[std::size_t(layer)];
    restart();
}

void MapgenBackend::restart() {
    // A new preview for the current recipe; a run already going finishes in the background and is dropped (its recipe
    // no longer matches).
    preview_.reset();
    error_.clear();
    if (job_.valid() && jobRecipe_ == recipe_) return;
    if (job_.valid()) job_.wait();  // the generator has no cancel point; at most one run at a time
    jobRecipe_ = recipe_;
    const formats::TileAtr* atr = attributes_ ? attributes_(mapgen::tilesetFile(recipe_.tileset)) : nullptr;
    if (!atr) {
        error_ = std::string("The tileset ") + mapgen::tilesetFile(recipe_.tileset) + " is missing in the game data.";
        return;
    }
    const mapgen::Recipe r = recipe_;
    job_ = std::async(std::launch::async, [r, atr]() {
        const auto t0 = std::chrono::steady_clock::now();
        auto g = std::make_unique<mapgen::GeneratedMap>(mapgen::generate(r, *atr));
        g->report.micros = int(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - t0).count());
        return g;
    });
}

bool MapgenBackend::poll() {
    if (!job_.valid() || job_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return false;
    std::unique_ptr<mapgen::GeneratedMap> g = job_.get();
    if (!(jobRecipe_ == recipe_)) {
        restart();
        return false;
    }
    preview_ = std::move(g);
    ++previewSerial_;
    if (wantAccept_) {
        wantAccept_ = false;
        result_ = std::make_unique<MapDocument>(toDocument(*preview_));
    }
    return true;
}

std::vector<std::string> MapgenBackend::report() const {
    std::vector<std::string> out;
    if (!error_.empty()) return {error_};
    if (!preview_) return {"Making the preview..."};
    const mapgen::Report& r = preview_->report;
    auto pct = [](int pm) { return std::to_string(pm / 10) + "." + std::to_string(pm % 10) + " %"; };
    out.push_back(std::to_string(r.width) + " x " + std::to_string(r.height) + ", " + std::to_string(preview_->players) + " starts, " +
                  std::to_string(r.blooms) + " blooms, " + std::to_string(r.wormSpots) + " worm spots");
    out.push_back("buildable " + pct(r.buildablePct10) + ", spice " + pct(r.spicePct10) + ", dunes " + pct(r.dunePct10));
    out.push_back(r.oneLand ? "every start reaches every other" : "NOT every start reaches every other");
    out.push_back(r.worksInOriginal ? "also works in the original game" : "OpenD2K only");
    for (const std::string& p : r.problems) out.push_back("! " + p);
    out.push_back(mapgen::mapCode(preview_->recipe));
    return out;
}

float MapgenBackend::progress() const { return job_.valid() ? 0.5f : 0.f; }

void MapgenBackend::cancel() { wantAccept_ = false; }

void MapgenBackend::accept(const MapDocument& current) {
    (void)current;
    if (preview_ && preview_->recipe == recipe_) {
        result_ = std::make_unique<MapDocument>(toDocument(*preview_));
        return;
    }
    wantAccept_ = true;
    if (!job_.valid()) restart();
}

void MapgenBackend::scatter(const MapDocument&, int, CellRect) {}  // the generator has no region pass yet
void MapgenBackend::stamp(const MapDocument&, int, int, int, int) {}

std::unique_ptr<MapDocument> MapgenBackend::takeDocument() { return std::move(result_); }

std::string MapgenBackend::mapCode() const { return mapgen::mapCode(recipe_); }

MapDocument MapgenBackend::toDocument(const mapgen::GeneratedMap& g) const {
    ClassicFiles f;
    f.map = formats::writeMap(g.map);
    f.mis = formats::MisImage::blank(mapgen::tilesetFile(g.recipe.tileset), mapgen::tilesetAttributes(g.recipe.tileset)).bytes();
    formats::IniDoc ini(mapgen::sidecarIni(g));
    ini.set("OpenD2K", "Kind", "Skirmish");
    f.ini = ini.text();
    f.hasIni = true;
    MapDocument d = importClassic(f, *specials_);
    Provenance p;
    p.kind = Provenance::Generated;
    d.setProvenance(p);
    return d;
}

}  // namespace d2k::editor
