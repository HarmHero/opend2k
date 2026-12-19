#pragma once
// What the menus can offer, read from the data folder: the original campaign missions
// (Missions/[AHO]<n>V<v>.ini), other (custom/Gruntmods) missions, the community campaigns
// built from them (formats/community.hpp) and the skirmish maps (maps/MultiplayerMaps.ini
// [Maps]). Briefings come from UI_DATA/Text.UIB or the mission's own TextUib / Briefing=.
// Names, authors, briefings and intel texts are UTF-8 (converted from each file's code page:
// formats/language.hpp "per-source code pages").

#include "formats/community.hpp"
#include "formats/map.hpp"
#include "formats/uib.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace d2k::platform {

struct MissionInfo {
    std::string map;        // "A1V1.MAP" (file name as found)
    std::string name;       // [Basic] Name=, e.g. "Original Campaign - Atreides Mission 1a"
    std::string shortName;  // "Mission 1a"
    bool standardName = false;  // a stock original-campaign label, including the Gruntmods form
    std::string author;
    std::string briefing;   // plain text, '\n' separated paragraphs
    std::string coopBriefing;  // CoopBriefing= (0.0.7): the extra co-op note, plain text (empty: none)
    bool briefingNeedsUnverifiedUib = false;  // requested custom table is outside the fingerprinted mods folder
    int side = 0;           // SideId
    int house = 0;          // 0 Atreides, 1 Harkonnen, 2 Ordos (campaign); SideId-derived otherwise
    int number = 0;         // MissionNumber
    // Community missions (docs/community-campaigns.md).
    std::string stem;            // map stem
    std::string campaignFolder;  // [Data] CustomCampaignData folder
    std::string modsFolder;      // [Data] replacement data files (game_data overlay)
    std::string intelId;         // [Data] Intel/Entries/<id>_<n>.txt
    std::vector<std::string> intel;  // those intel texts (up to 4)
    bool extendedMis = false;    // 1.06p+ extended .MIS (event system not supported yet)
    int extendedEvents = 0;      // its event count
    // OpenD2K's own missions (not original; formats::findBuiltinMission): the campaigns/ folder
    // name ("emperor") and the map of the player's data the mission runs on. `map` is then only a
    // name ("E5V1.MAP"): the mission has no map file of its own.
    std::string builtin, baseMap;
};

struct SkirmishMap {
    std::string stem;  // "4PLAY1"
    std::string name;  // "The Minor Erg (MED 2-4 player)"
    std::string file;  // file name in maps/
    int maxPlayers = 8;
    bool localizedName = false;  // stock name from the text table, which may include a size/player annotation
    std::string stockName;  // canonical label from the English Text.UIB, empty for an authored name
    formats::MapInfo info;  // checked header, plus actual start count on larger maps
};

struct Catalog {
    std::vector<MissionInfo> campaign[3];  // per house, in mission order (1a, 1b, 2a, ...)
    std::vector<MissionInfo> custom;       // everything else with a .MAP + .MIS, sorted by name
    std::vector<SkirmishMap> skirmish;     // MultiplayerMaps.ini order (existing maps only)
    // Community campaigns; their step mission indices point into `custom`.
    std::vector<formats::CommunityCampaign> community;
    formats::StringTable text;             // Text.UIB

    static Catalog load(const std::string& dataDir);
};

// A user map (docs/map-editor.md "Playing user maps"): a package of the map editor in the user maps folder. Drafts
// (Playable=No) are not listed. Rows for the Skirmish page and the multiplayer host lists (the groups are Astra's).
struct UserMap {
    std::string stem, name, author, description;
    std::string dir;   // the package folder: GameStart::contentOverlay
    int width = 0, height = 0, players = 0;
    bool mission = false;
    int starts = 0, side = 0, house = -1;
    std::string mapPath, tileset;
    std::uint64_t checkedMapHash = 0;  // the bytes checked by the sharing rule
    // Sharing (owner 2026-12-18): false when the map is (nearly) an original map - more than 95 % of its cells unchanged
    // (editor/share_rule.hpp): it is played locally but never offered in a lobby. `shareNote` says why (translated).
    bool shareable = true;
    std::string shareNote;
};
// The playable user maps in `userMapsDir` (sorted by stem), each checked against the originals in `dataDir`.
std::vector<UserMap> loadUserMaps(const std::string& userMapsDir, const std::string& dataDir);
// The GameStart of a user map: the map by its name, the package as the overlay (its own tileset in a skirmish).
struct GameStart;
GameStart userMapStart(const UserMap& m);

extern const char* const kHouseNames[3];
// A skirmish / multiplayer house for the lobbies (English key for tr()): the three, or "Emperor (OpenD2K)" for house 3
// (not original: game::skirmishHouseValid, docs/play-as.md "The Emperor in skirmish").
const char* skirmishHouseName(int house);
// The lobbies' house cycle: 0, 1, 2, 3 (the Emperor), then back; with `random`, -1 (Random) after the Emperor.
int nextSkirmishHouse(int house, bool random);
std::string uibBriefingUtf8(const std::string& text, int codepage);

}  // namespace d2k::platform
