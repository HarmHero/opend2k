#include "platform/pack_update.hpp"

#include "formats/fs_safe.hpp"
#include "formats/sha256.hpp"
#include "formats/zip_reader.hpp"
#include "platform/safe_fs.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>

namespace d2k::platform::packupdate {

namespace fs = std::filesystem;
using formats::FileEntry;
using formats::FileList;

namespace {

constexpr const char* kNewSuffix = ".d2k-new";

bool readFile(const fs::path& p, std::string& out) {
    std::ifstream in(p, std::ios::binary);
    if (!in) return false;
    std::ostringstream ss;
    ss << in.rdbuf();
    out = ss.str();
    return !in.bad();
}

// Writes `data` to `to` through a temporary file beside it renamed over the target.
bool writeReplace(const fs::path& to, const void* data, std::size_t n, std::string& error) {
    const fs::path tmp = to.string() + kNewSuffix;
    {
        std::ofstream o(tmp, std::ios::binary | std::ios::trunc);
        if (!o || !o.write(static_cast<const char*>(data), std::streamsize(n))) {
            error = "cannot write " + safefs::toUtf8(tmp);
            return false;
        }
    }
    std::error_code ec;
    fs::rename(tmp, to, ec);
    if (ec) {  // (some Windows runtimes refuse to rename onto an existing file)
        fs::remove(to, ec);
        fs::rename(tmp, to, ec);
    }
    if (ec) {
        fs::remove(tmp, ec);
        error = "cannot replace " + safefs::toUtf8(to);
        return false;
    }
    return true;
}

// Copies `from` to `to` (beside it first, then renamed over it).
bool copyReplace(const fs::path& from, const fs::path& to, bool exec, std::string& error) {
    std::error_code ec;
    if (!safefs::ensureDir(to.parent_path())) {
        error = "cannot create " + safefs::toUtf8(to.parent_path());
        return false;
    }
    const fs::path tmp = to.string() + kNewSuffix;
    fs::remove(tmp, ec);
    fs::copy_file(from, tmp, fs::copy_options::overwrite_existing, ec);
    if (ec) {
        error = "cannot copy " + safefs::toUtf8(from) + ": " + ec.message();
        return false;
    }
    if (!formats::kIsWindows) {
        const fs::perms x = fs::perms::owner_exec | fs::perms::group_exec | fs::perms::others_exec;
        fs::permissions(tmp, x, exec ? fs::perm_options::add : fs::perm_options::remove, ec);
        fs::permissions(tmp, fs::perms::owner_read | fs::perms::owner_write, fs::perm_options::add, ec);
    }
    fs::rename(tmp, to, ec);
    if (ec) {
        fs::remove(to, ec);
        fs::rename(tmp, to, ec);
    }
    if (ec) {
        fs::remove(tmp, ec);
        error = "cannot replace " + safefs::toUtf8(to) + ": " + ec.message();
        return false;
    }
    return true;
}

fs::path entryPath(const std::string& dir, const std::string& rel) { return safefs::u8(dir) / safefs::u8(rel); }

}  // namespace

std::string hashFile(const std::string& path, const std::function<bool(std::size_t)>& onBlock) {
    std::ifstream in(safefs::u8(path), std::ios::binary);
    if (!in) return {};
    formats::Sha256 s;
    std::vector<char> buf(1 << 20);
    while (in) {
        in.read(buf.data(), std::streamsize(buf.size()));
        const std::streamsize n = in.gcount();
        if (n > 0) {
            s.update(buf.data(), std::size_t(n));
            if (onBlock && !onBlock(std::size_t(n))) return {};
        }
    }
    if (in.bad()) return {};
    return s.finishHex();
}

bool scanTree(const std::string& dir, const FileList* cached, const std::vector<std::string>& skip, formats::LocalFiles& out,
              const Progress& progress, std::string& error) {
    out.clear();
    std::error_code ec;
    const fs::path root = safefs::u8(dir);
    if (!fs::is_directory(root, ec)) return true;  // nothing installed
    struct Item {
        std::string rel;
        fs::path p;
        std::uint64_t size;
    };
    std::vector<Item> items;
    std::uint64_t total = 0;
    for (auto it = fs::recursive_directory_iterator(root, fs::directory_options::skip_permission_denied, ec);
         !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
        const fs::file_status st = it->symlink_status(ec);
        if (ec || !fs::is_regular_file(st)) continue;
        std::string rel = safefs::toUtf8(it->path().lexically_relative(root));
        std::replace(rel.begin(), rel.end(), '\\', '/');
        if (rel.size() > 8 && rel.compare(rel.size() - 8, 8, kNewSuffix) == 0) continue;
        if (std::find(skip.begin(), skip.end(), rel) != skip.end()) continue;
        const std::uint64_t size = it->file_size(ec);
        if (ec) continue;
        items.push_back({rel, it->path(), size});
    }
    if (ec) {
        error = "cannot list " + dir + ": " + ec.message();
        return false;
    }
    std::map<std::string, const FileEntry*> known;
    if (cached)
        for (const FileEntry& e : cached->files) known[e.path] = &e;
    std::vector<const Item*> toHash;
    for (const Item& i : items) {
        const auto k = known.find(i.rel);
        if (k != known.end() && k->second->size == i.size) out[i.rel] = formats::LocalFile{i.size, k->second->sha256};
        else {
            toHash.push_back(&i);
            total += i.size;
        }
    }
    std::uint64_t done = 0;
    for (const Item* i : toHash) {
        bool cancelled = false;
        const std::string h = hashFile(safefs::toUtf8(i->p), [&](std::size_t n) {
            done += n;
            if (progress && !progress(done, total)) cancelled = true;
            return !cancelled;
        });
        if (cancelled) {
            error = "cancelled";
            return false;
        }
        if (h.empty()) continue;  // unreadable: not counted as installed (fetched again)
        out[i->rel] = formats::LocalFile{i->size, h};
    }
    return true;
}

RangeFetcher fileFetcher(const std::string& archivePath) {
    return [archivePath](std::uint64_t begin, std::uint64_t end, const Sink& sink, std::string& error) {
        std::ifstream in(safefs::u8(archivePath), std::ios::binary);
        if (!in) {
            error = "cannot read " + archivePath;
            return FetchStatus::Failed;
        }
        in.seekg(std::streamoff(begin));
        std::vector<char> buf(256 * 1024);
        std::uint64_t pos = begin;
        while (pos < end) {
            const std::size_t n = std::size_t(std::min<std::uint64_t>(buf.size(), end - pos));
            in.read(buf.data(), std::streamsize(n));
            if (std::size_t(in.gcount()) != n) {
                error = "the archive is shorter than the list says";
                return FetchStatus::Failed;
            }
            pos += n;
            if (!sink(buf.data(), n)) return FetchStatus::Ok;  // (the sink has what it needs, or says what is wrong)
        }
        return FetchStatus::Ok;
    };
}

namespace {

bool stagedOk(const fs::path& staged, const FileEntry& e) {
    std::error_code ec;
    if (!fs::is_regular_file(staged, ec) || fs::file_size(staged, ec) != e.size || ec) return false;
    return hashFile(safefs::toUtf8(staged)) == e.sha256;
}

// The distinct contents (by sha256) of `indices` that are not staged yet.
std::vector<std::size_t> stillNeeded(const FileList& list, const std::vector<std::size_t>& indices, const std::string& stagingDir) {
    std::set<std::string> seen;
    std::vector<std::size_t> out;
    for (std::size_t i : indices) {
        if (i >= list.files.size()) continue;
        const FileEntry& e = list.files[i];
        if (!seen.insert(e.sha256).second) continue;
        if (stagedOk(entryPath(stagingDir, e.sha256), e)) continue;
        out.push_back(i);
    }
    return out;
}

}  // namespace

std::uint64_t pendingBytes(const FileList& list, const std::vector<std::size_t>& indices, const std::string& stagingDir,
                           std::size_t maxRequests) {
    return formats::rangeBytes(formats::coalesceRanges(list, stillNeeded(list, indices, stagingDir), maxRequests));
}

FetchStatus fetchFiles(const FileList& list, const std::vector<std::size_t>& indices, const RangeFetcher& fetch,
                       const std::string& stagingDir, const Progress& progress, std::string& error, std::size_t maxRequests) {
    if (!safefs::ensureDir(safefs::u8(stagingDir))) {
        error = "cannot create " + stagingDir;
        return FetchStatus::Failed;
    }
    const std::vector<std::size_t> need = stillNeeded(list, indices, stagingDir);
    for (std::size_t i : need)
        if (list.files[i].offset < 0) {
            error = list.files[i].path + " cannot be fetched on its own";
            return FetchStatus::NoRanges;
        }
    const std::vector<formats::ByteRange> ranges = formats::coalesceRanges(list, need, maxRequests);
    const std::uint64_t total = formats::rangeBytes(ranges);
    std::uint64_t doneBefore = 0;
    for (const formats::ByteRange& r : ranges) {
        FetchStatus last = FetchStatus::Failed;
        for (int attempt = 0; attempt < 3; ++attempt) {
            // Per attempt: walk the range's entries as the bytes arrive.
            std::size_t cur = 0;  // index into r.entries
            std::uint64_t pos = r.begin;
            std::vector<std::uint8_t> buf;
            std::vector<std::uint8_t> inflated;
            std::string sinkError;
            bool cancelled = false;
            auto finishEntry = [&](const FileEntry& e) {
                const std::vector<std::uint8_t>* data = &buf;
                if (e.method == 8) {
                    if (!formats::zip::inflateRaw(buf.data(), buf.size(), std::size_t(e.size), inflated)) {
                        sinkError = e.path + ": cannot inflate";
                        return false;
                    }
                    data = &inflated;
                }
                if (data->size() != e.size || formats::Sha256::hex(data->data(), data->size()) != e.sha256) {
                    sinkError = e.path + ": checksum mismatch";
                    return false;
                }
                return writeReplace(entryPath(stagingDir, e.sha256), data->data(), data->size(), sinkError);
            };
            const Sink sink = [&](const void* p, std::size_t n) {
                const auto* b = static_cast<const std::uint8_t*>(p);
                while (n > 0 && cur < r.entries.size()) {
                    const FileEntry& e = list.files[r.entries[cur]];
                    const std::uint64_t eb = std::uint64_t(e.offset), ee = eb + e.stored;
                    if (pos < eb) {  // a gap between two wanted files
                        const std::size_t skip = std::size_t(std::min<std::uint64_t>(n, eb - pos));
                        pos += skip;
                        b += skip;
                        n -= skip;
                        continue;
                    }
                    const std::size_t take = std::size_t(std::min<std::uint64_t>(n, ee - pos));
                    buf.insert(buf.end(), b, b + take);
                    pos += take;
                    b += take;
                    n -= take;
                    if (pos == ee) {
                        if (!finishEntry(e)) return false;
                        buf.clear();
                        ++cur;
                    }
                }
                if (progress && !progress(doneBefore + (pos - r.begin), total)) {
                    cancelled = true;
                    return false;
                }
                return cur < r.entries.size();  // false = done: the fetcher stops here
            };
            std::string fetchError;
            const FetchStatus st = fetch(r.begin, r.end, sink, fetchError);
            if (cancelled || st == FetchStatus::Cancelled) {
                error = "cancelled";
                return FetchStatus::Cancelled;
            }
            if (st == FetchStatus::NoRanges) {
                error = fetchError.empty() ? "the server does not send parts of a file" : fetchError;
                return FetchStatus::NoRanges;
            }
            if (cur == r.entries.size()) {
                last = FetchStatus::Ok;
                break;
            }
            error = !sinkError.empty() ? sinkError : !fetchError.empty() ? fetchError : "download incomplete";
            last = FetchStatus::Failed;
        }
        if (last != FetchStatus::Ok) return FetchStatus::Failed;
        doneBefore += r.end - r.begin;
    }
    if (progress) progress(total, total);
    return FetchStatus::Ok;
}

bool applyInPlace(const std::string& dir, const FileList& list, const formats::UpdatePlan& plan, const std::string& stagingDir,
                  std::string& error) {
    std::error_code ec;
    const fs::path root = safefs::u8(dir);
    if (!safefs::ensureDir(root)) {
        error = "cannot create " + dir;
        return false;
    }
    // Every staged file first (nothing is touched when one is missing).
    for (std::size_t i : plan.fetch) {
        const FileEntry& e = list.files[i];
        if (!fs::is_regular_file(entryPath(stagingDir, e.sha256), ec)) {
            error = "not downloaded: " + e.path;
            return false;
        }
    }
    std::set<fs::path> dirs;
    for (const std::string& rel : plan.remove) {
        const fs::path p = entryPath(dir, rel);
        fs::remove(p, ec);
        for (fs::path d = p.parent_path(); d != root && d.string().size() > root.string().size(); d = d.parent_path()) dirs.insert(d);
    }
    for (std::size_t i : plan.fetch) {
        const FileEntry& e = list.files[i];
        if (!copyReplace(entryPath(stagingDir, e.sha256), entryPath(dir, e.path), e.exec, error)) return false;
    }
    // Folders the removals left empty (deepest first).
    std::vector<fs::path> ds(dirs.begin(), dirs.end());
    std::sort(ds.begin(), ds.end(), [](const fs::path& a, const fs::path& b) { return a.string().size() > b.string().size(); });
    for (const fs::path& d : ds)
        if (fs::is_directory(d, ec) && fs::is_empty(d, ec)) fs::remove(d, ec);
    return true;
}

bool buildTree(const std::string& newDir, const std::string& baseDir, const FileList& list, const formats::UpdatePlan& plan,
               const std::string& stagingDir, const Progress& progress, std::string& error) {
    if (!safefs::ensureDir(safefs::u8(newDir))) {
        error = "cannot create " + newDir;
        return false;
    }
    const std::uint64_t total = plan.keep.size() + plan.fetch.size();
    std::uint64_t done = 0;
    auto step = [&] {
        ++done;
        if (progress && !progress(done, total)) {
            error = "cancelled";
            return false;
        }
        return true;
    };
    for (std::size_t i : plan.keep) {
        const FileEntry& e = list.files[i];
        if (!copyReplace(entryPath(baseDir, e.path), entryPath(newDir, e.path), e.exec, error) || !step()) return false;
    }
    for (std::size_t i : plan.fetch) {
        const FileEntry& e = list.files[i];
        if (!copyReplace(entryPath(stagingDir, e.sha256), entryPath(newDir, e.path), e.exec, error) || !step()) return false;
    }
    return true;
}

bool verifyTree(const std::string& dir, const FileList& list, const Progress& progress, std::string& error) {
    const std::uint64_t total = list.totalSize();
    std::uint64_t done = 0;
    for (const FileEntry& e : list.files) {
        const fs::path p = entryPath(dir, e.path);
        std::error_code ec;
        if (!fs::is_regular_file(p, ec) || fs::file_size(p, ec) != e.size) {
            error = "missing or wrong size: " + e.path;
            return false;
        }
        bool cancelled = false;
        const std::string h = hashFile(safefs::toUtf8(p), [&](std::size_t n) {
            done += n;
            if (progress && !progress(done, total)) cancelled = true;
            return !cancelled;
        });
        if (cancelled) {
            error = "cancelled";
            return false;
        }
        if (h != e.sha256) {
            error = "checksum mismatch: " + e.path;
            return false;
        }
    }
    if (progress) progress(total, total);
    return true;
}

bool listFromZip(const std::string& zipPath, const std::string& prefixIn, FileList& out, std::string& error) {
    out = FileList{};
    formats::zip::Archive a;
    if (!a.open(zipPath, error)) return false;
    std::string prefix = prefixIn;
    if (prefix == "auto") {
        prefix.clear();
        std::string top;
        bool one = !a.entries().empty();
        for (const auto& e : a.entries()) {
            const std::string safe = formats::zip::safeRelativePath(e.name);
            const auto slash = safe.find('/');
            if (slash == std::string::npos && !e.directory) one = false;
            const std::string t = safe.substr(0, slash);
            if (top.empty()) top = t;
            if (t != top) one = false;
        }
        if (one && !top.empty()) prefix = top + "/";
    }
    if (!prefix.empty() && prefix.back() != '/') prefix += '/';
    out.prefix = prefix;
    out.archive = safefs::toUtf8(safefs::u8(zipPath).filename());
    std::error_code ec;
    out.archiveSize = fs::file_size(safefs::u8(zipPath), ec);
    out.archiveSha256 = hashFile(zipPath);
    std::vector<std::uint8_t> data;
    for (const auto& e : a.entries()) {
        if (e.directory) continue;
        const std::string safe = formats::zip::safeRelativePath(e.name);
        if (safe.empty()) {
            error = "unsafe path in the archive: " + e.name;
            return false;
        }
        if (e.symlink) {
            error = "symbolic link in the archive: " + e.name;
            return false;
        }
        if (safe.compare(0, prefix.size(), prefix) != 0 || safe.size() == prefix.size()) continue;
        if (e.method != 0 && e.method != 8) {
            error = e.name + ": unsupported compression method";
            return false;
        }
        FileEntry f;
        f.path = safe.substr(prefix.size());
        std::uint64_t off = 0;
        if (!a.dataOffset(e, off)) {
            error = e.name + ": bad local header";
            return false;
        }
        if (!a.read(e, data, error)) return false;
        f.offset = std::int64_t(off);
        f.stored = e.compressedSize;
        f.method = e.method;
        f.size = data.size();
        f.sha256 = formats::Sha256::hex(data.data(), data.size());
        f.exec = e.executable();
        out.files.push_back(std::move(f));
    }
    return true;
}

bool writeInstalledList(const std::string& dir, const FileList& list) {
    const std::string text = formats::writeFileList(list);
    std::string err;
    return writeReplace(entryPath(dir, kInstalledList), text.data(), text.size(), err);
}

bool readInstalledList(const std::string& dir, FileList& out) {
    std::string text, err;
    if (!readFile(entryPath(dir, kInstalledList), text)) return false;
    return formats::parseFileList(text, out, err);
}

}  // namespace d2k::platform::packupdate
