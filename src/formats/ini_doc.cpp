#include "formats/ini_doc.hpp"

#include <algorithm>
#include <cctype>

namespace d2k::formats {

namespace {
std::string trim(const std::string& s) {
    std::size_t a = 0, b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t')) ++a;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t')) --b;
    return s.substr(a, b - a);
}
bool sameName(const std::string& a, const std::string& b) {
    return a.size() == b.size() &&
           std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) { return std::tolower((unsigned char)x) == std::tolower((unsigned char)y); });
}
// "[name]" (after trimming) -> name; else "".
bool headerName(const std::string& line, std::string& name) {
    const std::string t = trim(line);
    if (t.size() < 2 || t.front() != '[') return false;
    const auto close = t.find(']');
    if (close == std::string::npos) return false;
    name = trim(t.substr(1, close - 1));
    return true;
}
// "key=value" -> key (trimmed); false for comments, blank lines and lines without '='.
bool keyOf(const std::string& line, std::string& key, std::size_t& eq) {
    const std::string t = trim(line);
    if (t.empty() || t[0] == ';' || t[0] == '#' || t[0] == '[') return false;
    eq = line.find('=');
    if (eq == std::string::npos) return false;
    key = trim(line.substr(0, eq));
    return !key.empty();
}
}  // namespace

IniDoc::IniDoc(const std::string& text) {
    std::size_t i = 0;
    while (i < text.size()) {
        std::size_t j = i;
        while (j < text.size() && text[j] != '\n' && text[j] != '\r') ++j;
        Line l;
        l.text = text.substr(i, j - i);
        if (j < text.size()) {
            if (text[j] == '\r' && j + 1 < text.size() && text[j + 1] == '\n') l.eol = "\r\n";
            else l.eol = std::string(1, text[j]);
        }
        i = j + l.eol.size();
        lines_.push_back(std::move(l));
    }
}

std::string IniDoc::text() const {
    std::string out;
    for (const Line& l : lines_) out += l.text + l.eol;
    return out;
}

std::string IniDoc::newline() const {
    for (const Line& l : lines_)
        if (!l.eol.empty()) return l.eol;
    return "\r\n";
}

int IniDoc::sectionLine(const std::string& name) const {
    std::string n;
    for (std::size_t i = 0; i < lines_.size(); ++i)
        if (headerName(lines_[i].text, n) && sameName(n, name)) return int(i);
    return -1;
}

int IniDoc::sectionEnd(int header) const {
    int last = header;
    std::string n;
    for (int i = header + 1; i < int(lines_.size()); ++i) {
        if (headerName(lines_[std::size_t(i)].text, n)) break;
        if (!trim(lines_[std::size_t(i)].text).empty()) last = i;
    }
    return last + 1;
}

int IniDoc::keyLine(const std::string& section, const std::string& key) const {
    const int h = sectionLine(section);
    if (h < 0) return -1;
    std::string n, k;
    std::size_t eq = 0;
    for (int i = h + 1; i < int(lines_.size()); ++i) {
        if (headerName(lines_[std::size_t(i)].text, n)) break;
        if (keyOf(lines_[std::size_t(i)].text, k, eq) && sameName(k, key)) return i;
    }
    return -1;
}

bool IniDoc::hasSection(const std::string& name) const { return sectionLine(name) >= 0; }
bool IniDoc::has(const std::string& section, const std::string& key) const { return keyLine(section, key) >= 0; }

std::string IniDoc::get(const std::string& section, const std::string& key, const std::string& def) const {
    const int i = keyLine(section, key);
    if (i < 0) return def;
    const std::string& t = lines_[std::size_t(i)].text;
    return trim(t.substr(t.find('=') + 1));
}

void IniDoc::set(const std::string& section, const std::string& key, const std::string& value) {
    if (const int i = keyLine(section, key); i >= 0) {
        std::string& t = lines_[std::size_t(i)].text;
        const std::size_t eq = t.find('=');
        std::size_t v = eq + 1;
        while (v < t.size() && (t[v] == ' ' || t[v] == '\t')) ++v;
        t = t.substr(0, v) + value;
        return;
    }
    const std::string nl = newline();
    int h = sectionLine(section);
    if (h < 0) {
        if (!lines_.empty() && lines_.back().eol.empty()) lines_.back().eol = nl;
        if (!lines_.empty() && !trim(lines_.back().text).empty()) lines_.push_back({"", nl});
        lines_.push_back({"[" + section + "]", nl});
        h = int(lines_.size()) - 1;
    }
    const int at = sectionEnd(h);
    if (at > 0 && lines_[std::size_t(at - 1)].eol.empty()) lines_[std::size_t(at - 1)].eol = nl;
    lines_.insert(lines_.begin() + at, Line{key + "=" + value, nl});
}

bool IniDoc::remove(const std::string& section, const std::string& key) {
    const int i = keyLine(section, key);
    if (i < 0) return false;
    lines_.erase(lines_.begin() + i);
    return true;
}

std::vector<std::pair<std::string, std::string>> IniDoc::section(const std::string& name) const {
    std::vector<std::pair<std::string, std::string>> out;
    const int h = sectionLine(name);
    if (h < 0) return out;
    std::string n, k;
    std::size_t eq = 0;
    for (int i = h + 1; i < int(lines_.size()); ++i) {
        const std::string& t = lines_[std::size_t(i)].text;
        if (headerName(t, n)) break;
        if (keyOf(t, k, eq)) out.emplace_back(k, trim(t.substr(eq + 1)));
    }
    return out;
}

}  // namespace d2k::formats
