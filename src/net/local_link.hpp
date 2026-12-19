#pragma once
// The editor's live link for AI assistants (docs/editor-mcp.md): a TCP stream on 127.0.0.1 only, one line of text per
// message. The game listens (non-blocking, polled once per frame from the main thread: no threads); `d2k --mcp`
// connects and forwards the assistant's requests. Pairing (the code shown in the editor) is the callers' business.

#include <cstdint>
#include <string>
#include <vector>

namespace d2k::net {

constexpr std::uint16_t kEditorLinkPort = 47231;  // the default; the next 9 ports are tried when it is taken
constexpr int kEditorLinkPorts = 10;

class LinkListener {
public:
    ~LinkListener() { close(); }
    // Listens on 127.0.0.1 at the first free port of [port, port + tries). False + err when none.
    bool open(std::uint16_t port, int tries, std::string& err);
    void close();
    bool isOpen() const { return listen_ >= 0; }
    std::uint16_t port() const { return port_; }
    bool connected() const { return client_ >= 0; }
    // Accepts a waiting client (one at a time: a second one is refused while the first stays), reads what arrived and
    // returns complete lines. `newClient` is set when a client connected during this call.
    std::vector<std::string> poll(bool* newClient = nullptr);
    void send(const std::string& line);  // appends '\n'; blocking writes with a short timeout
    void dropClient();

private:
    std::intptr_t listen_ = -1, client_ = -1;
    std::uint16_t port_ = 0;
    std::string buf_;
};

class LinkClient {
public:
    ~LinkClient() { close(); }
    bool connect(std::uint16_t port, std::string& err);
    void close();
    bool isOpen() const { return sock_ >= 0; }
    bool sendLine(const std::string& line);
    // One line (without '\n'); false on a closed link or after `timeoutMs`.
    bool readLine(std::string& line, int timeoutMs);

private:
    std::intptr_t sock_ = -1;
    std::string buf_;
};

}  // namespace d2k::net
