#include "formats/file_list.hpp"

#include "formats/zip_reader.hpp"  // safeRelativePath

#include <algorithm>
#include <charconv>
#include <set>
#include <sstream>

namespace d2k::formats {

namespace {

bool parseU64(const std::string& s, std::uint64_t& v) {
    if (s.empty()) return false;
    const auto r = std::from_chars(s.data(), s.data() + s.size(), v);
    return r.ec == std::errc() && r.ptr == s.data() + s.size();
}

std::vector<std::string> splitTabs(const std::string& line) {
    std::vector<std::string> out;
    std::size_t start = 0;
    for (;;) {
        const std::size_t t = line.find('\t', start);
        if (t == std::string::npos || out.size() == 6) {  // the path (last field) may hold anything but '\n'
            out.push_back(line.substr(start));
            return out;
        }
        out.push_back(line.substr(start, t - start));
        start = t + 1;
    }
}

}  // namespace

bool isSha256Hex(const std::string& s) {
    if (s.size() != 64) return false;
    for (char c : s)
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
    return true;
}

int FileList::find(const std::string& path) const {
    for (std::size_t i = 0; i < files.size(); ++i)
        if (files[i].path == path) return int(i);
    return -1;
}

std::uint64_t FileList::totalSize() const {
    std::uint64_t t = 0;
    for (const FileEntry& f : files) t += f.size;
    return t;
}

bool parseFileList(const std::string& text, FileList& out, std::string& error) {
    out = FileList{};
    std::istringstream in(text);
    std::string line;
    if (!std::getline(in, line)) {
        error = "empty file list";
        return false;
    }
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (line.rfind("\xEF\xBB\xBF", 0) == 0) line.erase(0, 3);
    if (line != "OpenD2K-files 1") {
        error = "not an OpenD2K file list (format 1)";
        return false;
    }
    std::uint64_t count = 0;
    bool haveCount = false;
    // Header: key=value lines up to an empty line.
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) break;
        const auto eq = line.find('=');
        if (eq == std::string::npos) {
            error = "bad header line: " + line;
            return false;
        }
        const std::string k = line.substr(0, eq), v = line.substr(eq + 1);
        if (k == "name") out.name = v;
        else if (k == "version") out.version = v;
        else if (k == "archive") out.archive = v;
        else if (k == "archive_sha256") out.archiveSha256 = v;
        else if (k == "prefix") out.prefix = v;
        else if (k == "archive_size") {
            if (!parseU64(v, out.archiveSize)) {
                error = "bad archive_size";
                return false;
            }
        } else if (k == "count") {
            if (!parseU64(v, count)) {
                error = "bad count";
                return false;
            }
            haveCount = true;
        }
    }
    if (!out.archiveSha256.empty() && !isSha256Hex(out.archiveSha256)) {
        error = "bad archive_sha256";
        return false;
    }
    std::set<std::string> seen;
    std::size_t lineNo = 0;
    while (std::getline(in, line)) {
        ++lineNo;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        const auto f = splitTabs(line);
        auto bad = [&](const char* why) {
            error = std::string(why) + " (entry " + std::to_string(lineNo) + ")";
            return false;
        };
        if (f.size() != 7) return bad("an entry needs 7 fields");
        FileEntry e;
        e.sha256 = f[0];
        if (!isSha256Hex(e.sha256)) return bad("bad sha256");
        if (!parseU64(f[1], e.size)) return bad("bad size");
        if (f[2] == "-") {
            e.offset = -1;
        } else {
            std::uint64_t o = 0;
            if (!parseU64(f[2], o) || o > std::uint64_t(INT64_MAX)) return bad("bad offset");
            e.offset = std::int64_t(o);
        }
        if (!parseU64(f[3], e.stored)) return bad("bad stored size");
        std::uint64_t m = 0;
        if (!parseU64(f[4], m) || (m != 0 && m != 8)) return bad("bad method");
        e.method = int(m);
        if (f[5] != "-" && f[5] != "x") return bad("bad flags");
        e.exec = f[5] == "x";
        e.path = f[6];
        if (e.path.empty() || zip::safeRelativePath(e.path) != e.path || e.path.find('\n') != std::string::npos ||
            e.path.find('\t') != std::string::npos)
            return bad("unsafe path");
        if (e.method == 0 && e.offset >= 0 && e.stored != e.size) return bad("stored size differs from size");
        if (e.offset >= 0 && out.archiveSize && (std::uint64_t(e.offset) > out.archiveSize || e.stored > out.archiveSize - std::uint64_t(e.offset)))
            return bad("offset outside the archive");
        if (!seen.insert(e.path).second) return bad("duplicate path");
        out.files.push_back(std::move(e));
    }
    if (haveCount && count != out.files.size()) {
        error = "count says " + std::to_string(count) + " files, the list has " + std::to_string(out.files.size());
        return false;
    }
    return true;
}

