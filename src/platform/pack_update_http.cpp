// packupdate::httpFetcher: byte ranges of a published archive over HTTPS (platform/http_client.hpp).
// Kept apart from pack_update.cpp so game_test can link the update logic without an HTTP backend.
#include "platform/http_client.hpp"
#include "platform/pack_update.hpp"

#include <algorithm>
#include <atomic>

namespace d2k::platform::packupdate {

RangeFetcher httpFetcher(const std::string& url, const std::atomic<bool>& cancel) {
    return [url, &cancel](std::uint64_t begin, std::uint64_t end, const Sink& sink, std::string& error) {
        if (end <= begin) return FetchStatus::Ok;
        bool noRanges = false, sinkStopped = false;
        std::uint64_t got = 0;
        const std::uint64_t want = end - begin;
        http::Callbacks cb;
        cb.onStart = [&](int status, bool partial, std::int64_t) {
            if (status >= 200 && status < 300 && !partial) {  // the whole file: this server ignores Range
                noRanges = true;
                return false;
            }
            return status == 206;
        };
        cb.onData = [&](const void* p, std::size_t n) {
            if (cancel.load()) return false;
            // A backend that cannot ask for the end (Android) gets the rest of the file: stop at `end`.
            const std::size_t take = std::size_t(std::min<std::uint64_t>(n, want - got));
            got += take;
            if (!sink(p, take) || got >= want) {
                sinkStopped = true;
                return false;
            }
            return true;
        };
        http::Request req;
        req.url = url;
        req.resumeFrom = std::int64_t(begin);
        req.rangeEnd = std::int64_t(end - 1);
        const http::Response r = http::get(req, cb, cancel);
        if (cancel.load() || r.cancelled) return FetchStatus::Cancelled;
        if (noRanges) {
            error = "the server sends whole files only (no Range support)";
            return FetchStatus::NoRanges;
        }
        if (sinkStopped || (r.ok && got == want)) return FetchStatus::Ok;
        error = r.error.empty() ? "HTTP " + std::to_string(r.status) : r.error;
        return FetchStatus::Failed;
    };
}

}  // namespace d2k::platform::packupdate
