#include "editor/generator_host.hpp"

namespace d2k::editor {

std::unique_ptr<Command> GeneratorHost::takeResult(const MapDocument& current) {
    if (!backend_) return nullptr;
    std::unique_ptr<MapDocument> doc = backend_->takeDocument();
    if (!doc) return nullptr;
    if (lastWhole_) {
        formats::IniDoc ini = doc->ini();
        if (const std::string code = backend_->mapCode(); !code.empty()) ini.set("OpenD2K", "MapCode", code);
        MapDocument::Writer{*doc}.setIni(ini, true);
    }
    return std::make_unique<ReplaceCommand>(lastWhole_ ? "Generate map" : "Re-roll", current, std::move(*doc));
}

}  // namespace d2k::editor
