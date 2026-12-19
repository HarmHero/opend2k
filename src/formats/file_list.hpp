#pragma once
// Per-file lists of a release archive (an art pack zip, a game build zip) for incremental updates
// (docs/art-pipeline.md "Incremental updates", docs/launcher.md). The release scripts write one
// "<archive>.files" next to every archive (tools/release/file_list.py); the game / the launcher
// compare it with the installed files and fetch only new / changed files, as HTTP Range requests
// into the archive itself (each file's bytes sit at a known offset of the zip; GitHub release
// downloads honour Range). Pure (no OS calls): parse / write, the update plan and the byte ranges.
//
// Text format (UTF-8, '\n' line ends):
//   OpenD2K-files 1
//   name=opend2k-redesign            (the pack / build name)
//   version=0.0.7
//   archive=OpenD2K-redesign-pack-0.0.7.zip
//   archive_size=612345678
//   archive_sha256=<64 hex>
//   prefix=opend2k-redesign/         (the folder inside the archive that is installed; "" = all)
//   count=9281
//   <empty line>
//   <sha256> TAB <size> TAB <offset> TAB <stored> TAB <method> TAB <flags> TAB <path>
//     sha256 / size: of the file's content (after inflating); offset: where its stored bytes start
//     in the archive ("-" = not reachable by range, e.g. inside a .tar.gz); stored: how many bytes
//     are stored there; method 0 = stored, 8 = deflate; flags "-" or "x" (executable); path relative
//     to the prefix, '/' separators, a safe relative path. Unknown header keys are ignored.

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace d2k::formats {

struct FileEntry {
    std::string path;
    std::uint64_t size = 0;
    std::string sha256;  // lower-case hex
    std::int64_t offset = -1;  // data offset in the archive, -1 = not range-fetchable
    std::uint64_t stored = 0;  // bytes stored at `offset`
    int method = 0;            // 0 stored, 8 deflate
    bool exec = false;
};

struct FileList {
    int format = 1;
    std::string name, version, archive, archiveSha256, prefix;
    std::uint64_t archiveSize = 0;
    std::vector<FileEntry> files;
    // Index of `path`, -1 when not listed.
    int find(const std::string& path) const;
    std::uint64_t totalSize() const;
};

// Parses and validates (format 1, a valid sha256 per file, safe unique paths, offsets inside the
// archive). False + `error` otherwise.
bool parseFileList(const std::string& text, FileList& out, std::string& error);
// The text form (entries in the list's order).
std::string writeFileList(const FileList& list);

// What is installed: path (relative, '/') -> size + content sha256.
struct LocalFile {
    std::uint64_t size = 0;
    std::string sha256;
};
using LocalFiles = std::map<std::string, LocalFile>;

struct UpdatePlan {
    std::vector<std::size_t> fetch;  // indices into the list: new or changed files
    std::vector<std::size_t> keep;   // already installed with the right content
    std::vector<std::string> remove;  // installed files the list no longer has (sorted)
    std::uint64_t fetchBytes = 0;     // stored bytes of `fetch` (what the ranges carry at least)
    std::uint64_t fetchSize = 0;      // content bytes of `fetch`
    bool rangeable = true;            // every file of `fetch` has an offset
    bool upToDate() const { return fetch.empty() && remove.empty(); }
};

// `keepNames`: installed paths that are never removed (installed.ini, the cached list, ...).
UpdatePlan planUpdate(const FileList& next, const LocalFiles& have, const std::vector<std::string>& keepNames = {});

// Byte ranges [begin, end) of the archive that carry `indices` (sorted by offset; neighbours closer
// than a gap are merged so a few requests carry many small files). The gap grows from 64 KB until
// there are at most `maxRequests` ranges.
struct ByteRange {
    std::uint64_t begin = 0, end = 0;
    std::vector<std::size_t> entries;  // by offset
};
std::vector<ByteRange> coalesceRanges(const FileList& list, const std::vector<std::size_t>& indices,
                                      std::size_t maxRequests = 64);
std::uint64_t rangeBytes(const std::vector<ByteRange>& ranges);

// Incremental update or the whole archive? Incremental when every file is range-fetchable and the
// ranges stay below `maxShare` of the archive (the whole zip resumes better and needs one request).
bool deltaWorthwhile(const UpdatePlan& plan, const std::vector<ByteRange>& ranges, std::uint64_t archiveSize,
                     double maxShare = 0.7);

// The file list of an installed tree as a LocalFiles map (from a list written at install time).
LocalFiles localFilesFrom(const FileList& list);

// True for a 64-digit lower-case hex string.
bool isSha256Hex(const std::string& s);

}  // namespace d2k::formats
