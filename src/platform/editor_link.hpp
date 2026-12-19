#pragma once
// The editor's live link for AI assistants (docs/editor-mcp.md): while the editor is open and the player has switched
// on "AI assistant" (Settings::editorAiAssistant, off by default), the game listens on 127.0.0.1 (port written to
// <prefPath>/editor-link.txt) and shows a 6-digit pairing code. `d2k --mcp` connects, sends the code the player gave
// the assistant, then forwards MCP tools/call lines; each is applied on the main thread between frames (at most one
// per frame, so every step is drawn) through the tools' host - in the game the editor's own actions and history, so
// Ctrl+Z undoes it. No SDL here (tests drive it with the headless host: tests/mcp_test.cpp).

#include "editor/mcp/server.hpp"
#include "net/local_link.hpp"

#include <functional>
#include <memory>
#include <string>

namespace d2k::platform {

class EditorLink {
public:
    // `linkFile` = where the port is written while listening ("" = nowhere).
    EditorLink(std::unique_ptr<editor::mcp::ToolHost> host, std::string linkFile, std::string version);
    ~EditorLink();
    // Opens / closes the listener (a new code each time it opens). False + err when no local port is free.
    bool setEnabled(bool on, std::string& err);
    bool enabled() const { return listener_.isOpen(); }
    const std::string& code() const { return code_; }
    std::uint16_t port() const { return listener_.port(); }
    bool paired() const { return paired_ && listener_.connected(); }
    int requests() const { return requests_; }
    // Once per frame (main thread): accepts, pairs, applies at most one queued request. True when one was applied.
    bool poll();
    std::function<void()> onPaired;
    editor::mcp::ToolHost& host() { return *host_; }
    // Tests: a fixed code.
    void setCodeForTests(std::string c) { code_ = std::move(c); }

private:
    std::unique_ptr<editor::mcp::ToolHost> host_;
    std::unique_ptr<editor::mcp::EditorTools> tools_;
    std::unique_ptr<editor::mcp::Server> server_;
    net::LinkListener listener_;
    std::string linkFile_;
    std::vector<std::string> queue_;
    std::string code_;
    bool paired_ = false;
    int failures_ = 0, requests_ = 0;
};

// A new random 6-digit code.
std::string newPairingCode();

}  // namespace d2k::platform
