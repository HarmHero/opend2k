#include "launcher/launcher_core.hpp"

#include <algorithm>
#include <cctype>
#include <sstream>

namespace d2k::launcher {

namespace {

std::string trim(std::string s) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.pop_back();
    std::size_t i = 0;
    while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i]))) ++i;
    return s.substr(i);
}

std::string lower(std::string s) {
    for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

}  // namespace

bool isSafeVersion(const std::string& v) {
    if (v.empty() || v.size() > 40 || v == "." || v == "..") return false;
    for (char c : v)
        if (!(std::isalnum(static_cast<unsigned char>(c)) || c == '.' || c == '-' || c == '+' || c == '_')) return false;
    return v[0] != '.';
}

InstallState parseState(const std::string& text) {
    InstallState s;
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line)) {
        const auto eq = line.find('=');
        if (eq == std::string::npos || line[0] == ';' || line[0] == '#') continue;
        const std::string k = trim(line.substr(0, eq)), v = trim(line.substr(eq + 1));
        if (!isSafeVersion(v)) continue;
        if (k == "current") s.current = v;
        else if (k == "previous") s.previous = v;
    }
    if (s.previous == s.current) s.previous.clear();
    return s;
}

std::string writeState(const InstallState& s) {
    return "; OpenD2K Launcher: the game build that Play starts (docs/launcher.md)\ncurrent=" + s.current + "\nprevious=" + s.previous + "\n";
}

std::string versionOfTag(const std::string& tag) {
    std::string v = trim(tag);
    if (!v.empty() && (v[0] == 'v' || v[0] == 'V')) v.erase(0, 1);
    return v;
}

ReleaseChoice chooseAssets(const formats::ReleaseInfo& r, const formats::PlatformId& p) {
    ReleaseChoice c;
    c.build = formats::selectReleaseAsset(r, p);
    for (std::size_t i = 0; i < r.assets.size(); ++i) {
        const std::string& n = r.assets[i].name;
        if (n == "artpack-manifest.json") c.artManifest = int(i);
        if (c.build < 0) continue;
        const std::string& b = r.assets[std::size_t(c.build)].name;
        if (n == b + ".files") c.fileList = int(i);
        if (n == b + ".sha256") c.checksum = int(i);
    }
    return c;
}

Action decide(const std::string& installed, const std::string& latest) {
    if (installed.empty()) return latest.empty() ? Action::None : Action::Install;
    if (latest.empty()) return Action::None;
    return formats::compareSemver(latest, installed) > 0 ? Action::Update : Action::None;
}

std::vector<std::string> prunable(const std::vector<std::string>& installed, const InstallState& s) {
    std::vector<std::string> out;
    for (const std::string& v : installed)
        if (v != s.current && v != s.previous && isSafeVersion(v)) out.push_back(v);
    std::sort(out.begin(), out.end());
    return out;
}

Command gameCommand(const std::string& dir, const std::string& os) {
    const char sep = os == "windows" ? '\\' : '/';
    std::string base = dir;
    if (!base.empty() && base.back() != '/' && base.back() != '\\') base += sep;
    Command c;
    if (os == "macos") {
        // LaunchServices starts the app (a Dock icon of its own, focus); -n: a new instance even if one runs.
        c.program = "/usr/bin/open";
        c.args = {"-n", base + "OpenD2K.app"};
        c.checkPath = base + "OpenD2K.app/Contents/MacOS/OpenD2K";
    } else if (os == "windows") {
        c.program = base + "OpenD2K.exe";
        c.checkPath = c.program;
    } else {
        c.program = base + "d2k";
        c.checkPath = c.program;
    }
    return c;
}

std::vector<std::string> notesLines(const std::string& md) {
    std::vector<std::string> out;
    std::istringstream in(md);
    std::string line;
    bool inComment = false, blank = true;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        // HTML comments (release templates) are dropped; a line that held only a comment is no paragraph break.
        const bool wasBlank = trim(line).empty();
        for (;;) {
            if (inComment) {
                const auto e = line.find("-->");
                if (e == std::string::npos) {
                    line.clear();
                    break;
                }
                line.erase(0, e + 3);
                inComment = false;
            }
            const auto b = line.find("<!--");
            if (b == std::string::npos) break;
            const auto e = line.find("-->", b + 4);
            if (e == std::string::npos) {
                line.erase(b);
                inComment = true;
                break;
            }
            line.erase(b, e + 3 - b);
        }
        std::string t = trim(line);
        if (t.empty()) {
            if (!wasBlank) continue;
            if (!blank) out.emplace_back();
            blank = true;
            continue;
        }
        while (!t.empty() && t[0] == '#') t.erase(0, 1);  // headings
        t = trim(t);
        if (t.rfind("- ", 0) == 0 || t.rfind("* ", 0) == 0) t = "\xE2\x80\xA2 " + trim(t.substr(2));  // bullet
        // [text](url) -> text; **x** / __x__ / `x` -> x.
        std::string o;
        for (std::size_t i = 0; i < t.size(); ++i) {
            if (t[i] == '[') {
                const auto close = t.find("](", i);
                const auto end = close == std::string::npos ? std::string::npos : t.find(')', close);
                if (end != std::string::npos) {
                    o += t.substr(i + 1, close - i - 1);
                    i = end;
                    continue;
                }
            }
            if ((t[i] == '*' && i + 1 < t.size() && t[i + 1] == '*') || (t[i] == '_' && i + 1 < t.size() && t[i + 1] == '_')) {
                ++i;
                continue;
            }
            if (t[i] == '`') continue;
            o += t[i];
        }
        out.push_back(o);
        blank = false;
    }
    while (!out.empty() && out.back().empty()) out.pop_back();
    return out;
}

std::string versionInName(const std::string& name) {
    std::string best;
    const std::string n = lower(name);
    for (std::size_t i = 0; i < n.size(); ++i) {
        if (!std::isdigit(static_cast<unsigned char>(n[i])) || (i > 0 && (std::isalnum(static_cast<unsigned char>(n[i - 1])) || n[i - 1] == '.')))
            continue;
        std::size_t j = i, dots = 0;
        while (j < n.size() && (std::isdigit(static_cast<unsigned char>(n[j])) || (n[j] == '.' && j + 1 < n.size() && std::isdigit(static_cast<unsigned char>(n[j + 1]))))) {
            if (n[j] == '.') ++dots;
            ++j;
        }
        if (dots >= 2) best = name.substr(i, j - i);
        i = j;
    }
    return best;
}

}  // namespace d2k::launcher
