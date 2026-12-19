#pragma once
// The OpenD2K Launcher's pure logic (docs/launcher.md): no SDL, no network, no window. Tested by game_test.
//
// The launcher keeps the game builds in its own folder ("root"):
//   <root>/state.ini              current=<version>, previous=<version>  (switched atomically: written beside, renamed)
//   <root>/versions/<version>/    one complete game build each (the release archive's top folder unpacked)
//   <root>/versions/.new-<v>/     a build being assembled (never started; removed when an update fails)
//   <root>/.download/             partial downloads (resumed) and staged changed files
// Settings, saves, art packs and game data are the game's own per-user folder (platform/user_data.hpp) and are
// never touched by switching builds.

#include "formats/release_info.hpp"

#include <string>
#include <vector>

namespace d2k::launcher {

struct InstallState {
    std::string current, previous;  // versions ("" = none)
};

// state.ini text <-> InstallState (unknown keys ignored, unsafe versions dropped).
InstallState parseState(const std::string& text);
std::string writeState(const InstallState& s);

// A version usable as a folder name: digits, letters, '.', '-', '+', '_', 1..40 chars, not "." / "..".
bool isSafeVersion(const std::string& v);

// The release's version from its tag ("v0.0.7" -> "0.0.7").
std::string versionOfTag(const std::string& tag);

// What the release offers this platform: the build archive, its per-file list ("<archive>.files"), its
// checksum file ("<archive>.sha256") and the art pack manifest ("artpack-manifest.json"); -1 = none.
struct ReleaseChoice {
    int build = -1, fileList = -1, checksum = -1, artManifest = -1;
};
ReleaseChoice chooseAssets(const formats::ReleaseInfo& r, const formats::PlatformId& p);

enum class Action { None, Install, Update };
// No build installed: Install; the latest is newer: Update; otherwise None.
Action decide(const std::string& installed, const std::string& latest);

// Which versions can be deleted: every folder except current and previous.
std::vector<std::string> prunable(const std::vector<std::string>& installed, const InstallState& s);

// How to start a build in `dir` on `os` ("macos" / "windows" / "linux"): the program and its arguments.
struct Command {
    std::string program;
    std::vector<std::string> args;  // without the program
    std::string checkPath;           // must exist for the build to be complete
};
Command gameCommand(const std::string& dir, const std::string& os);

// GitHub release notes (Markdown) as plain lines for the "What's new" box: headings, emphasis, links and
// list bullets simplified, HTML comments dropped, blank-line runs collapsed.
std::vector<std::string> notesLines(const std::string& markdown);

// `text` broken into lines no wider than `maxWidth` by `width(s)` (UTF-8; breaks at spaces, a word wider than
// the line is split by characters).
template <class WidthFn>
std::vector<std::string> wrapText(const std::string& text, float maxWidth, WidthFn width);

// The last "x.y.z" asset version in an archive name ("OpenD2K-0.0.7-macos-universal.zip" -> "0.0.7").
std::string versionInName(const std::string& name);

}  // namespace d2k::launcher

#include "launcher/launcher_wrap.inl"