std::string writeFileList(const FileList& list) {
    std::ostringstream o;
    o << "OpenD2K-files 1\n";
    o << "name=" << list.name << "\nversion=" << list.version << "\narchive=" << list.archive << "\narchive_size=" << list.archiveSize
      << "\narchive_sha256=" << list.archiveSha256 << "\nprefix=" << list.prefix << "\ncount=" << list.files.size() << "\n\n";
    for (const FileEntry& e : list.files) {
        o << e.sha256 << '\t' << e.size << '\t';
        if (e.offset >= 0) o << e.offset;
        else o << '-';
        o << '\t' << e.stored << '\t' << e.method << '\t' << (e.exec ? "x" : "-") << '\t' << e.path << '\n';
    }
    return o.str();
}

UpdatePlan planUpdate(const FileList& next, const LocalFiles& have, const std::vector<std::string>& keepNames) {
    UpdatePlan p;
    std::set<std::string> listed;
    for (std::size_t i = 0; i < next.files.size(); ++i) {
        const FileEntry& e = next.files[i];
        listed.insert(e.path);
        const auto it = have.find(e.path);
        if (it != have.end() && it->second.size == e.size && it->second.sha256 == e.sha256) {
            p.keep.push_back(i);
            continue;
        }
        p.fetch.push_back(i);
        p.fetchBytes += e.stored;
        p.fetchSize += e.size;
        if (e.offset < 0) p.rangeable = false;
    }
    for (const auto& [path, f] : have) {
        (void)f;
        if (listed.count(path)) continue;
        if (std::find(keepNames.begin(), keepNames.end(), path) != keepNames.end()) continue;
        p.remove.push_back(path);
    }
    std::sort(p.remove.begin(), p.remove.end());
    return p;
}

std::vector<ByteRange> coalesceRanges(const FileList& list, const std::vector<std::size_t>& indices, std::size_t maxRequests) {
    std::vector<std::size_t> idx;
    for (std::size_t i : indices)
        if (i < list.files.size() && list.files[i].offset >= 0) idx.push_back(i);
    std::sort(idx.begin(), idx.end(), [&](std::size_t a, std::size_t b) { return list.files[a].offset < list.files[b].offset; });
    if (maxRequests == 0) maxRequests = 1;
    for (std::uint64_t gap = 64 * 1024;; gap *= 2) {
        std::vector<ByteRange> out;
        for (std::size_t i : idx) {
            const FileEntry& e = list.files[i];
            const std::uint64_t b = std::uint64_t(e.offset), en = b + e.stored;
            if (!out.empty() && b >= out.back().end && b - out.back().end <= gap) {
                out.back().end = std::max(out.back().end, en);
                out.back().entries.push_back(i);
            } else if (!out.empty() && b < out.back().end) {  // overlapping (never in a real zip): same range
                out.back().end = std::max(out.back().end, en);
                out.back().entries.push_back(i);
            } else {
                out.push_back(ByteRange{b, en, {i}});
            }
        }
        if (out.size() <= maxRequests || gap > (std::uint64_t(1) << 40)) return out;
    }
}

std::uint64_t rangeBytes(const std::vector<ByteRange>& ranges) {
    std::uint64_t t = 0;
    for (const ByteRange& r : ranges) t += r.end - r.begin;
    return t;
}

bool deltaWorthwhile(const UpdatePlan& plan, const std::vector<ByteRange>& ranges, std::uint64_t archiveSize, double maxShare) {
    if (!plan.rangeable || archiveSize == 0) return false;
    return double(rangeBytes(ranges)) <= double(archiveSize) * maxShare;
}

LocalFiles localFilesFrom(const FileList& list) {
    LocalFiles m;
    for (const FileEntry& e : list.files) m[e.path] = LocalFile{e.size, e.sha256};
    return m;
}

}  // namespace d2k::formats
