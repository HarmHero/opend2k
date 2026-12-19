#pragma once
// Minimal .tar.gz reader for the launcher (docs/launcher.md): the Linux build ships as
// OpenD2K-<v>-linux-x86_64.tar.gz. gzip (one member, inflated in memory with stb's decoder, size from
// the trailer) + ustar / GNU tar (long names 'L' / 'K', pax 'x' path / linkpath). Regular files,
// folders and symbolic links whose target is a plain name in the same folder (libSDL3.so.0 ->
// libSDL3.so.0.4.20); anything else that would leave the destination refuses the whole archive.

#include "formats/zip_reader.hpp"  // ExtractResult

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace d2k::formats::tar {

struct Entry {
    enum class Type { File, Dir, Symlink } type = Type::File;
    std::string name;      // safe relative path ('/' separators, no trailing '/')
    std::string linkTarget;  // Symlink: a plain name in the same folder
    std::uint32_t mode = 0644;
    std::uint64_t offset = 0, size = 0;  // the content inside the tar data
};

// The tar data of a gzip file (in memory); false + `error` when it is not gzip or damaged.
bool gunzip(const std::vector<std::uint8_t>& gz, std::vector<std::uint8_t>& out, std::string& error);
// The entries of uncompressed tar data, checked (unsafe names / link targets fail).
bool parse(const std::vector<std::uint8_t>& tar, std::vector<Entry>& out, std::string& error);

// Extracts a .tar.gz into `destDir`, dropping the leading folder `prefix` ("" = none; "auto" = the
// one top folder every entry is in, when there is one). progress(done, total) false = cancel.
zip::ExtractResult extractTarGz(const std::string& path, const std::string& destDir, const std::string& prefix,
                                const std::function<bool(std::uint64_t, std::uint64_t)>& progress = {});

}  // namespace d2k::formats::tar
