#pragma once
// Decoration props (docs/decoration-props.md): where a prop's art lives. Every art pack may hold
// models/props/<id>.glb (the 3D model, Graphics: 3D) and models/props/<id>.png (the top-down sprite rendered
// from it, Enhanced 2D; its size: 64 px per cell of the prop's footprint). Search order: D2K_PROPS_DIR (a folder
// of <id>.glb / <id>.png), the chosen 3D model pack, then every installed pack's models/props (packs whose name
// holds "placeholder" last: test props, never shipped).

#include <string>
#include <vector>

namespace d2k::render::decor {

// The folders searched for props (deterministic order). firstPack: a pack root (…/artpacks/NAME) searched first.
std::vector<std::string> propDirs(const std::string& firstPack = {});
// The prop's model / sprite file, "" when no pack has it.
std::string propModelPath(const std::string& id, const std::string& firstPack = {});
std::string propSpritePath(const std::string& id, const std::string& firstPack = {});

}  // namespace d2k::render::decor
