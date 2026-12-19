#pragma once
// Incremental updates of an installed archive (an art pack, a game build): compare the release's
// per-file list (formats/file_list.hpp) with what is installed, fetch only new / changed files as
// byte ranges of the published zip, verify each one (size + SHA-256) into a staging folder, then
// put them in place. docs/art-pipeline.md "Incremental updates", docs/launcher.md.
//
// No SDL here (std::filesystem only) so game_test runs the whole flow against a local zip
// (fileFetcher); the HTTP fetcher (pack_update_http.cpp) uses platform/http_client.hpp.
//
// Safety: nothing installed is touched until every fetched file is staged and verified. Staged
// files are named by their SHA-256, so an interrupted update keeps what it already fetched and the
// next run fetches only the rest. Putting files in place (applyInPlace) writes each file next to its
// target and renames it over; when that is interrupted, the copy is a mix of old and new files whose
// installed.ini still names the old version: the next update plans again from the files on disk
// and fetches what is still missing (it never trusts a list for a file whose size differs).

#include "formats/file_list.hpp"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace d2k::platform::packupdate {

// (done, total) -> false = cancel.
using Progress = std::function<bool(std::uint64_t, std::uint64_t)>;

// The list an install leaves in the installed folder (the release's list), so the next update need
// not hash every file again.
inline constexpr const char* kInstalledList = "installed-files.txt";

// Every regular file under `dir` (relative '/' paths; symbolic links and *.d2k-new leftovers are
// skipped, and the paths in `skip`) with its size, and its SHA-256 taken from `cached` when the
// cached size matches the file on disk, hashed otherwise.
bool scanTree(const std::string& dir, const formats::FileList* cached, const std::vector<std::string>& skip,
              formats::LocalFiles& out, const Progress& progress, std::string& error);

enum class FetchStatus { Ok, NoRanges, Failed, Cancelled };
// Reads the archive's bytes [begin, end) and hands them to `sink` in order. `sink` returning false
// means "stop" (it has everything, or it found a problem: fetchFiles knows which).
using Sink = std::function<bool(const void*, std::size_t)>;
using RangeFetcher =
    std::function<FetchStatus(std::uint64_t begin, std::uint64_t end, const Sink& sink, std::string& error)>;

// Byte ranges of a local copy of the archive (tests; the launcher's dry run against a folder).
RangeFetcher fileFetcher(const std::string& archivePath);

// Fetches the files `indices` of `list` into `stagingDir/<sha256>`: each one inflated when deflated,
// its size and SHA-256 checked. A staged file that is already there and correct is kept (resume).
// Files with the same content are fetched once. progress(done, total) counts the range bytes.
FetchStatus fetchFiles(const formats::FileList& list, const std::vector<std::size_t>& indices, const RangeFetcher& fetch,
                       const std::string& stagingDir, const Progress& progress, std::string& error,
                       std::size_t maxRequests = 64);

// The archive bytes fetchFiles would request now (what is not staged yet).
std::uint64_t pendingBytes(const formats::FileList& list, const std::vector<std::size_t>& indices,
                           const std::string& stagingDir, std::size_t maxRequests = 64);

// In place: removes plan.remove (and folders left empty), then puts every plan.fetch file from the
// staging folder into `dir` (written beside its target, renamed over it; executable bit set).
bool applyInPlace(const std::string& dir, const formats::FileList& list, const formats::UpdatePlan& plan,
                  const std::string& stagingDir, std::string& error);

// A complete new tree in `newDir` (empty or missing): plan.keep copied from `baseDir`, plan.fetch
// from the staging folder (the launcher's next game version).
bool buildTree(const std::string& newDir, const std::string& baseDir, const formats::FileList& list,
               const formats::UpdatePlan& plan, const std::string& stagingDir, const Progress& progress, std::string& error);

// Every listed file is in `dir` with the listed size and SHA-256.
bool verifyTree(const std::string& dir, const formats::FileList& list, const Progress& progress, std::string& error);

// kInstalledList in `dir`: write (atomically) / read (false when missing or invalid).
bool writeInstalledList(const std::string& dir, const formats::FileList& list);
bool readInstalledList(const std::string& dir, formats::FileList& out);

// The per-file list of a local zip (what tools/release/file_list.py writes; tests and the launcher's
// dry run). `prefix` "auto" = the one top folder every entry is in (else ""); entries outside the
// prefix are left out. Symbolic links / unsupported methods fail.
bool listFromZip(const std::string& zipPath, const std::string& prefix, formats::FileList& out, std::string& error);

// SHA-256 of a file in hex, "" when it cannot be read; `cancel` polled between blocks.
std::string hashFile(const std::string& path, const std::function<bool(std::size_t)>& onBlock = {});

// The HTTP fetcher (pack_update_http.cpp): `url` with Range requests, `cancel` polled. A server that
// ignores Range (answers 200 with the whole file) gives NoRanges, so the caller falls back to the
// whole archive.
RangeFetcher httpFetcher(const std::string& url, const std::atomic<bool>& cancel);

}  // namespace d2k::platform::packupdate
