#include "writer/city/CityTxtWorldPos.h"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <string_view>

namespace geck {

namespace {

    bool isBlank(char c) {
        return c == ' ' || c == '\t';
    }

    std::size_t skipBlanks(std::string_view text, std::size_t at) {
        while (at < text.size() && isBlank(text[at])) {
            ++at;
        }
        return at;
    }

    // Whether `text` holds `word` at `at`, in any case.
    bool hasWordAt(std::string_view text, std::size_t at, std::string_view word) {
        if (at > text.size() || text.size() - at < word.size()) {
            return false;
        }
        for (std::size_t i = 0; i < word.size(); ++i) {
            if (std::tolower(static_cast<unsigned char>(text[at + i])) != word[i]) {
                return false;
            }
        }
        return true;
    }

    // "[Area NN]" (any case and spacing, a comment may follow) -> NN; -1 for any other section, and
    // -2 for a line that is not a section header at all.
    int sectionIndex(std::string_view line) {
        std::size_t at = skipBlanks(line, 0);
        if (at >= line.size() || line[at] != '[') {
            return -2;
        }
        at = skipBlanks(line, at + 1);
        if (!hasWordAt(line, at, "area")) {
            return -1;
        }
        at = skipBlanks(line, at + 4);
        int index = 0;
        bool digits = false;
        while (at < line.size() && std::isdigit(static_cast<unsigned char>(line[at])) != 0) {
            index = index * 10 + (line[at] - '0');
            digits = true;
            ++at;
        }
        at = skipBlanks(line, at);
        return digits && at < line.size() && line[at] == ']' ? index : -1;
    }

    // The start of the value of a "key = ..." line, or npos for any other line. `key` is lowercase.
    std::size_t keyValue(std::string_view line, std::string_view key) {
        std::size_t at = skipBlanks(line, 0);
        if (!hasWordAt(line, at, key)) {
            return std::string_view::npos;
        }
        at = skipBlanks(line, at + key.size());
        if (at >= line.size() || line[at] != '=') {
            return std::string_view::npos; // also a longer key that starts with this one
        }
        return at + 1;
    }

} // namespace

std::string withWorldPos(const std::string& cityTxt, int areaIndex, int x, int y) {
    return withAreaValue(cityTxt, areaIndex, "world_pos", std::to_string(x) + "," + std::to_string(y));
}

std::string withAreaSize(const std::string& cityTxt, int areaIndex, CityAreaSize size) {
    std::string value = cityAreaSizeName(size);
    value[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(value[0])));
    return withAreaValue(cityTxt, areaIndex, "size", value);
}

std::string withAreaValue(const std::string& cityTxt, int areaIndex, std::string_view key, const std::string& value) {
    const std::string_view text(cityTxt);

    // The file's own line ending, for a key that has to be added.
    const std::string eol = text.find("\r\n") != std::string_view::npos ? "\r\n" : "\n";

    bool inSection = false;
    std::size_t headerEnd = std::string_view::npos; // where the line after the section's header starts
    std::size_t lineStart = 0;
    while (lineStart <= text.size()) {
        std::size_t lineEnd = text.find('\n', lineStart);
        const std::size_t next = lineEnd == std::string_view::npos ? text.size() + 1 : lineEnd + 1;
        if (lineEnd == std::string_view::npos) {
            lineEnd = text.size();
        }
        std::size_t contentEnd = lineEnd;
        if (contentEnd > lineStart && text[contentEnd - 1] == '\r') {
            --contentEnd;
        }
        const std::string_view line = text.substr(lineStart, contentEnd - lineStart);

        const int section = sectionIndex(line);
        if (section != -2) {
            if (inSection) {
                break; // the next section: the key was missing
            }
            inSection = section == areaIndex;
            if (inSection) {
                headerEnd = next;
            }
        } else if (inSection) {
            if (const std::size_t valueStart = keyValue(line, key); valueStart != std::string_view::npos) {
                // Keep the spacing before an inline comment, so aligned comments stay aligned.
                const std::size_t from = skipBlanks(line, valueStart);
                std::size_t to = line.find(';', from);
                if (to == std::string_view::npos) {
                    to = line.size();
                }
                while (to > from && isBlank(line[to - 1])) {
                    --to;
                }
                return std::string(text.substr(0, lineStart + from)) + value + std::string(text.substr(lineStart + to));
            }
        }
        lineStart = next;
    }

    if (headerEnd == std::string_view::npos) {
        return cityTxt;
    }
    if (headerEnd > text.size()) {
        // The header is the last line and has no line ending of its own.
        return cityTxt + eol + std::string(key) + "=" + value;
    }
    return std::string(text.substr(0, headerEnd)) + std::string(key) + "=" + value + eol + std::string(text.substr(headerEnd));
}

} // namespace geck
