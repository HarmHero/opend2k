#pragma once
// The map generator behind the editor's GeneratorHost socket (spec 6.13; docs/map-generator.md): the generator's
// option rows as generic Fields (plus Style, Width / Height and the map code), a preview made in the background each
// time an option changes (the finished preview is also what Generate takes, so a ready preview applies at once), and
// the result as a document (the .MAP grid + a blank .MIS of the recipe's tileset + the generator's [OpenD2K] keys).
// Pure C++ (std::async for the background run; the generator itself uses no threads).

#include "editor/codec.hpp"
#include "editor/generator_host.hpp"
#include "formats/tileatr.hpp"
#include "mapgen/mapgen.hpp"

#include <functional>
#include <future>
#include <memory>
#include <string>
#include <vector>

namespace d2k::editor {

class MapgenBackend final : public GeneratorBackend {
public:
    // `attributes(tilesetFile)` gives the player's TILEATRn.BIN for "BLOXBGBS" ... (null when missing); `specials` the
    // special-value table for the import. `maxSide` = the largest map this build saves.
    using AttributesFn = std::function<const formats::TileAtr*(const std::string& tilesetFile)>;
    MapgenBackend(AttributesFn attributes, const SpecialTable* specials, int maxSide);
    ~MapgenBackend() override;

    // Field ids (2000 + the option row's index for the generator's own rows).
    static constexpr ItemId kFieldStyle = 1990, kFieldWidth = 1991, kFieldHeight = 1992, kFieldCode = 1993, kFieldRegion = 1994,
                            kFieldRowBase = 2000;

    std::vector<Field> fields() const override;
    void set(ItemId field, int value, const std::string& text) override;
    void reroll(int layer) override;  // -1: a new seed; else Layer index
    bool poll() override;
    std::vector<std::string> report() const override;
    float progress() const override;
    void cancel() override;
    void accept(const MapDocument& current) override;
    void scatter(const MapDocument& current, int layer, CellRect r) override;
    void stamp(const MapDocument& current, int landform, int x, int y, int size) override;
    std::unique_ptr<MapDocument> takeDocument() override;
    std::string mapCode() const override;

    const mapgen::Recipe& recipe() const { return recipe_; }
    void setRecipe(const mapgen::Recipe& r);
    // The finished preview (null while it runs): the picture for the dialog is made from it by the platform.
    const mapgen::GeneratedMap* preview() const { return preview_.get(); }
    std::uint32_t previewSerial() const { return previewSerial_; }
    // Waits for the background run (tests, headless runs).
    void finish();
    // Waits for a running generation and drops it, starting none: an owner calls it before the attribute tables the
    // job reads (AttributesFn) go away - the backend itself lives in EditorCore, which may outlive them.
    void stop();

private:
    void restart();
    MapDocument toDocument(const mapgen::GeneratedMap& g) const;
    AttributesFn attributes_;
    const SpecialTable* specials_;
    int maxSide_;
    mapgen::Recipe recipe_;
    int style_ = 0;
    std::string codeError_;
    std::future<std::unique_ptr<mapgen::GeneratedMap>> job_;
    mapgen::Recipe jobRecipe_;
    std::unique_ptr<mapgen::GeneratedMap> preview_;
    std::uint32_t previewSerial_ = 0;
    bool wantAccept_ = false;
    std::unique_ptr<MapDocument> result_;
    std::string error_;
};

}  // namespace d2k::editor
