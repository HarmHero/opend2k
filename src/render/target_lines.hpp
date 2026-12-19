#pragma once
// Target lines (NOT ORIGINAL; Enhanced / 3D presentation, Settings::targetLines): for the selected units of a
// side, a line from each unit to what it is doing now (its move target, the unit / building it attacks, its
// attack-move destination) and on through its Shift-queued steps (game/order_queue.cpp), with a marker at each
// waypoint. Green = move, red = attack, orange = attack-move, yellow = harvest / refinery, blue = repair pad.
// Render only: reads the World, never changes it. (LongJohnNova / CTLN7, Discord; DaveKing12345, GitHub #97.)
#include <SDL3/SDL.h>

#include <functional>
#include <vector>

namespace d2k::game {
class World;
}

namespace d2k::render {

struct TargetLinePoint {
    float x = 0, y = 0;    // world pixels
    int kind = 0;          // TargetLineKind
    bool marker = true;    // draw a waypoint marker here
};
enum TargetLineKind { kLineMove, kLineAttack, kLineAttackMove, kLineHarvest, kLineRepair, kLineDeploy };

// The path of one unit: its position first, then its current target (if any), then its queued steps.
// Pure (no SDL calls): game_test checks it.
std::vector<TargetLinePoint> targetLinePath(const game::World& w, int side, int unitIndex);

// Draws the lines of the selected units of `side`. currentAlpha: the lines of units without a list (their current
// order only; 0 = not drawn); queueAlpha: the lines of units with a list. `project` maps world pixels to screen.
void drawTargetLines(SDL_Renderer* r, const game::World& w, int side, float currentAlpha, float queueAlpha, float scale,
                     const std::function<bool(float, float, float&, float&)>& project);

}  // namespace d2k::render
