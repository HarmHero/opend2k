#include "game/world.hpp"

namespace d2k::game {
void World::setVeterancy(bool on) {
    if (mp_.active) on = (mp_.rules & mp_rules::kVeterancy) != 0;
    if (veterancy_ == on) return;
    veterancy_ = on;
    if (!on) {
        for (auto& side : sides_) {
            for (auto& d : side.deliveries) d.veteranDrop = false;
            for (auto& shot : side.bullets) shot.rangeBonus = shot.damageBonus = 0;
            for (auto& u : side.units) {
                u.experience = 0;
                u.promotionTick = 0;
            }
        }
    }
}

std::uint64_t World::veteranStep(const Unit& u) const {
    if (!veterancy_) return 0;
    const auto& t = unitTemplate(u);
    if (t.primaryWeapon < 0 || t.specialBehavior == behaviour::kSandworm || (u.flags & unit_flags::kFlying)) return 0;
    std::uint32_t cost = t.cost;
    if (!cost && t.isInfantry) {
        // Palace Fremen have no price. Use the closest paid infantry by
        // base health for earning a rank. Defeating a free unit still pays 0.
        const auto& bin = rules_.templates->bin;
        std::uint32_t best = 0;
        for (int i = 0; i < bin.unitCount; ++i) {
            const auto& c = bin.units[i];
            if (!c.cost || !c.isInfantry || c.primaryWeapon < 0) continue;
            const auto gap = c.hitPoints > t.hitPoints ? c.hitPoints - t.hitPoints : t.hitPoints - c.hitPoints;
            if (!cost || gap < best) {
                cost = c.cost;
                best = gap;
            }
        }
    }
    return std::uint64_t(cost) * veterancy::kCostsPerRank;
}

int World::veteranRank(const Unit& u) const {
    if (!u.experience) return 0;
    const auto step = veteranStep(u);
    return step ? int(std::min<std::uint64_t>(veterancy::kRanks, u.experience / step)) : 0;
}

// Only newly trained troops and a palace drop. A transfer, an initial
// placement or a campaign reinforcement never confers a promotion.
void World::grantImperialRank(int side, int index) {
    if (!veterancy_ || !imperialPerks(side)) return;
    if (Unit* u = unit(side, index); u && unitTemplate(*u).specialBehavior == behaviour::kSardaukar)
        u->experience = veteranStep(*u);
}

// Snapshot before resolving the first casualty. A hit can make a neutral side
// hostile while damageTiles is still iterating over that side's other objects.
World::VeteranSource World::veteranSource(int side, int index) {
    const Unit* u = unit(side, index);
    if (!u) return {};
    auto hostile = [&](int a, int b) {
        return a >= 0 && a < kMaxSides && a != b && diplomacy(a, b) == 1 && diplomacy(b, a) == 1;
    };
    VeteranSource source{side, index};
    for (int s = 0; s < kMaxSides; ++s) {
        if (!hostile(side, s)) continue;
        // A temporarily controlled unit keeps its score on returning home.
        if ((u->flags & unit_flags::kDeviated) && !hostile(u->oldSide, s)) continue;
        source.enemies |= 1u << s;
    }
    return source;
}

void World::creditDestruction(VeteranSource source, int victim, std::uint32_t value, const Unit* lost) {
    auto enemy = [&](int s) { return s >= 0 && s < kMaxSides && (source.enemies & (1u << s)); };
    if (!value || !enemy(victim)) return;
    if (lost && (lost->flags & unit_flags::kDeviated) && !enemy(lost->oldSide)) return;
    Unit* u = unit(source.side, source.index);
    if (!u || !u->alive || u->state == UnitState::Dead || u->health <= 0) return;
    const auto step = veteranStep(*u);
    const auto limit = step * veterancy::kRanks;
    if (u->experience >= limit) return;  // also covers a unit with no step
    const auto before = u->experience / step;
    u->experience = std::min(limit, u->experience + value);
    if (u->experience / step > before) u->promotionTick = gameTicks_ + 1;  // 0 is reserved for no cue
}
}  // namespace d2k::game
