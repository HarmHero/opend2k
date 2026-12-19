#include "render/target_lines.hpp"

#include "game/world.hpp"

#include <algorithm>
#include <cmath>

namespace d2k::render {

using game::UnitState;
using Order = game::World::Order;

namespace {

const game::Unit* unitOf(const game::World& w, int side, int index) {
    if (side < 0 || side >= int(w.sides().size())) return nullptr;
    const auto& units = w.sides()[std::size_t(side)].units;
    if (index < 0 || index >= int(units.size()) || !units[std::size_t(index)].alive) return nullptr;
    return &units[std::size_t(index)];
}

const game::Building* buildingOf(const game::World& w, int side, int index) {
    if (side < 0 || side >= int(w.sides().size())) return nullptr;
    const auto& b = w.sides()[std::size_t(side)].buildings;
    if (index < 0 || index >= int(b.size()) || !b[std::size_t(index)].alive) return nullptr;
    return &b[std::size_t(index)];
}

bool unitPoint(const game::World& w, int side, int index, int viewer, float& x, float& y) {
    const game::Unit* u = unitOf(w, side, index);
    if (!u || !u->alive || u->state == UnitState::Dead) return false;
    if (side != viewer && (u->flags & game::unit_flags::kCloaked) && w.diplomacy(viewer, side) != 0) return false;
    x = float(game::fixToPixel(u->posX));
    y = float(game::fixToPixel(u->posY));
    return true;
}

bool buildingPoint(const game::World& w, int side, int index, float& x, float& y) {
    const game::Building* b = buildingOf(w, side, index);
    if (!b || !b->alive) return false;
    const auto& t = w.rules().templates->bin.buildings[b->type];
    x = float(game::fixToPixel(b->posX)) + t.artWidth / 2.0f;
    y = float(game::fixToPixel(b->posY)) - t.artHeight / 2.0f;
    return true;
}

float tileCentre(int t) { return t * 32.0f + 16.0f; }

SDL_FColor kindColour(int kind, float a) {
    switch (kind) {
    case kLineAttack: return {1.0f, 0.30f, 0.22f, a};
    case kLineAttackMove: return {1.0f, 0.58f, 0.12f, a};
    case kLineHarvest: return {1.0f, 0.86f, 0.25f, a};
    case kLineRepair: return {0.35f, 0.70f, 1.0f, a};
    case kLineDeploy: return {0.95f, 0.95f, 0.95f, a};
    default: return {0.45f, 1.0f, 0.45f, a};
    }
}

// A line of width wpx between two screen points (two triangles).
void thickLine(SDL_Renderer* r, float x0, float y0, float x1, float y1, float wpx, SDL_FColor c) {
    const float dx = x1 - x0, dy = y1 - y0, len = std::sqrt(dx * dx + dy * dy);
    if (len < 0.5f) return;
    const float nx = -dy / len * wpx * 0.5f, ny = dx / len * wpx * 0.5f;
    SDL_Vertex v[4] = {{{x0 + nx, y0 + ny}, c, {0, 0}}, {{x1 + nx, y1 + ny}, c, {0, 0}},
                       {{x1 - nx, y1 - ny}, c, {0, 0}}, {{x0 - nx, y0 - ny}, c, {0, 0}}};
    const int idx[6] = {0, 1, 2, 0, 2, 3};
    SDL_RenderGeometry(r, nullptr, v, 4, idx, 6);
}

// A small diamond (waypoint marker) at a screen point.
void diamond(SDL_Renderer* r, float x, float y, float rad, SDL_FColor c) {
    SDL_Vertex v[4] = {{{x, y - rad}, c, {0, 0}}, {{x + rad, y}, c, {0, 0}}, {{x, y + rad}, c, {0, 0}}, {{x - rad, y}, c, {0, 0}}};
    const int idx[6] = {0, 1, 2, 0, 2, 3};
    SDL_RenderGeometry(r, nullptr, v, 4, idx, 6);
}

}  // namespace

std::vector<TargetLinePoint> targetLinePath(const game::World& w, int side, int unitIndex) {
    std::vector<TargetLinePoint> out;
    const game::Unit* u = unitOf(w, side, unitIndex);
    if (!u || !u->alive || u->state == UnitState::Dead) return out;
    const int viewer = w.viewSide();
    out.push_back({float(game::fixToPixel(u->posX)), float(game::fixToPixel(u->posY)), kLineMove, false});
    // What it does now (from the unit's own state; an attack-move from World::attackMoves).
    float x = 0, y = 0;
    bool attackMoving = false;
    for (const game::AttackMove& m : w.attackMoves())
        if (m.side == side && m.unit == unitIndex) {
            out.push_back({tileCentre(m.destX), tileCentre(m.destY), kLineAttackMove, true});
            attackMoving = true;
            break;
        }
    switch (u->state) {
    case UnitState::Moving:
    case UnitState::MovingAway:
    case UnitState::AttackingTileOnRoute:
        if (!attackMoving && (u->targetX != u->blockFromX || u->targetY != u->blockFromY))
            out.push_back({tileCentre(u->targetX), tileCentre(u->targetY), kLineMove, true});
        break;
    case UnitState::AttackingUnit:
        if (unitPoint(w, u->enemySide, u->enemyIndex, viewer, x, y)) out.push_back({x, y, kLineAttack, false});
        break;
    case UnitState::AttackingBuilding:
        if (buildingPoint(w, u->enemySide, u->enemyIndex, x, y)) out.push_back({x, y, kLineAttack, false});
        break;
    case UnitState::AttackingTile: out.push_back({tileCentre(u->targetX), tileCentre(u->targetY), kLineAttack, true}); break;
    case UnitState::MovingToRefinery:
        if (u->refineryIndex >= 0 && buildingPoint(w, side, u->refineryIndex, x, y)) out.push_back({x, y, kLineHarvest, false});
        break;
    case UnitState::MovingToRepairPad:
        if (u->repairPadIndex >= 0 && buildingPoint(w, side, u->repairPadIndex, x, y)) out.push_back({x, y, kLineRepair, false});
        break;
    default: break;
    }
    // The Shift-queued steps, in order.
    for (const game::QueuedOrder& q : w.queuedOrders()) {
        if (q.side != side || q.unit != unitIndex) continue;
        switch (q.kind) {
        case Order::Move: out.push_back({tileCentre(q.x), tileCentre(q.y), kLineMove, true}); break;
        case Order::AttackMove: out.push_back({tileCentre(q.x), tileCentre(q.y), kLineAttackMove, true}); break;
        case Order::AttackTile: out.push_back({tileCentre(q.x), tileCentre(q.y), kLineAttack, true}); break;
        case Order::AttackUnit:
            if (unitPoint(w, q.targetSide, q.targetIndex, viewer, x, y)) out.push_back({x, y, kLineAttack, true});
            break;
        case Order::AttackBuilding:
            if (buildingPoint(w, q.targetSide, q.targetIndex, x, y)) out.push_back({x, y, kLineAttack, true});
            break;
        case Order::DockRefinery:
            if (q.targetIndex >= 0 && buildingPoint(w, side, q.targetIndex, x, y)) out.push_back({x, y, kLineHarvest, true});
            break;
        case Order::RepairUnit:
            if (q.targetIndex >= 0 && buildingPoint(w, side, q.targetIndex, x, y)) out.push_back({x, y, kLineRepair, true});
            break;
        case Order::Deploy:  // where it deploys: a white marker on the previous point
            out.push_back({out.back().x, out.back().y, kLineDeploy, true});
            break;
        default: break;  // (Guard: where it stands then - no new point)
        }
    }
    return out;
}

void drawTargetLines(SDL_Renderer* r, const game::World& w, int side, float currentAlpha, float queueAlpha, float scale,
                     const std::function<bool(float, float, float&, float&)>& project) {
    if (currentAlpha <= 0 && queueAlpha <= 0) return;
    if (side < 0 || side >= int(w.sides().size())) return;
    const game::Side& s = w.sides()[std::size_t(side)];
    SDL_BlendMode prev;
    SDL_GetRenderDrawBlendMode(r, &prev);
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    const float lw = std::clamp(1.6f * scale, 1.2f, 4.0f), mk = std::clamp(3.2f * scale, 2.5f, 7.0f);
    int drawn = 0;
    for (int i = s.firstUnit; i != -1 && drawn < 256; i = s.nextObject(i)) {
        const game::Unit& u = s.units[std::size_t(i)];
        if (!u.selected || !u.alive) continue;
        const bool hasList = w.queuedOrderCount(side, i) > 0;
        const float a = hasList ? std::max(queueAlpha, currentAlpha) : currentAlpha;
        if (a <= 0) continue;
        const std::vector<TargetLinePoint> path = targetLinePath(w, side, i);
        if (path.size() < 2) continue;
        ++drawn;
        std::vector<SDL_FPoint> sp(path.size());
        std::vector<bool> ok(path.size());
        for (std::size_t k = 0; k < path.size(); ++k) ok[k] = project(path[k].x, path[k].y, sp[k].x, sp[k].y);
        for (std::size_t k = 1; k < path.size(); ++k) {
            if (!ok[k - 1] || !ok[k]) continue;
            // Later steps a little fainter, so the order reads from the unit outwards.
            const float ak = a * (k == 1 ? 0.85f : 0.65f);
            thickLine(r, sp[k - 1].x + 1, sp[k - 1].y + 1, sp[k].x + 1, sp[k].y + 1, lw + 1.0f, SDL_FColor{0, 0, 0, 0.45f * ak});
            thickLine(r, sp[k - 1].x, sp[k - 1].y, sp[k].x, sp[k].y, lw, kindColour(path[k].kind, ak));
        }
        for (std::size_t k = 1; k < path.size(); ++k) {
            if (!ok[k] || !path[k].marker) continue;
            diamond(r, sp[k].x + 1, sp[k].y + 1, mk + 1.0f, SDL_FColor{0, 0, 0, 0.5f * a});
            diamond(r, sp[k].x, sp[k].y, mk, kindColour(path[k].kind, 0.95f * a));
        }
    }
    SDL_SetRenderDrawBlendMode(r, prev);
}

}  // namespace d2k::render
