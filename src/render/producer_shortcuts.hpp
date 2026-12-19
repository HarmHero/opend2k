#pragma once
// Local Field orders shortcuts. All production still goes through the normal
// order stream. A menu opened from here can target an offscreen producer.
#include "render/production_menu.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace d2k::render {

struct ProducerTile {
    BuildRingSite site;
    SDL_FRect area{};
    game::QueueState queue{};
    int unit = -1, icon = -1, count = 0;
    bool infinite = false;
    int repeats = 0;
};

struct ProducerStrip {
    void draw(UiSkin& skin, Sidebar& sidebar, const game::World& world, int side, float mx, float my) const;
    void tooltip(UiSkin& skin, Sidebar& sidebar, const game::World& world, int side, float mx, float my,
                 float limitX, float limitY) const;

    std::vector<ProducerTile> tiles;
    BuildRingSite open;
    SDL_FRect previous{}, next{};
    int page = 0, pages = 1;

    static bool valid(const game::World& w, int side, const BuildRingSite& site) {
        return w.productionBuilding(side, site.id) && site.matches(w.sides()[side].buildings[site.id]);
    }
    static BuildRingSite identify(const game::Building& b) {
        return {b.index, b.type, b.tileX, b.tileY, BuildRingPage::Units, {}};
    }

    // Consume the human player's completion events before any audio filters.
    // Orders on hold and cancellations never displace the last finished unit.
    void observe(const game::World& w, int side) {
        if (side != owner_ || separate_ != w.factoryQueues() || w.gameTicks() < lastTick_) {
            history_.clear();
            open = {};
            page = 0;
            owner_ = side;
            separate_ = w.factoryQueues();
        }
        lastTick_ = w.gameTicks();
        // Shared production follows the line when another compatible site
        // becomes primary. Independent histories belong to one physical site.
        if (!separate_)
            for (auto& h : history_) {
                const int id = w.primaryProducer(side, h.unit);
                if (id != game::kNoIndex && id != h.site.id) h.site = identify(w.sides()[side].buildings[id]);
            }
        std::erase_if(history_, [&](const Recent& h) { return !valid(w, side, h.site); });
        for (const auto& event : w.soundEvents()) {
            if (event.side != side || event.unitType < 0) continue;
            const int type = event.unitType;
            const int id = event.factory == game::kNoIndex ? w.primaryProducer(side, type) : event.factory;
            if (!w.canProduceAt(side, type, id)) continue;
            std::erase_if(history_, [=](const Recent& h) { return h.site.id == id; });
            history_.push_back({identify(w.sides()[side].buildings[id]), type});
        }
    }

    const ProducerTile* hit(float x, float y) const {
        for (const auto& tile : tiles)
            if (ProductionLayout::inside(tile.area, x, y)) return &tile;
        return nullptr;
    }
    const ProducerTile* find(int id) const {
        for (const auto& tile : tiles)
            if (tile.site.id == id) return &tile;
        return nullptr;
    }
    int arrow(float x, float y) const {
        if (ProductionLayout::inside(previous, x, y)) return -1;
        if (ProductionLayout::inside(next, x, y)) return 1;
        return 0;
    }
    bool contains(float x, float y) const { return hit(x, y) || arrow(x, y); }

    void turn(int dir) {
        if (pages <= 1) return;
        page = (page + dir + pages) % pages;
        open = {};
    }

    // A repeat uses the portrait that was visible at mouse-down. If a sale or
    // lost prerequisite invalidates it, never send a different unit instead.
    int activate(const game::World& w, int side, const ProducerTile& tile, bool list) {
        if (!valid(w, side, tile.site)) {
            open = {};
            return -1;
        }
        if (!list && tile.unit >= 0 && w.canProduceAt(side, tile.unit, tile.site.id) &&
            (w.factoryQueues() || w.primaryProducer(side, tile.unit) == tile.site.id)) {
            for (const auto& opt : w.buildableUnits(side))
                if (opt.type == tile.unit) {
                    if (open.id != tile.site.id) open = {};
                    return tile.unit;
                }
        }
        open = open.id == tile.site.id ? BuildRingSite{} : tile.site;
        return -1;
    }

    void hide() {
        tiles.clear();
        open = {};
        previous = next = {};
    }

