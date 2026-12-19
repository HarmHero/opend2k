#pragma once

#include <SDL3/SDL_keycode.h>

namespace d2k::platform {

enum class UnitClick { One, Ten, Cycle, Cancel, RemoveOne, Toggle };
enum class YardClick { Pick, One, Ten, Remove, Cancel };

// Touch popups and gamepad rings have an explicit infinite-order option.
// A shortcut to repeat the previous purchase always sends a plain click.
struct BuildInput {
    SDL_Keymod mod = SDL_KMOD_NONE;
    bool deviceMenu = false;

    constexpr YardClick yard(bool extended, bool right, bool held, bool pending) const {
        if (right) return pending ? YardClick::Remove : YardClick::Cancel;
        if (!extended || held) return YardClick::Pick;
        return (mod & SDL_KMOD_SHIFT) ? YardClick::Ten : YardClick::One;
    }

    constexpr int waitingToRemove(int count) const {
        return count > 0 && (deviceMenu || (mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI))) ? 1 : count;
    }

    constexpr UnitClick unit(bool right) const {
        if (right) {
            if (mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) return UnitClick::RemoveOne;
            return deviceMenu ? UnitClick::Toggle : UnitClick::Cancel;
        }
        // Some window managers capture Alt + mouse for moving windows.
        const bool alternate = (mod & SDL_KMOD_CTRL) && (mod & SDL_KMOD_SHIFT);
        if (!deviceMenu && ((mod & SDL_KMOD_ALT) || alternate)) return UnitClick::Cycle;
        return (mod & SDL_KMOD_SHIFT) ? UnitClick::Ten : UnitClick::One;
    }
};

}  // namespace d2k::platform
