#include "editor/package.hpp"

#include "formats/content_manifest.hpp"
#include "formats/io.hpp"
#include "formats/map.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

namespace d2k::editor {

namespace {
bool writeRaw(const fs::path& p, const std::vector<std::uint8_t>& bytes) {
    std::error_code ec;
    fs::create_directories(p.parent_path(), ec);
    {
        std::ofstream f(p, std::ios::binary | std::ios::trunc);
        if (!f) return false;
        f.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
        if (!f) return false;
    }
    std::ifstream f(p, std::ios::binary);
    std::vector<std::uint8_t> back((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    return back == bytes;
}
std::vector<std::uint8_t> bytesOf(const std::string& s) { return {s.begin(), s.end()}; }
}  // namespace

std::string stemFromTitle(const std::string& title) {
    std::string out;
    bool sep = false;
    for (unsigned char c : title) {
        if (std::isalnum(c) && c < 128) {
            if (sep && !out.empty()) out.push_back('_');
            sep = false;
            out.push_back(char(std::toupper(c)));
        } else if (c == '-' && c < 128) {
            if (!out.empty()) out.push_back('-');
            sep = false;
        } else {
            sep = true;
        }
        if (out.size() >= std::size_t(kMaxStem)) break;
    }
    while (!out.empty() && (out.back() == '_' || out.back() == '-')) out.pop_back();
    if (out.empty()) out = "MAP";
    return out.substr(0, std::size_t(kMaxStem));
}

bool validStem(const std::string& stem) {
    if (stem.empty() || stem.size() > std::size_t(kMaxStem)) return false;
    for (unsigned char c : stem)
        if (!(std::isupper(c) || std::isdigit(c) || c == '_' || c == '-')) return false;
    return !formats::isOriginalGameFileName(stem + ".MAP");
}

std::string uniqueStem(const std::string& wanted, const std::function<bool(const std::string&)>& taken) {
    std::string base = stemFromTitle(wanted);
    auto free = [&](const std::string& s) { return validStem(s) && !(taken && taken(s)); };
    if (free(base)) return base;
    for (int n = 2; n < 10000; ++n) {
        const std::string suffix = "_" + std::to_string(n);
        const std::string s = base.substr(0, std::size_t(kMaxStem) - suffix.size()) + suffix;
        if (free(s)) return s;
    }
    return "MAP_" + std::to_string(std::rand());
}

std::string WriteGate::pathOf(const std::string& rel) const { return (fs::path(root_) / rel).string(); }

bool WriteGate::allowed(const std::string& path) const {
    if (root_.empty() || path.empty()) return false;
    std::error_code ec;
    const fs::path root = fs::weakly_canonical(fs::absolute(root_, ec), ec);
    const fs::path p = fs::weakly_canonical(fs::absolute(path, ec), ec);
    if (ec) return false;
    auto r = root.begin(), q = p.begin();
    for (; r != root.end(); ++r, ++q) {
        if (q == p.end()) return false;
        if (r->empty()) continue;  // a trailing separator
        if (*r != *q) return false;
    }
    if (q == p.end()) return false;  // the root itself
    // An original game file name is never written, wherever it would go.
    return !formats::isOriginalGameFileName(p.filename().string());
}

bool WriteGate::write(const std::string& rel, const std::vector<std::uint8_t>& bytes, std::string& err) const {
    const std::string p = pathOf(rel);
    if (!allowed(p)) {
        err = "refused to write outside the user maps folder: " + rel;
        return false;
    }
    if (!writeRaw(p, bytes)) {
        err = "could not write " + p;
        return false;
    }
    return true;
}

bool WriteGate::removeTree(const std::string& rel, std::string& err) const {
    const std::string p = pathOf(rel);
    if (rel.empty() || !allowed(p)) {
        err = "refused to remove " + rel;
        return false;
    }
    std::error_code ec;
    fs::remove_all(p, ec);
    if (ec) err = ec.message();
    return !ec;
}

std::string packageMissionsDir(const std::string& packageDir) { return (fs::path(packageDir) / "data" / "Missions").string(); }

ClassicFiles readPackage(const std::string& packageDir, const std::string& stem) {
    const std::string dir = packageMissionsDir(packageDir);
    ClassicFiles f;
    const std::string map = formats::findFileNoCase(dir, stem + ".MAP");
    if (map.empty()) throw std::runtime_error("map " + stem + ".MAP not found in " + dir);
    f.map = formats::readFile(map);
    if (const std::string mis = formats::findFileNoCase(dir, "_" + stem + ".MIS"); !mis.empty()) f.mis = formats::readFile(mis);
    if (const std::string ini = formats::findFileNoCase(dir, stem + ".ini"); !ini.empty()) {
        const auto b = formats::readFile(ini);
        f.ini.assign(b.begin(), b.end());
        f.hasIni = true;
    }
    for (int l = 1; l < kTextLanguages; ++l)
        if (const std::string p = formats::findFileNoCase(dir, stem + "." + kLanguageSuffix[std::size_t(l)] + ".ini"); !p.empty()) {
            const auto b = formats::readFile(p);
            f.overlays[std::size_t(l)].assign(b.begin(), b.end());
        }
    return f;
}

std::vector<PackageInfo> listPackages(const std::string& root) {
    std::vector<PackageInfo> out;
    std::error_code ec;
    if (root.empty() || !fs::is_directory(root, ec)) return out;
    for (const auto& e : fs::directory_iterator(root, ec)) {
        if (!e.is_directory(ec)) continue;
        const std::string stem = e.path().filename().string();
        if (stem.empty() || stem[0] == '.' || stem.find(".part") != std::string::npos) continue;
        PackageInfo p;
        p.stem = stem;
        p.dir = e.path().string();
        const std::string dir = packageMissionsDir(p.dir);
        p.mapFile = formats::findFileNoCase(dir, stem + ".MAP");
        if (p.mapFile.empty()) continue;
        try {
            const auto head = formats::readFile(p.mapFile);
            if (head.size() >= 4) {
                p.width = head[0] | head[1] << 8;
                p.height = head[2] | head[3] << 8;
                const std::size_t cells = std::size_t(p.width) * std::size_t(p.height);
                for (std::size_t i = 0; i < cells && 4 + i * 4 + 3 < head.size(); ++i)
                    p.starts += (head[4 + i * 4 + 2] | head[4 + i * 4 + 3] << 8) == 23;
            }
        } catch (...) {
            continue;
        }
        if (const std::string ini = formats::findFileNoCase(dir, stem + ".ini"); !ini.empty()) {
            const auto b = formats::readFile(ini);
            const formats::IniDoc d(std::string(b.begin(), b.end()));
            p.name = d.get("Basic", "Name");
            p.author = d.get("Basic", "Author");
            p.description = d.get("OpenD2K", "Description");
            p.mission = d.get("OpenD2K", "Kind") == "Mission";
            p.playable = d.get("OpenD2K", "Playable", "No") == "Yes";
            p.players = std::atoi(d.get("OpenD2K", "Players", "0").c_str());
        }
        if (const std::string mis = formats::findFileNoCase(dir, "_" + stem + ".MIS"); !mis.empty()) {
            try {
                p.tileset = formats::MisImage(formats::readFile(mis)).tileset();
            } catch (...) {
            }
        }
        if (p.players <= 0) p.players = p.starts;
        if (p.name.empty()) p.name = stem;
        out.push_back(std::move(p));
    }
    std::sort(out.begin(), out.end(), [](const PackageInfo& a, const PackageInfo& b) { return a.stem < b.stem; });
    return out;
}

bool savePackage(const WriteGate& gate, const std::string& sub, const std::string& stem, const ClassicFiles& files, std::string& err) {
    if (!gate.enabled()) {
        err = "no user maps folder";
        return false;
    }
    if (!validStem(stem)) {
        err = "not a valid map name: " + stem;
        return false;
    }
    const std::string base = sub.empty() ? std::string() : sub + "/";
    const std::string part = base + stem + ".part", final = base + stem;
    std::string e2;
    gate.removeTree(part, e2);
    const std::string m = part + "/data/Missions/";
    if (!gate.write(m + stem + ".MAP", files.map, err)) return false;
    if (!files.mis.empty() && !gate.write(m + "_" + stem + ".MIS", files.mis, err)) return false;
    if (files.hasIni && !gate.write(m + stem + ".ini", bytesOf(files.ini), err)) return false;
    for (int l = 1; l < kTextLanguages; ++l)
        if (!files.overlays[std::size_t(l)].empty() &&
            !gate.write(m + stem + "." + kLanguageSuffix[std::size_t(l)] + ".ini", bytesOf(files.overlays[std::size_t(l)]), err))
            return false;
    // Read back and parse what was written.
    try {
        const ClassicFiles back = readPackage(gate.pathOf(part), stem);
        formats::parseMap(back.map);
        if (!back.mis.empty()) formats::parseMis(back.mis);
        if (back.map != files.map || back.mis != files.mis || back.ini != files.ini) {
            err = "the written files differ from the map";
            return false;
        }
    } catch (const std::exception& ex) {
        err = std::string("the written map does not read back: ") + ex.what();
        return false;
    }
    // Swap: the old package's data goes to <stem>/editor/backup, then the new data in.
    std::error_code ec;
    const fs::path finalP = gate.pathOf(final), partP = gate.pathOf(part);
    if (fs::exists(finalP / "data", ec)) {
        const fs::path backup = finalP / "editor" / "backup";
        fs::remove_all(backup, ec);
        fs::create_directories(backup, ec);
        fs::rename(finalP / "data", backup / "data", ec);
        if (ec) {
            err = "could not keep the previous version: " + ec.message();
            return false;
        }
    }
    fs::create_directories(finalP, ec);
    fs::rename(partP / "data", finalP / "data", ec);
    if (ec) {
        err = "could not put the new version in place: " + ec.message();
        return false;
    }
    fs::remove_all(partP, ec);
    return true;
}

void repairPackages(const WriteGate& gate) {
    std::error_code ec;
    if (!gate.enabled() || !fs::is_directory(gate.root(), ec)) return;
    std::vector<fs::path> parts;
    for (const fs::path& top : {fs::path(gate.root()), fs::path(gate.root()) / ".test"}) {
        if (!fs::is_directory(top, ec)) continue;
        for (const auto& e : fs::directory_iterator(top, ec)) {
            const std::string n = e.path().filename().string();
            if (n.size() > 5 && n.compare(n.size() - 5, 5, ".part") == 0) parts.push_back(e.path());
            // A package without data (killed between the two renames): its backup comes back.
            else if (e.is_directory(ec) && !fs::exists(e.path() / "data", ec) && fs::exists(e.path() / "editor" / "backup" / "data", ec))
                fs::rename(e.path() / "editor" / "backup" / "data", e.path() / "data", ec);
        }
    }
    for (const fs::path& p : parts)
        if (gate.allowed(p.string())) fs::remove_all(p, ec);
}

bool exportPackage(const std::string& packageDir, const std::string& stem, const std::string& destDir, std::string& outDir, std::string& err) {
    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path src = fs::path(packageMissionsDir(packageDir));
    if (!validStem(stem) || formats::isOriginalGameFileName(stem + ".MAP")) {
        err = "not a user map";
        return false;
    }
    if (!fs::is_directory(src, ec)) {
        err = "the map's folder is missing";
        return false;
    }
    if (destDir.empty() || !fs::is_directory(destDir, ec)) {
        err = "the chosen folder does not exist";
        return false;
    }
    fs::path out = fs::path(destDir) / stem;
    for (int n = 2; fs::exists(out, ec); ++n) out = fs::path(destDir) / (stem + "_" + std::to_string(n));
    const fs::path missions = out / "data" / "Missions";
    fs::create_directories(missions, ec);
    if (ec) {
        err = ec.message();
        return false;
    }
    for (const auto& e : fs::directory_iterator(src, ec)) {
        if (!e.is_regular_file()) continue;
        const std::string name = e.path().filename().string();
        if (formats::isOriginalGameFileName(name)) continue;  // never (a package holds none; a guard)
        const std::vector<std::uint8_t> bytes = formats::readFile(e.path().string());
        if (!writeRaw(missions / name, bytes)) {
            err = "could not write " + (missions / name).string();
            return false;
        }
    }
    outDir = out.string();
    return true;
}

}  // namespace d2k::editor