    void layout(const game::World& w, int side, SDL_FRect dock) {
        if (dock.w < 60 || dock.h < 20 || side < 0 || side >= game::kMaxSides) return hide();
        const auto& s = w.sides()[side];
        const auto options = w.buildableUnits(side);
        // Resolve each shared exit at most once per unit type for all tiles,
        // including waiting entries in a long mixed queue.
        std::array<int, formats::kMaxUnitTypes> primaries;
        primaries.fill(-1);
        auto primary = [&](int type) {
            if (type < 0 || type >= int(primaries.size())) return int(game::kNoIndex);
            auto& id = primaries[type];
            if (id < 0) id = w.primaryProducer(side, type);
            return id;
        };
        std::vector<int> sites;
        if (w.factoryQueues()) {
            for (int id = s.firstBuilding; id >= 0; id = s.nextObject(id)) {
                if (!w.productionBuilding(side, id)) continue;
                if (std::any_of(options.begin(), options.end(), [&](const auto& o) {
                        return w.canProduceAt(side, o.type, id);
                    })) sites.push_back(id);
            }
        } else {
            // Shared production gets a single shortcut per actual primary.
            for (const auto& opt : options) {
                if (game::isPalacePower(w.rules().templates->bin.units[opt.type].specialBehavior)) continue;
                const int id = primary(opt.type);
                if (id != game::kNoIndex && std::find(sites.begin(), sites.end(), id) == sites.end()) sites.push_back(id);
            }
        }
        if (sites.empty()) return hide();
        std::sort(sites.begin(), sites.end(), [&](int a, int b) { return siteBefore(s.buildings[a], s.buildings[b]); });
        const float gap = std::max(3.f, std::round(dock.w / 46));
        constexpr int cols = 3;
        const float width = std::floor((dock.w - (cols - 1) * gap) / cols);
        const float height = std::round(width * 47.f / 60.f);
        const float arrows = std::round(height * .53f);
        int rows = std::min(2, int((dock.h + gap) / (height + gap)));
        if (int(sites.size()) > cols * rows && rows * (height + gap) + arrows > dock.h) --rows;
        if (rows < 1) return hide();
        const int capacity = cols * rows;
        pages = (int(sites.size()) + capacity - 1) / capacity;
        page = std::clamp(page, 0, pages - 1);
        previous = next = {};
        if (pages > 1) {
            previous = {dock.x, dock.y + rows * (height + gap), width, arrows};
            next = {dock.x + 2 * (width + gap), previous.y, width, arrows};
        }
        const auto active = w.unitQueues(side);
        tiles.clear();
        for (int j = 0; j < capacity && j + page * capacity < int(sites.size()); ++j) {
            const int id = sites[j + page * capacity];
            const auto& b = s.buildings[id];
            auto& tile = tiles.emplace_back();
            tile.site = identify(b);
            tile.area = {dock.x + (j % cols) * (width + gap), dock.y + (j / cols) * (height + gap), width, height};
            tile.icon = w.rules().templates->firstBuildingIconFrame + b.type;
            auto accepts = [&](int type) {
                return w.canProduceAt(side, type, id) && (w.factoryQueues() || primary(type) == id);
            };
            for (const auto& q : active) {
                if (w.factoryQueues() ? q.factory == id : accepts(q.type)) {
                    tile.queue = q;
                    tile.unit = q.type;
                    tile.count = 1;
                    break;
                }
            }
            if (!tile.queue.active)
                for (const auto& h : history_)
                    if (h.site.matches(b)) tile.unit = h.unit;
            auto add = [&](const auto& runs) {
                for (const auto& run : runs) {
                    if (!w.factoryQueues() && !accepts(run.type)) continue;
                    if (run.repeating()) {
                        tile.infinite = true;
                        if (run.type == tile.unit) ++tile.repeats;
                    } else tile.count += run.remaining;
                }
            };
            if (w.factoryQueues()) {
                for (const auto& line : w.factoryLines(side))
                    if (line.factory == id) add(line.runs);
            } else add(s.autoQueue);
            const auto found = std::find_if(options.begin(), options.end(), [&](const auto& o) { return o.type == tile.unit; });
            if (found != options.end() && accepts(tile.unit)) tile.icon = found->iconFrame;
            else tile.unit = -1;
        }
        if (!find(open.id) || !valid(w, side, open)) open = {};
    }

private:
    struct Recent { BuildRingSite site; int unit; };
    std::vector<Recent> history_;
    int owner_ = -1;
    bool separate_ = false;
    std::uint32_t lastTick_ = 0;
};

}  // namespace d2k::render
