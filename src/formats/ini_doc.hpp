#pragma once
// A line-preserving INI document for the map editor (docs/map-editor.md): the file is held as its lines, so a save
// without an edit gives the same bytes, and an edit changes only the line of that key - comments, the order of
// sections and keys, the case of names, D2kEditor's own sections ([Notes], [Variables]) and the line endings stay.
// Key and section names compare case-insensitively (GetPrivateProfileString). Values are bytes as in the file.

#include <string>
#include <vector>

namespace d2k::formats {

class IniDoc {
public:
    IniDoc() = default;
    explicit IniDoc(const std::string& text);

    std::string text() const;  // the file's bytes
    bool empty() const { return lines_.empty(); }

    bool has(const std::string& section, const std::string& key) const;
    std::string get(const std::string& section, const std::string& key, const std::string& def = {}) const;
    // Sets an existing key in place (its spelling and the spaces around '=' kept), else appends the key at the end of
    // the section (made at the end of the file when missing). Line endings follow the file's (CRLF for a new file).
    void set(const std::string& section, const std::string& key, const std::string& value);
    // Removes the key's line; false when it was not there.
    bool remove(const std::string& section, const std::string& key);
    // The keys of a section in file order (as spelled).
    std::vector<std::pair<std::string, std::string>> section(const std::string& name) const;
    bool hasSection(const std::string& name) const;

private:
    struct Line {
        std::string text;  // without the line ending
        std::string eol;   // "\r\n", "\n", "\r" or "" (the last line without one)
    };
    int sectionLine(const std::string& name) const;  // index of the "[name]" line, -1
    int sectionEnd(int header) const;                // first line after the section's last non-blank line
    int keyLine(const std::string& section, const std::string& key) const;
    std::string newline() const;
    std::vector<Line> lines_;
};

}  // namespace d2k::formats
