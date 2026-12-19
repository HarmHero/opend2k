#pragma once

#include "platform/start_positions.hpp"
#include "platform/ui.hpp"
#include "render/map_preview.hpp"

#include <span>
#include <string>
#include <vector>

namespace d2k::platform::setup_ui {
using Swatches = std::array<Colour, 8>;

// The same two rows in solo and hosted games. Keep a custom value from
// the Original menu's 0..10 slider until the owner actually changes it.
std::vector<std::string> startKitNames();
struct StartingUnits {
    explicit StartingUnits(int current);
    int index = 0;
    std::vector<std::string> labels;
    int count() const { return amounts[std::size_t(index)]; }

private:
    std::vector<int> amounts{0, 3, 5, 10};
};

Colour swatch(int colour);
void badge(Ui& ui, const SDL_FRect& box, int house);
int nextBudget(int credits);
void centred(Ui& ui, const SDL_FRect& box, const std::string& label, float scale, Colour colour);
// Only large maps reserve a title strip. Return the exact terrain and pin hit area.
SDL_FRect overviewArea(Ui& ui, const SDL_FRect& area, int width, int height, float scale);
void mapNotice(Ui& ui, const SDL_FRect& area, const std::string& reason, float scale);
bool flagMap(Ui& ui, const render::MapPreview& preview, const SDL_FRect& area, float targetSize, StartPicks& seats, const Swatches& colours,
             int row);
struct Seat {
    std::string name;
    int house = -1;
    bool editable = false;
};
bool chooseOnMap(Ui& ui, const render::MapPreview& preview, const SDL_FRect& area, float unit, float textScale, StartPicks& picks,
                 const Swatches& colours, int& row, std::span<const Seat> players, float& scroll, bool& open);
void numberedMap(Ui& ui, const render::MapPreview& preview, const SDL_FRect& area, float targetSize);
}  // namespace d2k::platform::setup_ui
