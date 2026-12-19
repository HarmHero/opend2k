// The editor's local live link (net/local_link.hpp). Sockets: 127.0.0.1 only.

#include "net/local_link.hpp"

#include <chrono>
#include <cstring>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
using Sock = SOCKET;
static bool startNet() {
    static const bool ok = [] {
        WSADATA d;
        return WSAStartup(MAKEWORD(2, 2), &d) == 0;
    }();
    return ok;
}
static void closeSock(std::intptr_t s) { closesocket(static_cast<Sock>(s)); }
static bool setNonBlocking(Sock s) {
    u_long on = 1;
    return ioctlsocket(s, FIONBIO, &on) == 0;
}
static bool wouldBlockNow() { return WSAGetLastError() == WSAEWOULDBLOCK; }
static constexpr int kNoSignal = 0;
#else
#include <arpa/inet.h>
#include <cerrno>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
using Sock = int;
static bool startNet() { return true; }
static void closeSock(std::intptr_t s) { ::close(static_cast<int>(s)); }
static bool setNonBlocking(Sock s) {
    const int f = fcntl(s, F_GETFL, 0);
    return f >= 0 && fcntl(s, F_SETFL, f | O_NONBLOCK) == 0;
}
static bool wouldBlockNow() { return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR; }
#ifdef MSG_NOSIGNAL
static constexpr int kNoSignal = MSG_NOSIGNAL;
#else
static constexpr int kNoSignal = 0;
#endif
#endif

namespace d2k::net {

namespace {
sockaddr_in loopback(std::uint16_t port) {
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_port = htons(port);
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    return a;
}
void noSigPipe(Sock s) {
#ifdef SO_NOSIGPIPE
    int one = 1;
    setsockopt(s, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof one);
#else
    (void)s;
#endif
}
// Blocking send of all bytes, giving up after ~2 s of a full buffer (non-blocking sockets).
bool sendAll(std::intptr_t s, const std::string& data) {
    std::size_t at = 0;
    const auto t0 = std::chrono::steady_clock::now();
    while (at < data.size()) {
        const auto n = ::send(static_cast<Sock>(s), data.data() + at, static_cast<int>(data.size() - at), kNoSignal);
        if (n > 0) {
            at += std::size_t(n);
            continue;
        }
        if (n < 0 && wouldBlockNow() && std::chrono::steady_clock::now() - t0 < std::chrono::seconds(2)) {
#ifdef _WIN32
            Sleep(1);
#else
            pollfd p{static_cast<int>(s), POLLOUT, 0};
            ::poll(&p, 1, 10);
#endif
            continue;
        }
        return false;
    }
    return true;
}
}  // namespace

bool LinkListener::open(std::uint16_t port, int tries, std::string& err) {
    close();
    if (!startNet()) {
        err = "networking is not available";
        return false;
    }
    for (int i = 0; i < tries; ++i) {
        const Sock s = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (s == static_cast<Sock>(-1)) continue;
        const sockaddr_in a = loopback(std::uint16_t(port + i));
#ifndef _WIN32
        int one = 1;  // (a quick restart: the old connection's TIME_WAIT must not take the port; Windows: never, it shares)
        setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
#endif
        if (::bind(s, reinterpret_cast<const sockaddr*>(&a), sizeof a) == 0 && ::listen(s, 2) == 0 && setNonBlocking(s)) {
            listen_ = static_cast<std::intptr_t>(s);
            port_ = std::uint16_t(port + i);
            return true;
        }
        closeSock(static_cast<std::intptr_t>(s));
    }
    err = "no free local port in " + std::to_string(port) + ".." + std::to_string(port + tries - 1);
    return false;
}

void LinkListener::dropClient() {
    if (client_ >= 0) closeSock(client_);
    client_ = -1;
    buf_.clear();
}

void LinkListener::close() {
    dropClient();
    if (listen_ >= 0) closeSock(listen_);
    listen_ = -1;
    port_ = 0;
}

std::vector<std::string> LinkListener::poll(bool* newClient) {
    std::vector<std::string> lines;
    if (newClient) *newClient = false;
    if (listen_ < 0) return lines;
    for (;;) {  // accept (a second client is closed at once)
        sockaddr_in from{};
        socklen_t len = sizeof from;
        const Sock c = ::accept(static_cast<Sock>(listen_), reinterpret_cast<sockaddr*>(&from), &len);
        if (c == static_cast<Sock>(-1)) break;
        if (client_ >= 0 || ntohl(from.sin_addr.s_addr) != INADDR_LOOPBACK) {
            closeSock(static_cast<std::intptr_t>(c));
            continue;
        }
        setNonBlocking(c);
        noSigPipe(c);
        client_ = static_cast<std::intptr_t>(c);
        buf_.clear();
        if (newClient) *newClient = true;
    }
    if (client_ < 0) return lines;
    char tmp[16384];
    for (;;) {
        const auto n = ::recv(static_cast<Sock>(client_), tmp, sizeof tmp, 0);
        if (n > 0) {
            buf_.append(tmp, std::size_t(n));
            if (buf_.size() > (8u << 20)) {  // a runaway client
                dropClient();
                return lines;
            }
            continue;
        }
        if (n == 0 || !wouldBlockNow()) {  // closed
            dropClient();
            return lines;
        }
        break;
    }
    for (std::size_t nl; (nl = buf_.find('\n')) != std::string::npos;) {
        std::string l = buf_.substr(0, nl);
        if (!l.empty() && l.back() == '\r') l.pop_back();
        buf_.erase(0, nl + 1);
        lines.push_back(std::move(l));
    }
    return lines;
}

void LinkListener::send(const std::string& line) {
    if (client_ < 0) return;
    if (!sendAll(client_, line + "\n")) dropClient();
}

bool LinkClient::connect(std::uint16_t port, std::string& err) {
    close();
    if (!startNet()) {
        err = "networking is not available";
        return false;
    }
    const Sock s = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == static_cast<Sock>(-1)) {
        err = "no socket";
        return false;
    }
    const sockaddr_in a = loopback(port);
    if (::connect(s, reinterpret_cast<const sockaddr*>(&a), sizeof a) != 0) {
        closeSock(static_cast<std::intptr_t>(s));
        err = "the game does not answer on port " + std::to_string(port);
        return false;
    }
    noSigPipe(s);
    setNonBlocking(s);
    sock_ = static_cast<std::intptr_t>(s);
    buf_.clear();
    return true;
}

