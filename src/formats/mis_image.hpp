#pragma once
// A .MIS mission file held as its whole byte image, with typed access to the fields the map editor edits
// (docs/map-editor.md). Writing it back gives exactly the bytes read, apart from the fields that were set: nothing
// the parser does not understand (the 40 unknown bytes, the message data, records past the counts, the extended
// part) is lost. Offsets: docs/formats.md ".MIS" (68066 bytes; the extended format appends counts and records).

#include "formats/mis.hpp"

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace d2k::formats {

class MisImage {
public:
    static constexpr std::size_t kSize = 68066;
    static constexpr std::size_t kTechOff = 0, kMoneyOff = 8, kHouseOff = 80, kAiOff = 88, kAllegianceOff = 60952;
    static constexpr std::size_t kEventsOff = 61016, kConditionsOff = 65624, kTilesetOff = 66968, kTileAtrOff = 67168;
    static constexpr std::size_t kCountsOff = 67368, kTimeLimitOff = 67370, kNameField = 200;

    MisImage() = default;
    // Throws std::runtime_error when the data is shorter than an original .MIS.
    explicit MisImage(std::vector<std::uint8_t> bytes);
    // A mission file made from nothing (no byte of any game file): the tileset names, every side house = side
    // number (0..7 below the Sandworm house), tech level 1, no credits, every side an enemy of every other (itself an
    // ally), empty computer player blocks, no events.
    static MisImage blank(const std::string& tileset, const std::string& tileAttributes);

    const std::vector<std::uint8_t>& bytes() const { return bytes_; }
    bool empty() const { return bytes_.empty(); }
    bool extended() const { return bytes_.size() >= kSize + 4; }
    MisFile parsed() const { return parseMis(bytes_); }

    int techLevel(int side) const { return bytes_[kTechOff + std::size_t(side & 7)]; }
    void setTechLevel(int side, int v) { bytes_[kTechOff + std::size_t(side & 7)] = std::uint8_t(v); }
    std::uint32_t money(int side) const { return u32(kMoneyOff + 4 * std::size_t(side & 7)); }
    void setMoney(int side, std::uint32_t v) { put32(kMoneyOff + 4 * std::size_t(side & 7), v); }
    int house(int side) const { return bytes_[kHouseOff + std::size_t(side & 7)]; }
    void setHouse(int side, int v) { bytes_[kHouseOff + std::size_t(side & 7)] = std::uint8_t(v); }
    // 0 ally, 1 enemy, 2 neutral.
    int allegiance(int a, int b) const { return bytes_[kAllegianceOff + std::size_t(a & 7) * 8 + std::size_t(b & 7)]; }
    void setAllegiance(int a, int b, int v) { bytes_[kAllegianceOff + std::size_t(a & 7) * 8 + std::size_t(b & 7)] = std::uint8_t(v); }
    std::span<std::uint8_t> aiBlock(int side) { return {bytes_.data() + kAiOff + std::size_t(side & 7) * kMisAiSegmentSize, kMisAiSegmentSize}; }
    std::span<const std::uint8_t> aiBlock(int side) const {
        return {bytes_.data() + kAiOff + std::size_t(side & 7) * kMisAiSegmentSize, kMisAiSegmentSize};
    }
    std::string tileset() const { return name(kTilesetOff); }
    std::string tileAttributes() const { return name(kTileAtrOff); }
    void setTileset(const std::string& s) { setName(kTilesetOff, s); }
    void setTileAttributes(const std::string& s) { setName(kTileAtrOff, s); }
    // Counts of the original area (the extended format keeps its own u16 counts after the 68066 bytes).
    int eventCount() const { return bytes_[kCountsOff]; }
    int conditionCount() const { return bytes_[kCountsOff + 1]; }
    // The events and conditions in use (extended files: the extended counts).
    int usedEvents() const;
    int usedConditions() const;
    std::int32_t timeLimit() const { return std::int32_t(u32(kTimeLimitOff)); }
    // Replaces the events and conditions of an ORIGINAL-format image (at most 64 / 48): the records, the counts.
    // False (nothing changed) for an extended image or too many records.
    bool setScript(const std::vector<std::array<std::uint8_t, kMisEventSize>>& events,
                   const std::vector<std::array<std::uint8_t, kMisConditionSize>>& conditions);

    // The records in use (extended images: the extended counts; the first 64 / 48 live in the original area).
    std::vector<std::array<std::uint8_t, kMisEventSize>> eventRecords() const;
    std::vector<std::array<std::uint8_t, kMisConditionSize>> conditionRecords() const;
    // The mission editor's write (src/editor/mission_script.*): the records and the counts, in either format.
    // Unlike setScript it keeps every byte it does not need to change: slots past the old count stay as they are
    // (only slots the new script freed are cleared), the extended part keeps its size, and the original u8 counts of
    // an extended image are kept unless records were added or removed (then min(count, 64 / 48), as for the
    // original game). Writing back the records read gives the same bytes. False (nothing changed) when the records
    // do not fit the format (original: 64 / 48; extended: 1024 / 256).
    bool setRecords(const std::vector<std::array<std::uint8_t, kMisEventSize>>& events,
                    const std::vector<std::array<std::uint8_t, kMisConditionSize>>& conditions);
    // Turns an original image into the extended (community patch 1.06p+) format: appends the u16 counts and the
    // empty record area; the original 68066 bytes are unchanged. No-op for an extended image.
    void makeExtended();
    static constexpr std::size_t kExtSize = kSize + 4 + std::size_t(kMisExtMaxConditions - kMisOrigConditions) * kMisConditionSize +
                                            std::size_t(kMisExtMaxEvents - kMisOrigEvents) * kMisEventSize;

private:
    std::uint32_t u32(std::size_t o) const {
        return std::uint32_t(bytes_[o]) | std::uint32_t(bytes_[o + 1]) << 8 | std::uint32_t(bytes_[o + 2]) << 16 |
               std::uint32_t(bytes_[o + 3]) << 24;
    }
    void put32(std::size_t o, std::uint32_t v) {
        for (int i = 0; i < 4; ++i) bytes_[o + std::size_t(i)] = std::uint8_t(v >> (8 * i));
    }
    std::string name(std::size_t o) const;
    void setName(std::size_t o, const std::string& s);
    std::vector<std::uint8_t> bytes_;
};

}  // namespace d2k::formats
