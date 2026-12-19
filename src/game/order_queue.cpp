// Shift-queued orders (NOT ORIGINAL; the 1998 game has one order per unit). With Modern controls the
// player holds Shift while giving an order (right click, A + click, the minimap): the order is appended
// to each selected unit's own list instead of replacing what the unit does. A unit runs its list in
// turn: when it has finished (state Idle or Guarding, and no attack-move under way) it starts the next
// step, as if the player had given that order then. An ordinary order to the unit clears its list.
// (LongJohnNova and CTLN7, Discord #suggestions; DaveKing12345, GitHub #97.)
//
// Everything is order-driven: the frontend sends Order::QueueOrder (World::queueOrdersSince turns the
// unit orders of a Shift click into it), executed at the start of a tick like every order, so the lists
// go through the multiplayer order stream and replays unchanged. The lists are saved and hashed
// (World::orderQueue_, a marked save tail present only when a list exists). Steps run through the
// ordinary processOrder, so every rule of the order itself is the original's. Nothing here runs while no
// unit has a list: games that never use it are unchanged (same simulation, same bytes).

#include "game/world.hpp"

#include <algorithm>

namespace d2k::game {

bool World::queueableOrder(int kind) {
    switch (kind) {
    case Order::Move:
    case Order::AttackUnit:
    case Order::AttackBuilding:
    case Order::AttackTile:
    case Order::AttackMove:
    case Order::Guard:
    case Order::DockRefinery:
    case Order::RepairUnit:
    case Order::Deploy: return true;
    default: return false;
    }
}

int World::queueOrdersSince(std::size_t from) {
    int n = 0;
    for (std::size_t i = from; i < orders_.size(); ++i) {
        Order& o = orders_[i];
        if (!queueableOrder(o.kind)) continue;
        o.payload = {static_cast<std::uint8_t>(o.kind)};
        o.kind = Order::QueueOrder;
        ++n;
    }
    return n;
}

int World::queuedOrderCount(int side, int unitIndex) const {
    return static_cast<int>(std::count_if(orderQueue_.begin(), orderQueue_.end(), [&](const QueuedOrder& q) {
        return q.side == side && q.unit == unitIndex;
    }));
}

void World::cancelQueuedOrders(int side, int unitIndex) {
    std::erase_if(orderQueue_, [&](const QueuedOrder& q) { return q.side == side && q.unit == unitIndex; });
}

void World::processQueueOrder(const Order& o) {
    if (o.payload.size() != 1 || !queueableOrder(o.payload[0])) return;
    const Unit* u = unit(o.side, o.unitIndex);
    if (!u || !u->alive || u->state == UnitState::Dead) return;
    const Order step{static_cast<Order::Kind>(o.payload[0]), o.side, o.unitIndex, o.x, o.y, o.targetSide, o.targetIndex};
    if (mp_.active && !orderAllowed(step)) return;  // (e.g. attack-move off in the lobby)
    if ((step.kind == Order::Move || step.kind == Order::AttackTile || step.kind == Order::AttackMove) && !inBounds(o.x, o.y))
        return;
    if (queuedOrderCount(o.side, o.unitIndex) >= kMaxQueuedOrders) return;
    QueuedOrder q;
    q.side = o.side;
    q.unit = o.unitIndex;
    q.type = u->type;
    q.kind = step.kind;
    q.x = o.x;
    q.y = o.y;
    q.targetSide = o.targetSide;
    q.targetIndex = o.targetIndex;
    orderQueue_.push_back(q);
}

// After the tick's orders: every unit with a list that has finished its current order starts the next
// step (one step per unit and tick). A unit that died or whose slot was reused loses its list.
void World::updateOrderQueues() {
    if (orderQueue_.empty()) return;
    std::vector<std::pair<int, int>> seen;  // units whose head step was looked at this tick
    for (std::size_t i = 0; i < orderQueue_.size();) {
        const QueuedOrder q = orderQueue_[i];
        const std::pair<int, int> key{q.side, q.unit};
        if (std::find(seen.begin(), seen.end(), key) != seen.end()) {
            ++i;
            continue;
        }
        seen.push_back(key);
        const Unit* u = unit(q.side, q.unit);
        if (!u || !u->alive || u->state == UnitState::Dead || u->type != q.type) {
            cancelQueuedOrders(q.side, q.unit);  // (all of its entries are at i or later)
            continue;
        }
        const bool ready = (u->state == UnitState::Idle || u->state == UnitState::Guarding) &&
                           (attackMoves_.empty() || !isAttackMoving(q.side, q.unit));
        if (!ready) {
            ++i;
            continue;
        }
        orderQueue_.erase(orderQueue_.begin() + static_cast<std::ptrdiff_t>(i));
        // A target that is gone (killed while the unit was busy): the step is dropped (next tick: the next one).
        if ((q.kind == Order::AttackUnit && !unit(q.targetSide, q.targetIndex)) ||
            (q.kind == Order::AttackBuilding && !building(q.targetSide, q.targetIndex)))
            continue;
        dispatchingQueue_ = true;
        processOrder({static_cast<Order::Kind>(q.kind), q.side, q.unit, q.x, q.y, q.targetSide, q.targetIndex});
        dispatchingQueue_ = false;
    }
}

}  // namespace d2k::game
