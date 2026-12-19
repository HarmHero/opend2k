#include "formats/tar_reader.hpp"

#include "formats/fs_safe.hpp"

#include <filesystem>
#include <fstream>
#include <map>

namespace d2k::formats::tar {

namespace fs = std::filesystem;

namespace {

std::uint64_t octal(const std::uint8_t* p, std::size_t n) {
    if (n > 0 && (p[0] & 0x80)) {  // GNU base-256 (big files)
        std::uint64_t v = p[0] & 0x7f;
        for (std::size_t i = 1; i < n; ++i) v = (v << 8) | p[i];
        return v;
    }
    std::uint64_t v = 0;
    std::size_t i = 0;
    while (i < n && (p[i] == ' ' || p[i] == 0)) ++i;
    for (; i < n && p[i] >= '0' && p[i] <= '7'; ++i) v = v * 8 + (p[i] - '0');
    return v;
}

std::string field(const std::uint8_t* p, std::size_t n) {
    std::size_t len = 0;
    while (len < n && p[len]) ++len;
    return std::string(reinterpret_cast<const char*>(p), len);
}

bool allZero(const std::uint8_t* p) {
    for (int i = 0; i < 512; ++i)
        if (p[i]) return false;
    return true;
}

// pax extended header records "len key=value\n".
void paxRecords(const std::uint8_t* p, std::uint64_t n, std::map<std::string, std::string>& out) {
    std::uint64_t i = 0;
    while (i < n) {
        std::uint64_t len = 0, j = i;
        while (j < n && p[j] >= '0' && p[j] <= '9') len = len * 10 + (p[j++] - '0');
        if (j >= n || p[j] != ' ' || len == 0 || i + len > n) return;
        const std::string rec(reinterpret_cast<const char*>(p + j + 1), std::size_t(i + len - j - 1));
        const auto eq = rec.find('=');
        if (eq != std::string::npos) {
            std::string v = rec.substr(eq + 1);
            if (!v.empty() && v.back() == '\n') v.pop_back();
            out[rec.substr(0, eq)] = v;
        }
        i += len;
    }
}

}  // namespace

bool gunzip(const std::vector<std::uint8_t>& gz, std::vector<std::uint8_t>& out, std::string& error) {
    if (gz.size() < 18 || gz[0] != 0x1f || gz[1] != 0x8b || gz[2] != 8) {
        error = "not a gzip file";
        return false;
    }
    const std::uint8_t flg = gz[3];
    std::size_t p = 10;
    if (flg & 4) {  // FEXTRA
        if (p + 2 > gz.size()) return error = "bad gzip header", false;
        p += 2 + (gz[p] | gz[p + 1] << 8);
    }
    for (int bit : {8, 16})  // FNAME, FCOMMENT: zero-terminated
        if (flg & bit) {
            while (p < gz.size() && gz[p]) ++p;
            ++p;
        }
    if (flg & 2) p += 2;  // FHCRC
    if (p + 8 > gz.size()) return error = "bad gzip header", false;
    const std::size_t end = gz.size() - 8;
    const std::uint32_t crc = std::uint32_t(gz[end]) | std::uint32_t(gz[end + 1]) << 8 | std::uint32_t(gz[end + 2]) << 16 |
                              std::uint32_t(gz[end + 3]) << 24;
    const std::uint32_t isize = std::uint32_t(gz[end + 4]) | std::uint32_t(gz[end + 5]) << 8 | std::uint32_t(gz[end + 6]) << 16 |
                                std::uint32_t(gz[end + 7]) << 24;
    if (!zip::inflateRaw(gz.data() + p, end - p, isize, out)) return error = "gzip data damaged (or larger than 2 GB)", false;
    if (zip::crc32(out.data(), out.size()) != crc) return error = "gzip CRC mismatch", false;
    return true;
}

bool parse(const std::vector<std::uint8_t>& tar, std::vector<Entry>& out, std::string& error) {
    out.clear();
    std::uint64_t pos = 0;
    std::string longName, longLink;
    std::map<std::string, std::string> pax;
    while (pos + 512 <= tar.size()) {
        const std::uint8_t* h = tar.data() + pos;
        if (allZero(h)) break;
        const std::uint64_t size = octal(h + 124, 12);
        const char type = char(h[156]);
        const std::uint64_t data = pos + 512;
        if (data + size > tar.size() || size > tar.size()) return error = "truncated tar entry", false;
        pos = data + (size + 511) / 512 * 512;
        if (type == 'L' || type == 'K') {
            std::string s = field(tar.data() + data, std::size_t(size));
            (type == 'L' ? longName : longLink) = s;
            continue;
        }
        if (type == 'x') {
            paxRecords(tar.data() + data, size, pax);
            continue;
        }
        if (type == 'g') continue;
        std::string name = field(h, 100);
        if (std::string(reinterpret_cast<const char*>(h + 257), 5) == "ustar") {
            const std::string pre = field(h + 345, 155);
            if (!pre.empty()) name = pre + "/" + name;
        }
        std::string link = field(h + 157, 100);
        if (!longName.empty()) name = longName;
        if (!longLink.empty()) link = longLink;
        if (auto it = pax.find("path"); it != pax.end()) name = it->second;
        if (auto it = pax.find("linkpath"); it != pax.end()) link = it->second;
        longName.clear();
        longLink.clear();
        pax.clear();
        Entry e;
        e.mode = std::uint32_t(octal(h + 100, 8));
        e.offset = data;
        e.size = size;
        if (type == '0' || type == 0 || type == '7') e.type = Entry::Type::File;
        else if (type == '5') e.type = Entry::Type::Dir;
        else if (type == '2') e.type = Entry::Type::Symlink;
        else return error = std::string("unsupported tar entry type '") + type + "': " + name, false;
        while (!name.empty() && name.back() == '/') name.pop_back();
        const std::string safe = zip::safeRelativePath(name);
        if (safe.empty()) {
            if (name.empty() || name == ".") continue;
            return error = "unsafe path in the archive: " + name, false;
        }
        e.name = safe;
        if (e.type == Entry::Type::Symlink) {
            if (link.empty() || link.find('/') != std::string::npos || link.find('\\') != std::string::npos || link == "." || link == "..")
                return error = "symbolic link outside its folder: " + name + " -> " + link, false;
            e.linkTarget = link;
            e.size = 0;
        }
        out.push_back(std::move(e));
    }
    return true;
}

zip::ExtractResult extractTarGz(const std::string& path, const std::string& destDir, const std::string& prefixIn,
                                const std::function<bool(std::uint64_t, std::uint64_t)>& progress) {
    zip::ExtractResult r;
    std::vector<std::uint8_t> gz, data;
    {
        std::ifstream in(fs::path(path), std::ios::binary);
        if (!in) return r.error = "cannot read " + path, r;
        gz.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }
    if (!gunzip(gz, data, r.error)) return r;
    gz.clear();
    gz.shrink_to_fit();
    std::vector<Entry> entries;
    if (!parse(data, entries, r.error)) return r;
    std::string prefix = prefixIn;
    if (prefix == "auto") {
        prefix.clear();
        std::string top;
        bool one = !entries.empty();
        for (const Entry& e : entries) {
            const std::string t = e.name.substr(0, e.name.find('/'));
            if (top.empty()) top = t;
            if (t != top || (e.name == t && e.type != Entry::Type::Dir)) one = false;
        }
        if (one) prefix = top;
    }
    if (!prefix.empty() && prefix.back() == '/') prefix.pop_back();
    std::uint64_t total = 0;
    for (const Entry& e : entries) total += e.size;
    std::error_code ec;
    const fs::path root = fs::path(destDir);
    fs::create_directories(root, ec);
    std::uint64_t done = 0;
    for (const Entry& e : entries) {
        if (progress && !progress(done, total)) {
            r.cancelled = true;
            r.error = "cancelled";
            return r;
        }
        std::string rel = e.name;
        if (!prefix.empty()) {
            if (rel == prefix) continue;
            if (rel.compare(0, prefix.size() + 1, prefix + "/") != 0) continue;
            rel = rel.substr(prefix.size() + 1);
        }
        const fs::path out = root / fs::path(rel);
        if (e.type == Entry::Type::Dir) {
            fs::create_directories(out, ec);
            continue;
        }
        fs::create_directories(out.parent_path(), ec);
        fs::remove(out, ec);
        if (e.type == Entry::Type::Symlink) {
            fs::create_symlink(fs::path(e.linkTarget), out, ec);
            if (ec) return r.error = "cannot create the link " + out.string() + ": " + ec.message(), r;
            continue;
        }
        std::ofstream o(out, std::ios::binary | std::ios::trunc);
        if (!o || !o.write(reinterpret_cast<const char*>(data.data() + e.offset), std::streamsize(e.size)))
            return r.error = "cannot write " + out.string(), r;
        o.close();
        if (!kIsWindows && (e.mode & 0111))
            fs::permissions(out, fs::perms::owner_exec | fs::perms::group_exec | fs::perms::others_exec, fs::perm_options::add, ec);
        done += e.size;
        r.bytes += e.size;
        ++r.files;
    }
    if (progress) progress(total, total);
    r.ok = true;
    return r;
}

}  // namespace d2k::formats::tar
