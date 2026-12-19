#pragma once
// The mission layer of the map editor (creator tools track 2; docs/map-editor.md "Mission events"): a mission's
// events and conditions as an editable list of records, read as sentences ("When <conditions>: <event>").
//
// The model is the .MIS records themselves (72-byte events, 28-byte conditions): every byte the editor does not
// understand stays as it was, an untouched mission saves byte for byte, and extended (community patch 1.06p+)
// records that we cannot describe are still shown and editable as generic rows. Facts: re/notes/mission-events.md
// (the original's Mission__CheckEvents / event executor, as ported in src/game/mission.cpp) and
// docs/extended-events.md (the community event system, src/game/mission_ext.cpp); field positions cross-checked with
// D2kEditor (jkoncick, MIT: _mission.pas, config/event_types.ini, condition_types.ini). No code is copied; the
// sentences are our own wording. Pure: no SDL, no files.

#include "formats/mis_image.hpp"
#include "formats/ini_doc.hpp"

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace d2k::editor {

using EventRaw = std::array<std::uint8_t, formats::kMisEventSize>;
using CondRaw = std::array<std::uint8_t, formats::kMisConditionSize>;

// Game-time displays: 25 ticks per "second" (the original's mission timer, re/notes/timing.md).
constexpr int kTicksPerGameSecond = 25;

// Event types: 0..20 are the original game's (only these play in the original without the community patch).
namespace event_type {
enum : int {
    Reinforcement = 0, StarportDelivery = 1, Allegiance = 2, Leave = 3, Berserk = 4, PlaySound = 5, SetBuildRate = 6,
    SetAttackRate = 7, SetCash = 8, SetTech = 9, Win = 10, Lose = 11, SwitchSide = 12, HideMap = 13, RevealMap = 14,
    SetTimer = 15, HideTimer = 16, ShowMessage = 17, UnitSpawn = 18, SetFlag = 19, Nothing = 20,
};
}
// Condition types: 0..9 are the original game's; 14 / 15 (units / buildings in an area) need the community patch.
namespace condition_type {
enum : int {
    BuildingExists = 0, UnitExists = 1, Interval = 2, Timer = 3, Casualties = 4, BaseDestroyed = 5, UnitsDestroyed = 6,
    TileRevealed = 7, SpiceHarvested = 8, Flag = 9, CheckUnits = 14, CheckBuildings = 15,
};
}
// The original game runs only these; anything else stops it with "Unknown event type" (DebugFatal).
bool originalEventType(int type);
bool originalConditionType(int type);

// ---- typed views over one record (raw positions: re/notes/mission-events.md §1, docs/extended-events.md §1) ----
struct EventView {
    EventRaw& r;
    int type() const { return r[13]; }
    int side() const { return r[15]; }
    int amount() const { return r[14]; }
    int x() const { return r[0]; }
    int y() const { return r[4]; }
    std::uint32_t value() const { return std::uint32_t(r[8]) | std::uint32_t(r[9]) << 8 | std::uint32_t(r[10]) << 16 | std::uint32_t(r[11]) << 24; }
    int arg2() const { return r[16]; }
    int arg3() const { return r[17]; }
    int arg4() const { return r[18]; }
    int conditionCount() const { return std::min<int>(r[12], 12); }
    int condition(int k) const { return r[19 + k]; }
    bool negated(int k) const { return r[33 + k] != 0; }
    std::uint32_t messageId() const;  // Show Message: u32 at data + 21 (+0x44)
    int flags() const { return r[46]; }  // extended: 1 run once (auto-block), 2 blocked, 4 conditions or'ed

    void setType(int t) { r[13] = std::uint8_t(t); }
    void setSide(int s) { r[15] = std::uint8_t(s); }
    void setAmount(int a) { r[14] = std::uint8_t(a); }
    void setPos(int px, int py) { r[0] = std::uint8_t(px); r[4] = std::uint8_t(py); }
    void setValue(std::uint32_t v) { for (int i = 0; i < 4; ++i) r[8 + std::size_t(i)] = std::uint8_t(v >> (8 * i)); }
    void setArg2(int v) { r[16] = std::uint8_t(v); }
    void setArg3(int v) { r[17] = std::uint8_t(v); }
    void setArg4(int v) { r[18] = std::uint8_t(v); }
    void setMessageId(std::uint32_t id);
    void setFlags(int f) { r[46] = std::uint8_t(f); }
    // Unit lists (Reinforcement, Starport Delivery, Unit Spawn): data[0..amount).
    std::vector<int> units() const;
    void setUnits(const std::vector<int>& types);  // at most 25; sets the amount
    // The attached conditions (at most 12): index + negation.
    std::vector<std::pair<int, bool>> conditions() const;
    void setConditions(const std::vector<std::pair<int, bool>>& cs);
};
struct ConstEventView {
    const EventRaw& r;
    EventView v() const { return EventView{const_cast<EventRaw&>(r)}; }
};

struct ConditionView {
    CondRaw& r;
    int type() const { return r[25]; }
    int side() const { return r[24]; }
    int arg1() const { return r[26]; }
    int arg2() const { return r[27]; }
    std::uint32_t u32(int o) const { return std::uint32_t(r[std::size_t(o)]) | std::uint32_t(r[std::size_t(o) + 1]) << 8 |
                                            std::uint32_t(r[std::size_t(o) + 2]) << 16 | std::uint32_t(r[std::size_t(o) + 3]) << 24; }
    void put32(int o, std::uint32_t v) { for (int i = 0; i < 4; ++i) r[std::size_t(o + i)] = std::uint8_t(v >> (8 * i)); }
    std::uint32_t val2() const { return u32(0); }
    std::uint32_t val1() const { return u32(4); }
    std::uint32_t value() const { return u32(8); }  // run count (Interval, Tile Revealed), credits, flag value
    int x() const { return r[12]; }                  // Tile Revealed (the original reads the dword; we keep x < 256)
    int y() const { return r[16]; }
    float ratio() const;                             // Casualties
    // Units / buildings in an area (community patch condition 14 / 15): the object filter's rectangle.
    int areaX0() const { return r[0]; }
    int areaY0() const { return r[1]; }
    int areaX1() const { return r[2]; }
    int areaY1() const { return r[3]; }
    bool areaUsed() const { return (r[4] & 1) != 0 && ((r[4] >> 2) & 3) == 0; }
    bool exactly() const { return (r[26] & 1) != 0; }
    int areaAmount() const { return std::max<int>(1, r[27]); }

    void setType(int t) { r[25] = std::uint8_t(t); }
    void setSide(int s) { r[24] = std::uint8_t(s); }
    void setArg1(int v) { r[26] = std::uint8_t(v); }
    void setArg2(int v) { r[27] = std::uint8_t(v); }
    void setVal1(std::uint32_t v) { put32(4, v); }
    void setVal2(std::uint32_t v) { put32(0, v); }
    void setValue(std::uint32_t v) { put32(8, v); }
    void setTile(int px, int py);
    void setRatio(float f);
    void setArea(int x0, int y0, int x1, int y1);  // also turns the position check on (rectangle)
};

// A mission's script: the records in use, in table order (events run in this order; conditions are numbered).
struct MissionScript {
    bool extended = false;  // the community patch's format (> 64 events / 48 conditions, types beyond the original)
    std::vector<EventRaw> events;
    std::vector<CondRaw> conditions;
    int maxEvents() const { return extended ? formats::kMisExtMaxEvents : formats::kMisOrigEvents; }
    int maxConditions() const { return extended ? formats::kMisExtMaxConditions : formats::kMisOrigConditions; }
    bool operator==(const MissionScript&) const = default;
};

MissionScript readScript(const formats::MisImage& m);
// Writes the script into the image (MisImage::setRecords: unchanged bytes stay unchanged). An original image that the
// script no longer fits (more than 64 / 48 records, or `s.extended`) is made extended first. False when it does not
// fit even then.
bool writeScript(formats::MisImage& m, const MissionScript& s);

// ---- editing (pure operations on the script; the core wraps each in one undoable MetaCommand) ----
// A new record with sensible defaults for the type (the player's side, the map centre, ...).
EventRaw newEvent(int type, int playerSide, int mapW, int mapH);
CondRaw newCondition(int type, int playerSide, int mapW, int mapH);
// Removes condition `ci`: events lose the reference, higher indices move down (also Set Flag's condition number).
void deleteCondition(MissionScript& s, int ci);
void deleteEvent(MissionScript& s, int ei);
bool moveEvent(MissionScript& s, int ei, int delta);  // false at the ends
// The conditions no event uses and no Set Flag names.
std::vector<int> unusedConditions(const MissionScript& s);

// ---- message texts (Show Message): the mission .ini [Text] <id>= (the community patch's override; the game shows
// it in place of Text.UIB entry <id>), per language through the <stem>.<lang>.ini overlays ----
std::string messageText(const formats::IniDoc& ini, std::uint32_t id);
void setMessageText(formats::IniDoc& ini, std::uint32_t id, const std::string& text);  // "" removes the key
// The smallest id >= 1 that no Show Message event and no [Text] key uses (the community missions' convention).
std::uint32_t freeMessageId(const MissionScript& s, const formats::IniDoc& ini);

// ---- sentences ----
struct ScriptNames {
    std::function<std::string(const char*)> tr;        // English key -> shown text (identity when empty)
    std::vector<std::string> unitNames, buildingNames;  // template index -> the game's own name (data)
    std::array<int, 8> sideHouse{0, 1, 2, 3, 4, 5, 6, 7};
    int playerSide = 0;
    std::function<std::string(std::uint32_t)> message;  // message id -> its text in the shown language ("" = none)
};
std::string formatGameTime(std::uint32_t ticks);           // "5:00", "0:02 +10 ticks"
std::optional<std::uint32_t> parseGameTime(const std::string& s);  // "5:00", "300" (seconds), "7500t" (ticks)
std::string sideName(int side, const ScriptNames& n);
std::string describeCondition(const CondRaw& c, int index, const ScriptNames& n);
std::string describeAction(const EventRaw& e, const ScriptNames& n);
// "When <conditions>: <action>" (no conditions: "Every tick: <action>").
std::string describeRule(const MissionScript& s, int ei, const ScriptNames& n);
// The community patch's name of a type (English data, shown untranslated as a technical name), "" when unknown.
const char* extendedEventName(int type);
const char* extendedConditionName(int type);

// ---- map overlays: where the records point to ----
struct ScriptMarker {
    enum Kind : std::uint8_t { Point, Circle, Tile, Area } kind = Point;
    bool event = true;  // else a condition
    int index = 0;
    int x = 0, y = 0, w = 1, h = 1;  // cells (Circle: centre and radius in w)
    std::string label;               // "E3", "C2" (data)
};
std::vector<ScriptMarker> scriptMarkers(const MissionScript& s);

// ---- checks (spec 6.12 rows for missions): appended to the validation list ----
struct ScriptIssue {
    bool error = false;
    const char* text = "";  // English pattern (%s per argument)
    std::vector<std::string> args;
    bool located = false;
    int x = 0, y = 0, w = 1, h = 1;
};
struct ScriptCheckInput {
    const MissionScript* script = nullptr;
    int mapW = 0, mapH = 0;
    int playerSide = 0;
    std::uint8_t sidesWithObjects = 0;  // bit per side
    int unitTypes = 0, buildingTypes = 0;  // template counts (0 = unknown: not checked)
    std::function<bool(std::uint32_t)> hasMessage;  // a [Text] entry exists for the id (in the base language)
};
std::vector<ScriptIssue> checkScript(const ScriptCheckInput& in);

}  // namespace d2k::editor
