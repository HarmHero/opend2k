#pragma once
// The editor's packages are separate from the data catalog. An imported file
// cannot shadow a built-in map, renumber a campaign or appear in an Original
// menu whose loader does not know how to open packages.
#include "platform/catalog.hpp"
#include "platform/host_map.hpp"

#include <algorithm>
#include <map>
#include <set>
#include <utility>

namespace d2k::platform {
class MapLibrary {
public:
    std::vector<SkirmishMap> skirmish;
    std::vector<MissionInfo> missions;

    void assign(const Catalog& data, std::vector<UserMap> packages) {
        packages_.clear();
        missions.clear();
        skirmish = data.skirmish;
        if (packages.empty()) return;
        std::set<std::string> reserved;
        for (const auto& m : data.skirmish) reserved.insert(key(m.file));
        for (const auto& m : data.custom) reserved.insert(key(m.map));
        for (const auto& group : data.campaign)
            for (const auto& m : group) reserved.insert(key(m.map));
        for (auto& m : packages) {
            const auto file = m.stem + ".MAP";
            if (!reserved.insert(key(file)).second) continue;
            if (m.mission) {
                MissionInfo row;
                row.map = file;
                row.stem = m.stem;
                row.shortName = row.name = m.name;
                row.author = m.author;
                row.briefing = m.description;
                row.side = m.side;
                row.house = m.house;
                missions.push_back(std::move(row));
            } else {
                if (m.starts < 2) continue;
                SkirmishMap row;
                row.file = file;
                row.stem = m.stem;
                row.name = m.name;
                row.info = {m.width, m.height, m.starts, true};
                row.maxPlayers = std::clamp(m.players > 0 ? m.players : m.starts, 2, std::min(8, m.starts));
                skirmish.push_back(std::move(row));
            }
            packages_.emplace(key(file), std::move(m));
        }
    }

    const UserMap* package(const std::string& file, bool mission, bool forHost = false) const {
        const auto it = packages_.find(key(file));
        if (it == packages_.end() || it->second.mission != mission || (forHost && !it->second.shareable)) return nullptr;
        return &it->second;
    }

    std::vector<HostMap> hosted() const {
        std::vector<HostMap> allowed;
        for (const auto& entry : packages_) {
            const auto& m = entry.second;
            if (m.shareable) allowed.push_back({m.stem + ".MAP", m.dir, m.mission, m.checkedMapHash});
        }
        return allowed;
    }

private:
    // The writer uses ASCII stems. Match the game's case-insensitive lookup.
    static std::string key(std::string file) {
        for (auto& c : file)
            if (c >= 'a' && c <= 'z') c = char(c - 'a' + 'A');
        return file;
    }
    std::map<std::string, UserMap> packages_;
};
}  // namespace d2k::platform
