#pragma once
// The same optional field in a lobby, a match start and the length-delimited
// save metadata. The default adds no bytes. Old starts without this field use
// the MCV. The lobby and replay protocol number belongs to the release merge.
#include "game/savegame.hpp"
#include "game/start_kit.hpp"

namespace d2k::game {
inline constexpr std::uint32_t kStartKitTag = 0x3154494bu;  // KIT1

inline void writeStartKit(SaveWriter& w, int level) {
    if (level == 0) return;
    if (level < 0 || level >= kStartKitLevels) throw SaveError("invalid start kit");
    w.u32(kStartKitTag);
    w.u8(static_cast<std::uint8_t>(level));
}

inline int readStartKit(SaveReader& r) {
    if (r.atEnd() || r.peekU32() != kStartKitTag) return 0;
    (void)r.u32();
    const int level = r.u8();
    if (level == 0 || level >= kStartKitLevels) throw SaveError("invalid start kit");
    return level;
}
}  // namespace d2k::game
