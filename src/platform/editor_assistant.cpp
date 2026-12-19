#include "platform/editor_link.hpp"

#include "editor/mcp/encode.hpp"

#include "platform/app_update.hpp"
#include "platform/editor_layout.hpp"
#include "platform/editor_screen.hpp"
#include "platform/mcp_main.hpp"
#include "render/ui_text.hpp"

#include <SDL3/SDL.h>

#include "platform/settings.hpp"
#include "platform/ui.hpp"

#include <filesystem>
#include <fstream>
#include <random>

#if defined(__APPLE__)
#include <mach-o/dyld.h>
#elif defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace d2k::platform {

// The AI assistant in the editor (docs/editor-mcp.md): the tools' host over the editor screen and the dialog.

// The tools' host in the running game: the editor screen's own document, files and Test flow.
class GameToolHost final : public editor::mcp::ToolHost {
public:
    explicit GameToolHost(EditorScreen& s, std::string& last) : s_(s), last_(last) {}
    editor::EditorCore& core() override { return s_.core(); }
    std::vector<editor::mcp::MapEntry> listMaps() override { return s_.mapsForAssistant(); }
    bool openUserMap(const std::string& stem, std::string& err) override { return s_.openUserMapForAssistant(stem, err); }
    bool newMap(int w, int h, const std::string& tileset, bool mission, std::string& err) override {
        return s_.newDocument(w, h, tileset, mission, err);
    }
    bool save(const std::string& title, bool copy, std::string& stem, std::string& err) override {
        if (!s_.save(copy || !title.empty() || s_.packageStem().empty(), title, err)) return false;
        stem = s_.packageStem();
        return true;
    }
    bool live() const override { return true; }
    bool test(std::string& err) override {
        if (s_.requestTest()) return true;
        err = "The map cannot be tested (Check map lists the errors).";
        return false;
    }
    void changed(const std::string& tool, const std::string& summary, bool mission) override {
        // What the assistant just did, in the editor's status line; mission rules show on the Mission tab.
        std::string line = summary.substr(0, summary.find('\n'));
        if (line.size() > 140) line = line.substr(0, 137) + "...";
        s_.core().setMessage(render::trf("AI assistant: %s", line.c_str()));
        if (mission) s_.core().apply({editor::EditorAction::PaletteTab, 0, 3, {}});
        else if (tool == "paint_terrain" || tool == "place_spice") s_.core().apply({editor::EditorAction::PaletteTab, 0, 0, {}});
        s_.assistantChanged();
        last_ = line;
    }
    void finishGenerator() override {
        if (auto* b = s_.generatorBackend()) b->finish();
    }

private:
    EditorScreen& s_;
    std::string& last_;
};

std::unique_ptr<editor::mcp::ToolHost> makeGameToolHost(EditorScreen& s, std::string& lastSummary) {
    return std::make_unique<GameToolHost>(s, lastSummary);
}

std::string executablePath() {
#if defined(__APPLE__)
    char path[4096];
    std::uint32_t n = sizeof path;
    if (_NSGetExecutablePath(path, &n) == 0) {
        std::error_code ec;
        const auto c = std::filesystem::weakly_canonical(path, ec);
        return ec ? std::string(path) : c.string();
    }
    return "d2k";
#elif defined(_WIN32)
    char path[MAX_PATH * 2];
    const DWORD n = GetModuleFileNameA(nullptr, path, DWORD(sizeof path));
    return n > 0 ? std::string(path, n) : std::string("d2k.exe");
#else
    char path[4096];
    const auto n = readlink("/proc/self/exe", path, sizeof path - 1);
    return n > 0 ? std::string(path, std::size_t(n)) : std::string("d2k");
#endif
}

std::string assistantConfigSnippet() {
    return "{\"mcpServers\": {\"opend2k\": {\"command\": " + editor::mcp::quote(executablePath()) + ", \"args\": [\"--mcp\"]}}}";
}

