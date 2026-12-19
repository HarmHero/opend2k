#pragma once
// The editor's panels and command mapping are independent of SDL, fonts and map data.
#include "editor/editor_core.hpp"
#include "game/map_policy.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <string_view>

namespace d2k::platform::editor_ui {
using editor::RectF;
using Core = editor::EditorCore;

struct Workspace {
    float scale = 1;
    RectF header, left, right, footer, viewport, palette, overview, issues;

    editor::EditorLayout layout() const {
        editor::EditorLayout out{viewport, overview, {header, left, right, footer}};
        if (issues.h > 0) out.panels.push_back(issues);
        return out;
    }
};

// Reserve the entire centre column for the map. Issues use the lower part of
// that column, so opening the list never hides a brush or its options.
inline Workspace workspace(int width, int height, bool showIssues) {
    const float w = float(std::max(width, 1)), h = float(std::max(height, 1));
    Workspace out;
    out.scale = std::max(.65f, std::min(h / 810.f, w / 1136.f));
    const auto px = [&](float n) { return std::round(out.scale * n); };
    const float top = std::min(px(54), std::floor(h * .14f));
    const float foot = std::min(px(30), std::floor(h * .07f));
    const float side = h - top - foot;
    const float l = std::min(px(229), std::floor(w * .24f)), r = std::min(px(277), std::floor(w * .27f));
    const float mid = w - l - r, tray = showIssues ? std::min(px(168), std::floor(side * .32f)) : 0;
    out.header = {0, 0, w, top};
    out.footer = {0, h - foot, w, foot};
    out.left = {0, top, l, side};
    out.right = {w - r, top, r, side};
    out.viewport = {l, top, mid, side - tray};
    out.issues = {l, top + side - tray, mid, tray};
    const float pad = std::min(px(12), std::floor(r / 12));
    const float oh = std::min(r - pad * 2, std::floor(side * .245f));
    out.overview = {w - r + pad, h - foot - pad - oh, r - 2 * pad, std::max(0.f, oh)};
    out.palette = {w - r, top, r, std::max(0.f, out.overview.y - top - px(46))};
    return out;
}

inline editor::EditorAction::Kind command(editor::ItemId id) {
    using A = editor::EditorAction;
    switch (id) {
    case Core::kBtnNew:
        return A::New;
    case Core::kBtnOpen:
        return A::Open;
    case Core::kBtnSave:
        return A::Save;
    case Core::kBtnSaveCopy:
        return A::SaveCopy;
    case Core::kBtnUndo:
        return A::Undo;
    case Core::kBtnRedo:
        return A::Redo;
    case Core::kBtnValidate:
        return A::Validate;
    case Core::kBtnTest:
        return A::Test;
    case Core::kBtnClose:
        return A::Close;
    case Core::kBtnGenerate:
        return A::Generate;
    case Core::kBtnAiAssistant:  // (docs/editor-mcp.md: the platform's dialog)
        return A::AiAssistant;
    default:
        return A::None;
    }
}

inline editor::ItemId dialogCancel(const editor::Dialog& d) {
    for (const auto& b : d.buttons)
        if (b.id == Core::kBtnCancel && b.enabled) return b.id;
    return 0;
}

inline int integer(const editor::Field& f, std::string_view text) {
    if (text.empty() || f.hi < f.lo) return f.value;
    int n = 0;
    const auto end = text.data() + text.size();
    const auto read = std::from_chars(text.data(), end, n);
    return read.ec == std::errc() && read.ptr == end ? std::clamp(n, f.lo, f.hi) : f.value;
}

enum class MapClass { Classic, Extended, Experimental, Invalid };

inline MapClass mapClass(const editor::Dialog& d, editor::ItemId active = 0, std::string_view input = {}) {
    if (d.kind != editor::Dialog::NewMap) return MapClass::Classic;
    auto value = [&](editor::ItemId id) {
        for (const auto& f : d.fields)
            if (f.id == id) return id == active ? integer(f, input) : f.value;
        return 0;
    };
    const auto kind = game::mapClassOf(value(Core::kFieldNewWidth), value(Core::kFieldNewHeight));
    if (kind == game::MapClass::Original) return MapClass::Classic;
    if (kind == game::MapClass::Byte) return MapClass::Extended;
    return value(Core::kFieldNewKind) == 0 ? MapClass::Experimental : MapClass::Invalid;
}

inline editor::ItemId dialogAccept(const editor::Dialog& d) {
    if (d.buttons.empty() || mapClass(d) == MapClass::Invalid) return 0;
    const auto& b = d.buttons.front();
    return b.enabled && b.id != Core::kBtnDiscard ? b.id : 0;
}

// Allow an initial fit below the normal zoom range. Pixel-aligned maps
// step by whole pixels once the view reaches 1:1, even for a single notch.
inline float zoom(float current, float factor, bool enhanced, float fit = 1.f) {
    float z = current * factor;
    if (!enhanced && z >= 1.f) {
        z = std::round(z);
        if (factor > 1.f && current >= 1) z = std::max(z, std::floor(current) + 1);
        if (factor < 1.f && current > 1) z = std::min(z, std::ceil(current) - 1);
    }
    return std::clamp(z, std::min(fit, .125f), 4.f);
}

// Substitute only the slots in the translated format. Map names can themselves
// contain percent signs, including the two characters "%s".
inline std::string substitute(std::string_view pattern, const std::vector<std::string>& values) {
    std::string out;
    for (const auto& v : values) {
        const auto i = pattern.find("%s");
        if (i == std::string_view::npos) break;
        out += pattern.substr(0, i);
        out += v;
        pattern.remove_prefix(i + 2);
    }
    out += pattern;
    return out;
}
}  // namespace d2k::platform::editor_ui