void LinkClient::close() {
    if (sock_ >= 0) closeSock(sock_);
    sock_ = -1;
    buf_.clear();
}

bool LinkClient::sendLine(const std::string& line) {
    if (sock_ < 0) return false;
    if (!sendAll(sock_, line + "\n")) {
        close();
        return false;
    }
    return true;
}

bool LinkClient::readLine(std::string& line, int timeoutMs) {
    const auto t0 = std::chrono::steady_clock::now();
    for (;;) {
        if (const auto nl = buf_.find('\n'); nl != std::string::npos) {
            line = buf_.substr(0, nl);
            if (!line.empty() && line.back() == '\r') line.pop_back();
            buf_.erase(0, nl + 1);
            return true;
        }
        if (sock_ < 0) return false;
        const int left = timeoutMs - int(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count());
        if (left <= 0) return false;
#ifdef _WIN32
        fd_set r;
        FD_ZERO(&r);
        FD_SET(static_cast<Sock>(sock_), &r);
        timeval tv{left / 1000, (left % 1000) * 1000};
        if (::select(0, &r, nullptr, nullptr, &tv) <= 0) continue;
#else
        pollfd p{static_cast<int>(sock_), POLLIN, 0};
        if (::poll(&p, 1, std::min(left, 200)) <= 0) continue;
#endif
        char tmp[65536];
        const auto n = ::recv(static_cast<Sock>(sock_), tmp, sizeof tmp, 0);
        if (n > 0) buf_.append(tmp, std::size_t(n));
        else if (n == 0 || !wouldBlockNow()) close();
    }
}

}  // namespace d2k::net
