// wrapText (launcher/launcher_core.hpp): a template, so the launcher's font and game_test's fake widths share it.
#pragma once

namespace d2k::launcher {

template <class WidthFn>
std::vector<std::string> wrapText(const std::string& text, float maxWidth, WidthFn width) {
    std::vector<std::string> out;
    std::string line;
    std::size_t i = 0;
    auto utf8Len = [](unsigned char c) { return c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 1; };
    while (i <= text.size()) {
        std::size_t j = text.find(' ', i);
        if (j == std::string::npos) j = text.size();
        std::string word = text.substr(i, j - i);
        const std::string candidate = line.empty() ? word : line + " " + word;
        if (width(candidate) <= maxWidth) {
            line = candidate;
        } else {
            if (!line.empty()) out.push_back(line);
            line.clear();
            // A word wider than the line: split it by characters.
            while (!word.empty() && width(word) > maxWidth) {
                std::size_t k = 0, fit = 0;
                while (k < word.size()) {
                    const std::size_t n = std::size_t(utf8Len(static_cast<unsigned char>(word[k])));
                    if (width(word.substr(0, k + n)) > maxWidth) break;
                    k += n;
                    fit = k;
                }
                if (fit == 0) fit = std::size_t(utf8Len(static_cast<unsigned char>(word[0])));
                out.push_back(word.substr(0, fit));
                word.erase(0, fit);
            }
            line = word;
        }
        if (j >= text.size()) break;
        i = j + 1;
    }
    if (!line.empty() || out.empty()) out.push_back(line);
    return out;
}

}  // namespace d2k::launcher
