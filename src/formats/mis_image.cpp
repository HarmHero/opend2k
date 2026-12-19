#include "formats/mis_image.hpp"

#include <algorithm>
#include <stdexcept>

namespace d2k::formats {

MisImage::MisImage(std::vector<std::uint8_t> bytes) : bytes_(std::move(bytes)) {
    if (bytes_.size() < kSize) throw std::runtime_error("MIS: file too small (" + std::to_string(bytes_.size()) + " bytes)");
}

MisImage MisImage::blank(const std::string& tileset, const std::string& tileAttributes) {
    MisImage m;
    m.bytes_.assign(kSize, 0);
    for (int s = 0; s < kMaxSides; ++s) {
        m.setTechLevel(s, 1);
        m.setHouse(s, s);
        for (int t = 0; t < kMaxSides; ++t) m.setAllegiance(s, t, s == t ? 0 : 1);
        m.aiBlock(s)[0] = std::uint8_t(s);  // the block's own side number (World::aiDefaults writes it the same way)
    }
    m.setTileset(tileset);
    m.setTileAttributes(tileAttributes);
    return m;
}

int MisImage::usedEvents() const {
    if (extended()) return std::min<int>(bytes_[kSize] | bytes_[kSize + 1] << 8, kMisExtMaxEvents);
    return std::min(eventCount(), kMisOrigEvents);
}

int MisImage::usedConditions() const {
    if (extended()) return std::min<int>(bytes_[kSize + 2] | bytes_[kSize + 3] << 8, kMisExtMaxConditions);
    return std::min(conditionCount(), kMisOrigConditions);
}

std::string MisImage::name(std::size_t o) const {
    std::string s;
    for (std::size_t i = 0; i < kNameField && bytes_[o + i]; ++i) s.push_back(char(bytes_[o + i]));
    return s;
}

void MisImage::setName(std::size_t o, const std::string& s) {
    std::fill(bytes_.begin() + std::ptrdiff_t(o), bytes_.begin() + std::ptrdiff_t(o + kNameField), 0);
    for (std::size_t i = 0; i < s.size() && i + 1 < kNameField; ++i) bytes_[o + i] = std::uint8_t(s[i]);
}

bool MisImage::setScript(const std::vector<std::array<std::uint8_t, kMisEventSize>>& events,
                         const std::vector<std::array<std::uint8_t, kMisConditionSize>>& conditions) {
    if (extended() || events.size() > std::size_t(kMisOrigEvents) || conditions.size() > std::size_t(kMisOrigConditions)) return false;
    std::fill(bytes_.begin() + std::ptrdiff_t(kEventsOff), bytes_.begin() + std::ptrdiff_t(kTilesetOff), 0);
    for (std::size_t i = 0; i < events.size(); ++i)
        std::copy(events[i].begin(), events[i].end(), bytes_.begin() + std::ptrdiff_t(kEventsOff + i * kMisEventSize));
    for (std::size_t i = 0; i < conditions.size(); ++i)
        std::copy(conditions[i].begin(), conditions[i].end(), bytes_.begin() + std::ptrdiff_t(kConditionsOff + i * kMisConditionSize));
    bytes_[kCountsOff] = std::uint8_t(events.size());
    bytes_[kCountsOff + 1] = std::uint8_t(conditions.size());
    return true;
}

namespace {
constexpr std::size_t kExtCondOff = MisImage::kSize + 4;
constexpr std::size_t kExtEventOff = kExtCondOff + std::size_t(kMisExtMaxConditions - kMisOrigConditions) * kMisConditionSize;
std::size_t eventOffset(int i) {
    return i < kMisOrigEvents ? MisImage::kEventsOff + std::size_t(i) * kMisEventSize
                              : kExtEventOff + std::size_t(i - kMisOrigEvents) * kMisEventSize;
}
std::size_t conditionOffset(int i) {
    return i < kMisOrigConditions ? MisImage::kConditionsOff + std::size_t(i) * kMisConditionSize
                                  : kExtCondOff + std::size_t(i - kMisOrigConditions) * kMisConditionSize;
}
}  // namespace

std::vector<std::array<std::uint8_t, kMisEventSize>> MisImage::eventRecords() const {
    std::vector<std::array<std::uint8_t, kMisEventSize>> out;
    for (int i = 0; i < usedEvents(); ++i) {
        std::array<std::uint8_t, kMisEventSize> r{};
        const std::size_t o = eventOffset(i);
        if (o + kMisEventSize <= bytes_.size()) std::copy(bytes_.begin() + std::ptrdiff_t(o), bytes_.begin() + std::ptrdiff_t(o + kMisEventSize), r.begin());
        out.push_back(r);
    }
    return out;
}

std::vector<std::array<std::uint8_t, kMisConditionSize>> MisImage::conditionRecords() const {
    std::vector<std::array<std::uint8_t, kMisConditionSize>> out;
    for (int i = 0; i < usedConditions(); ++i) {
        std::array<std::uint8_t, kMisConditionSize> r{};
        const std::size_t o = conditionOffset(i);
        if (o + kMisConditionSize <= bytes_.size())
            std::copy(bytes_.begin() + std::ptrdiff_t(o), bytes_.begin() + std::ptrdiff_t(o + kMisConditionSize), r.begin());
        out.push_back(r);
    }
    return out;
}

bool MisImage::setRecords(const std::vector<std::array<std::uint8_t, kMisEventSize>>& events,
                          const std::vector<std::array<std::uint8_t, kMisConditionSize>>& conditions) {
    const bool ext = extended();
    const std::size_t maxE = ext ? kMisExtMaxEvents : kMisOrigEvents, maxC = ext ? kMisExtMaxConditions : kMisOrigConditions;
    if (bytes_.size() < kSize || events.size() > maxE || conditions.size() > maxC) return false;
    const int oldE = usedEvents(), oldC = usedConditions();
    if (ext) {
        // A short extended file (fewer records stored than the area holds) grows only as far as needed.
        std::size_t need = bytes_.size();
        if (int(events.size()) > kMisOrigEvents) need = std::max(need, eventOffset(int(events.size()) - 1) + kMisEventSize);
        if (int(conditions.size()) > kMisOrigConditions) need = std::max(need, conditionOffset(int(conditions.size()) - 1) + kMisConditionSize);
        if (need > bytes_.size()) bytes_.resize(need, 0);
    }
    auto clearSlot = [&](std::size_t o, std::size_t n) {
        if (o + n <= bytes_.size()) std::fill(bytes_.begin() + std::ptrdiff_t(o), bytes_.begin() + std::ptrdiff_t(o + n), 0);
    };
    for (int i = int(events.size()); i < oldE; ++i) clearSlot(eventOffset(i), kMisEventSize);
    for (int i = int(conditions.size()); i < oldC; ++i) clearSlot(conditionOffset(i), kMisConditionSize);
    for (std::size_t i = 0; i < events.size(); ++i)
        std::copy(events[i].begin(), events[i].end(), bytes_.begin() + std::ptrdiff_t(eventOffset(int(i))));
    for (std::size_t i = 0; i < conditions.size(); ++i)
        std::copy(conditions[i].begin(), conditions[i].end(), bytes_.begin() + std::ptrdiff_t(conditionOffset(int(i))));
    if (ext) {
        bytes_[kSize] = std::uint8_t(events.size() & 0xFF);
        bytes_[kSize + 1] = std::uint8_t(events.size() >> 8);
        bytes_[kSize + 2] = std::uint8_t(conditions.size() & 0xFF);
        bytes_[kSize + 3] = std::uint8_t(conditions.size() >> 8);
        if (int(events.size()) != oldE) bytes_[kCountsOff] = std::uint8_t(std::min<std::size_t>(events.size(), kMisOrigEvents));
        if (int(conditions.size()) != oldC) bytes_[kCountsOff + 1] = std::uint8_t(std::min<std::size_t>(conditions.size(), kMisOrigConditions));
    } else {
        bytes_[kCountsOff] = std::uint8_t(events.size());
        bytes_[kCountsOff + 1] = std::uint8_t(conditions.size());
    }
    return true;
}

void MisImage::makeExtended() {
    if (extended() || bytes_.size() < kSize) return;
    const int e = usedEvents(), c = usedConditions();
    bytes_.resize(kExtSize, 0);
    bytes_[kSize] = std::uint8_t(e);
    bytes_[kSize + 2] = std::uint8_t(c);
}

}  // namespace d2k::formats
