#pragma once
#include "editor/ui_model.hpp"
#include "platform/ui.hpp"

namespace d2k::platform {
// All of the artwork for editor commands is vector geometry.
void editorSymbol(Ui& ui, const SDL_FRect& box, editor::Symbol symbol, Colour ink, bool saveCopy = false);
}  // namespace d2k::platform
