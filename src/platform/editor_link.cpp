#include "platform/editor_link.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <random>

namespace d2k::platform {

std::string newPairingCode() {
    std::random_device rd;
    std::string s;
    for (int i = 0; i < 6; ++i) s.push_back(char('0' + rd() % 10));
    return s;
}

EditorLink::EditorLink(std::unique_ptr<editor::mcp::ToolHost> host, std::string linkFile, std::string version)
    : host_(std::move(host)), linkFile_(std::move(linkFile)) {
    tools_ = std::make_unique<editor::mcp::EditorTools>(*host_);
    server_ = std::make_unique<editor::mcp::Server>(*tools_, false);
    server_->version = std::move(version);
}

EditorLink::~EditorLink() {
    std::string err;
    setEnabled(false, err);
}

bool EditorLink::setEnabled(bool on, std::string& err) {
    if (!on) {
        if (listener_.isOpen() && !linkFile_.empty()) {
            std::error_code ec;
            std::filesystem::remove(linkFile_, ec);
        }
        listener_.close();
        paired_ = false;
        queue_.clear();
        code_.clear();
        return true;
    }
    if (listener_.isOpen()) return true;
    if (!listener_.open(net::kEditorLinkPort, net::kEditorLinkPorts, err)) return false;
    code_ = newPairingCode();
    // Scripted runs only (docs/editor-mcp.md "Testing"): a fixed code from the environment.
    if (const char* c = std::getenv("D2K_EDITOR_LINK_CODE"); c && std::strlen(c) == 6) code_ = c;
    paired_ = false;
    failures_ = 0;
    if (!linkFile_.empty()) {
        std::ofstream f(linkFile_, std::ios::binary | std::ios::trunc);
        f << "# OpenD2K editor live link for AI assistants (docs/editor-mcp.md). The pairing code is shown in the game only.\n"
          << "port=" << listener_.port() << "\n";
    }
    std::fprintf(stderr, "Editor AI assistant link: listening on 127.0.0.1:%u\n", unsigned(listener_.port()));
    return true;
}

bool EditorLink::poll() {
    if (!listener_.isOpen()) return false;
    bool fresh = false;
    for (std::string& l : listener_.poll(&fresh)) queue_.push_back(std::move(l));
    if (fresh) paired_ = false;
    if (!listener_.connected()) {
        paired_ = false;
        queue_.clear();
        return false;
    }
    if (queue_.empty()) return false;
    std::string line = std::move(queue_.front());
    queue_.erase(queue_.begin());
    if (!paired_) {
        // The first line must be {"hello":"<code>"}.
        formats::json::Value v;
        std::string e;
        const bool ok = !code_.empty() && formats::json::parse(line, v, e) && formats::json::str(v, "hello") == code_;
        listener_.send(ok ? "{\"ok\":true}" : "{\"ok\":false}");
        if (ok) {
            paired_ = true;
            if (onPaired) onPaired();
        } else {
            listener_.dropClient();
            queue_.clear();
            if (++failures_ >= 5) code_ = newPairingCode(), failures_ = 0;  // guessing: a new code after 5 wrong ones
        }
        return false;
    }
    ++requests_;
    const std::string out = server_->handle(line);
    if (!out.empty()) listener_.send(out);
    return true;
}

}  // namespace d2k::platform