// The "AI assistant" dialog (plain editor UI): the switch, the code, the config to copy, the privacy note.
void EditorScreen::drawAssistantDialog(int outW, int outH) {
    Ui::ModernScope modern(ui_);
    const float s = std::max(1.0f, chromeScale(outW, outH));
    // Same text sizes as the editor's panels (editor_plain_chrome.cpp draw): the chromes restore the global scales
    // after their own draw, and this dialog is drawn after them.
    struct ScaleScope {
        Ui& ui; float text, body;
        ~ScaleScope() { ui.textScale = text; ui.bodyScale = body; }
    } keep{ui_, ui_.textScale, ui_.bodyScale};
    // Astra's styled chrome sizes its text from the workspace scale (its dialogs ~1.15x): follow whichever is larger.
    const float ws = editor_ui::workspace(outW, outH, false).scale;
    ui_.textScale = std::max({1.0f, s * 0.95f, ws * 1.35f});
    ui_.bodyScale = std::max({1.0f, s * 0.9f, ws * 1.15f});
    const float bs = ui_.bodyScale;
    const float grow = bs / std::max(1.0f, s * 0.9f);  // the window widens with the text
    const float bbs = bs / std::max(0.01f, ui_.textScale);  // Ui::button multiplies by ui_.textScale itself
    const float w = std::min(float(outW) - 32, 760 * s * grow), lh = ui_.textHeight(bs) + 6 * s;
    const float h = std::min(float(outH) - 32, std::max(300 * s, aiDialogH_ > 0 ? aiDialogH_ : 440 * s));
    const SDL_FRect r{(float(outW) - w) / 2, (float(outH) - h) / 2, w, h};
    ui_.fill({0, 0, float(outW), float(outH)}, {0, 0, 0, 120});
    ui_.fill(r, {30, 20, 13, 245});
    ui_.outline(r, theme::kEdge, 2);
    float y = r.y + 14 * s;
    const float x = r.x + 18 * s, tw = w - 36 * s;
    ui_.text(render::tr("Connect an AI assistant"), x, y, theme::kTitle, ui_.textScale);
    y += ui_.textHeight(ui_.textScale) + 10 * s;
    y += ui_.wrapped(render::tr("Your own AI assistant (Claude, ChatGPT or any app that speaks MCP) can build maps, terrain and missions "
                                "here while you watch. Every change it makes appears in the editor and Ctrl+Z undoes it."),
                     {x, y, tw, 200 * s}, theme::kText, bs) +
         8 * s;
    const bool on = link_ && link_->enabled();
    const float bh = lh + 8 * s;
    if (ui_.button({x, y, 240 * s, bh}, on ? render::tr("Connection: on") : render::tr("Connection: off"), on ? ButtonStyle::Primary : ButtonStyle::Normal, true, bbs)) {
        std::string err;
        if (link_->setEnabled(!on, err)) {
            settings_.editorAiAssistant = !on;
            settings_.save();
            aiError_.clear();
        } else {
            aiError_ = err;
        }
    }
    if (on) {
        ui_.text(render::trf("Code: %s", (link_->code().substr(0, 3) + " " + link_->code().substr(3)).c_str()), x + 260 * s, y + 4 * s, theme::kTitle,
                 ui_.textScale);
        y += bh + 6 * s;
        const std::string st = link_->paired() ? render::trf("Connected. Requests: %s", std::to_string(link_->requests()).c_str())
                                               : render::trf("Waiting for the assistant (local port %s only).", std::to_string(link_->port()).c_str());
        ui_.text(st, x, y, link_->paired() ? theme::kAccent : theme::kDim, bs);
        y += lh;
        if (!assistantLast_.empty()) {
            ui_.text(ui_.ellipsize(assistantLast_, tw, bs), x, y, theme::kDim, bs);
            y += lh;
        }
    } else {
        y += bh + 6 * s;
    }
    if (!aiError_.empty()) {
        ui_.text(aiError_, x, y, theme::kBad, bs);
        y += lh;
    }
    y += 6 * s;
    y += ui_.wrapped(render::tr("1. Add OpenD2K to your assistant's MCP servers with this configuration (Claude Desktop, Claude Code and "
                                "others use this form):"),
                     {x, y, tw, 200 * s}, theme::kText, bs) +
         4 * s;
    const std::string snippet = assistantConfigSnippet();
    const float snipH = ui_.wrapped(snippet, {x + 8 * s, y + 4 * s, tw - 16 * s, 200 * s}, theme::kAccent, bs, 0, false) + 8 * s;
    ui_.fill({x, y, tw, snipH}, {12, 9, 6, 255});
    ui_.wrapped(snippet, {x + 8 * s, y + 4 * s, tw - 16 * s, snipH}, theme::kAccent, bs);
    y += snipH + 6 * s;
    if (ui_.button({x, y, 220 * s, bh}, render::tr("Copy to clipboard"), ButtonStyle::Normal, true, bbs)) {
        SDL_SetClipboardText(snippet.c_str());
        core_.setMessage(render::tr("Copied the configuration."));
    }
    y += bh + 8 * s;
    y += ui_.wrapped(render::tr("2. Switch the connection on and tell the assistant the code (\"connect to OpenD2K with code ...\"). Without "
                                "the game it works on your user maps folder."),
                     {x, y, tw, 200 * s}, theme::kText, bs) +
         4 * s;
    {
        // Step 2 in one click: the sentence with this session's code (English: every assistant understands it).
        const std::string say = on ? "connect to OpenD2K with code " + link_->code() : std::string();
        if (ui_.button({x, y, 220 * s, bh}, render::tr("Copy to clipboard"), ButtonStyle::Normal, on, bbs) && on) {
            SDL_SetClipboardText(say.c_str());
            core_.setMessage(render::tr("Copied the message for your assistant."));
        }
        if (on) ui_.text(say, x + 232 * s, y + (bh - ui_.textHeight(bs)) / 2, theme::kAccent, bs);
        y += bh + 8 * s;
    }
    y += ui_.wrapped(render::tr("Privacy: what the assistant reads is sent to its company's servers. Original maps and missions (the game's own "
                                "data) are never sent: save a copy first to let the assistant edit it. Previews it gets are plain colour "
                                "maps, not the game's graphics. Only this computer can connect."),
                     {x, y, tw, 400 * s}, theme::kDim, bs);
    aiDialogH_ = (y + 12 * s + bh + 12 * s) - r.y;  // next frame's height: everything fits above the Close button
    if (ui_.button({r.x + w - 140 * s, r.y + h - bh - 12 * s, 122 * s, bh}, render::tr("Close"), ButtonStyle::Primary, true, bbs)) aiDialog_ = false;
}

}  // namespace d2k::platform
