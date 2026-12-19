#pragma once
// User maps on disk (spec 6.9; owner 2026-12-18: one folder per map under the user data folder, ASCII names):
//
//   <userMapsDir>/<STEM>/data/Missions/<STEM>.MAP        both sides <= 128 (larger maps: <STEM>.d2kmap, E5)
//   <userMapsDir>/<STEM>/data/Missions/_<STEM>.MIS
//   <userMapsDir>/<STEM>/data/Missions/<STEM>.ini        texts and metadata ([Basic], [OpenD2K])
//   <userMapsDir>/<STEM>/data/Missions/<STEM>.<lang>.ini UTF-8 translations
//   <userMapsDir>/<STEM>/editor/                         never sent, never read by the game (the previous save)
//   <userMapsDir>/.test/<STEM>/...                       the Test slot (overwritten by every Test)
//   <userMapsDir>/.recovery/                             crash recovery snapshots
//
// A package is laid out like a game folder, so the game loader reads it through GameStart::contentOverlay.
// THE WRITE GATE: every file the editor writes goes through WriteGate, which refuses any path outside the user maps
// folder, any original game file name, and any file it did not create (no code path saves to a foreign source).

#include "editor/codec.hpp"

#include <functional>
#include <string>
#include <vector>

namespace d2k::editor {

constexpr int kMaxStem = 24;

// "My Map: Dune!" -> "MY_MAP_DUNE"; A-Z 0-9 _ -, at most 24; never empty ("MAP").
std::string stemFromTitle(const std::string& title);
// A stem not taken: `taken` says whether a stem is in use (user packages, built-in missions, the data folder) and
// original game names are always taken. Adds _2, _3 ... when needed.
std::string uniqueStem(const std::string& wanted, const std::function<bool(const std::string&)>& taken);
bool validStem(const std::string& stem);

class WriteGate {
public:
    explicit WriteGate(std::string root) : root_(std::move(root)) {}
    const std::string& root() const { return root_; }
    bool enabled() const { return !root_.empty(); }
    // True when `path` (absolute or relative) lies inside the root after normalising (no "..", no symlink escape).
    bool allowed(const std::string& path) const;
    // Writes `bytes` to <root>/<rel>, creating folders; reads it back and compares. False + `err` on any refusal.
    bool write(const std::string& rel, const std::vector<std::uint8_t>& bytes, std::string& err) const;
    bool removeTree(const std::string& rel, std::string& err) const;  // only inside the root, never the root itself
    std::string pathOf(const std::string& rel) const;

private:
    std::string root_;
};

struct PackageInfo {
    std::string stem, dir;  // dir = the package folder (the overlay)
    std::string name, author, description;
    std::string mapFile;    // the .MAP path
    int width = 0, height = 0, players = 0, starts = 0;
    bool mission = false, playable = false;
    std::string tileset;
};

// The packages in `root` (sorted by stem; .test / .recovery / .part folders skipped). Reads the .ini and the map header.
std::vector<PackageInfo> listPackages(const std::string& root);
// The files of a package for importClassic (throws when the map is missing or damaged).
ClassicFiles readPackage(const std::string& packageDir, const std::string& stem);
std::string packageMissionsDir(const std::string& packageDir);

// Saves `files` as package `stem` under `gate.root()/<sub>` (sub "" = a user package, ".test" = the Test slot): the
// complete package is written into "<stem>.part", read back and parsed, then swapped in; the previous version moves
// to <stem>/editor/backup. A leftover .part is removed first. False + err on any failure (the old package intact).
bool savePackage(const WriteGate& gate, const std::string& sub, const std::string& stem, const ClassicFiles& files, std::string& err);
// Export for sharing (owner 2026-12-19, "Share..."): copies the package's game files (data/Missions/<STEM>.*, _<STEM>.MIS)
// into <destDir>/<STEM>/data/Missions/ (a new folder: <STEM>_2 ... when taken; nothing is overwritten), laid out like a
// game folder so it can be put into a user maps folder or a game's Missions folder. Only a user package is exported and
// no original game file name is ever written. `outDir` = the folder made. False + err on any failure.
bool exportPackage(const std::string& packageDir, const std::string& stem, const std::string& destDir, std::string& outDir, std::string& err);
// Leftover "<stem>.part" folders and half-swapped packages from a killed save: put right (at the editor's start).
void repairPackages(const WriteGate& gate);

}  // namespace d2k::editor
