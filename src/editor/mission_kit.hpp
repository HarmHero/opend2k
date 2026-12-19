#pragma once
// Mission flags can be exchanged for ordinary, side-owned map objects.
// The dry run is also the hover preview. It never advances the live game.
#include "editor/document.hpp"
#include <vector>

namespace d2k::editor {
struct EditorServices;
class History;

struct MissionKitPlan {
    std::uint32_t flag = 0;
    std::vector<MapObject> objects;
    const char* error = "";  // English key. An empty plan with no error means the pointer is off a flag.
    int buildings = 0;
    bool valid() const { return flag && !objects.empty() && !*error; }
};

MissionKitPlan planMissionKit(const MapDocument& doc, const EditorServices& svc, int x, int y, int side, int level, int army);
void applyMissionKit(MapDocument& doc, History& history, const MissionKitPlan& plan);
}  // namespace d2k::editor
