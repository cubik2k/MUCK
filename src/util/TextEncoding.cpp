#include "util/TextEncoding.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <unordered_map>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace geck::text {

namespace {

    using Table = std::array<char16_t, 128>; // bytes 0x80-0xFF; below them every code page is ASCII

    // From Python's codecs; a byte a code page leaves undefined keeps its own number (U+0081 and so on).
    constexpr Table kCp1250 = {
        0x20AC, 0x0081, 0x201A, 0x0083, 0x201E, 0x2026, 0x2020, 0x2021,
        0x0088, 0x2030, 0x0160, 0x2039, 0x015A, 0x0164, 0x017D, 0x0179,
        0x0090, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
        0x0098, 0x2122, 0x0161, 0x203A, 0x015B, 0x0165, 0x017E, 0x017A,
        0x00A0, 0x02C7, 0x02D8, 0x0141, 0x00A4, 0x0104, 0x00A6, 0x00A7,
        0x00A8, 0x00A9, 0x015E, 0x00AB, 0x00AC, 0x00AD, 0x00AE, 0x017B,
        0x00B0, 0x00B1, 0x02DB, 0x0142, 0x00B4, 0x00B5, 0x00B6, 0x00B7,
        0x00B8, 0x0105, 0x015F, 0x00BB, 0x013D, 0x02DD, 0x013E, 0x017C,
        0x0154, 0x00C1, 0x00C2, 0x0102, 0x00C4, 0x0139, 0x0106, 0x00C7,
        0x010C, 0x00C9, 0x0118, 0x00CB, 0x011A, 0x00CD, 0x00CE, 0x010E,
        0x0110, 0x0143, 0x0147, 0x00D3, 0x00D4, 0x0150, 0x00D6, 0x00D7,
        0x0158, 0x016E, 0x00DA, 0x0170, 0x00DC, 0x00DD, 0x0162, 0x00DF,
        0x0155, 0x00E1, 0x00E2, 0x0103, 0x00E4, 0x013A, 0x0107, 0x00E7,
        0x010D, 0x00E9, 0x0119, 0x00EB, 0x011B, 0x00ED, 0x00EE, 0x010F,
        0x0111, 0x0144, 0x0148, 0x00F3, 0x00F4, 0x0151, 0x00F6, 0x00F7,
        0x0159, 0x016F, 0x00FA, 0x0171, 0x00FC, 0x00FD, 0x0163, 0x02D9,
    };

    constexpr Table kCp1251 = {
        0x0402, 0x0403, 0x201A, 0x0453, 0x201E, 0x2026, 0x2020, 0x2021,
        0x20AC, 0x2030, 0x0409, 0x2039, 0x040A, 0x040C, 0x040B, 0x040F,
        0x0452, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
        0x0098, 0x2122, 0x0459, 0x203A, 0x045A, 0x045C, 0x045B, 0x045F,
        0x00A0, 0x040E, 0x045E, 0x0408, 0x00A4, 0x0490, 0x00A6, 0x00A7,
        0x0401, 0x00A9, 0x0404, 0x00AB, 0x00AC, 0x00AD, 0x00AE, 0x0407,
        0x00B0, 0x00B1, 0x0406, 0x0456, 0x0491, 0x00B5, 0x00B6, 0x00B7,
        0x0451, 0x2116, 0x0454, 0x00BB, 0x0458, 0x0405, 0x0455, 0x0457,
        0x0410, 0x0411, 0x0412, 0x0413, 0x0414, 0x0415, 0x0416, 0x0417,
        0x0418, 0x0419, 0x041A, 0x041B, 0x041C, 0x041D, 0x041E, 0x041F,
        0x0420, 0x0421, 0x0422, 0x0423, 0x0424, 0x0425, 0x0426, 0x0427,
        0x0428, 0x0429, 0x042A, 0x042B, 0x042C, 0x042D, 0x042E, 0x042F,
        0x0430, 0x0431, 0x0432, 0x0433, 0x0434, 0x0435, 0x0436, 0x0437,
        0x0438, 0x0439, 0x043A, 0x043B, 0x043C, 0x043D, 0x043E, 0x043F,
        0x0440, 0x0441, 0x0442, 0x0443, 0x0444, 0x0445, 0x0446, 0x0447,
        0x0448, 0x0449, 0x044A, 0x044B, 0x044C, 0x044D, 0x044E, 0x044F,
    };

    constexpr Table kCp1252 = {
        0x20AC, 0x0081, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021,
        0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0x008D, 0x017D, 0x008F,
        0x0090, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
        0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x009D, 0x017E, 0x0178,
        0x00A0, 0x00A1, 0x00A2, 0x00A3, 0x00A4, 0x00A5, 0x00A6, 0x00A7,
        0x00A8, 0x00A9, 0x00AA, 0x00AB, 0x00AC, 0x00AD, 0x00AE, 0x00AF,
        0x00B0, 0x00B1, 0x00B2, 0x00B3, 0x00B4, 0x00B5, 0x00B6, 0x00B7,
        0x00B8, 0x00B9, 0x00BA, 0x00BB, 0x00BC, 0x00BD, 0x00BE, 0x00BF,
        0x00C0, 0x00C1, 0x00C2, 0x00C3, 0x00C4, 0x00C5, 0x00C6, 0x00C7,
        0x00C8, 0x00C9, 0x00CA, 0x00CB, 0x00CC, 0x00CD, 0x00CE, 0x00CF,
        0x00D0, 0x00D1, 0x00D2, 0x00D3, 0x00D4, 0x00D5, 0x00D6, 0x00D7,
        0x00D8, 0x00D9, 0x00DA, 0x00DB, 0x00DC, 0x00DD, 0x00DE, 0x00DF,
        0x00E0, 0x00E1, 0x00E2, 0x00E3, 0x00E4, 0x00E5, 0x00E6, 0x00E7,
        0x00E8, 0x00E9, 0x00EA, 0x00EB, 0x00EC, 0x00ED, 0x00EE, 0x00EF,
        0x00F0, 0x00F1, 0x00F2, 0x00F3, 0x00F4, 0x00F5, 0x00F6, 0x00F7,
        0x00F8, 0x00F9, 0x00FA, 0x00FB, 0x00FC, 0x00FD, 0x00FE, 0x00FF,
    };

    constexpr Table kCp866 = {
        0x0410, 0x0411, 0x0412, 0x0413, 0x0414, 0x0415, 0x0416, 0x0417,
        0x0418, 0x0419, 0x041A, 0x041B, 0x041C, 0x041D, 0x041E, 0x041F,
        0x0420, 0x0421, 0x0422, 0x0423, 0x0424, 0x0425, 0x0426, 0x0427,
        0x0428, 0x0429, 0x042A, 0x042B, 0x042C, 0x042D, 0x042E, 0x042F,
        0x0430, 0x0431, 0x0432, 0x0433, 0x0434, 0x0435, 0x0436, 0x0437,
        0x0438, 0x0439, 0x043A, 0x043B, 0x043C, 0x043D, 0x043E, 0x043F,
        0x2591, 0x2592, 0x2593, 0x2502, 0x2524, 0x2561, 0x2562, 0x2556,
        0x2555, 0x2563, 0x2551, 0x2557, 0x255D, 0x255C, 0x255B, 0x2510,
        0x2514, 0x2534, 0x252C, 0x251C, 0x2500, 0x253C, 0x255E, 0x255F,
        0x255A, 0x2554, 0x2569, 0x2566, 0x2560, 0x2550, 0x256C, 0x2567,
        0x2568, 0x2564, 0x2565, 0x2559, 0x2558, 0x2552, 0x2553, 0x256B,
        0x256A, 0x2518, 0x250C, 0x2588, 0x2584, 0x258C, 0x2590, 0x2580,
        0x0440, 0x0441, 0x0442, 0x0443, 0x0444, 0x0445, 0x0446, 0x0447,
        0x0448, 0x0449, 0x044A, 0x044B, 0x044C, 0x044D, 0x044E, 0x044F,
        0x0401, 0x0451, 0x0404, 0x0454, 0x0407, 0x0457, 0x040E, 0x045E,
        0x00B0, 0x2219, 0x00B7, 0x221A, 0x2116, 0x00A4, 0x25A0, 0x00A0,
    };

    const Table* tableOf(Encoding encoding) {
        switch (encoding) {
            case Encoding::Cp1250:
                return &kCp1250;
            case Encoding::Cp1251:
                return &kCp1251;
            case Encoding::Cp1252:
                return &kCp1252;
            case Encoding::Cp866:
                return &kCp866;
            default:
                return nullptr;
        }
    }

    using Reverse = std::unordered_map<char32_t, unsigned char>;

    Reverse reverseOf(const Table& table) {
        Reverse reverse;
        for (std::size_t i = 0; i < table.size(); ++i) {
            reverse.emplace(table[i], static_cast<unsigned char>(0x80 + i));
        }
        return reverse;
    }

    const Reverse& reverseTableOf(Encoding encoding) {
        static const Reverse cp1250 = reverseOf(kCp1250);
        static const Reverse cp1251 = reverseOf(kCp1251);
        static const Reverse cp1252 = reverseOf(kCp1252);
        static const Reverse cp866 = reverseOf(kCp866);
        switch (encoding) {
            case Encoding::Cp1250:
                return cp1250;
            case Encoding::Cp1251:
                return cp1251;
            case Encoding::Cp866:
                return cp866;
            default:
                return cp1252;
        }
    }

    void appendUtf8(std::string& out, char32_t c) {
        if (c < 0x80) {
            out += static_cast<char>(c);
        } else if (c < 0x800) {
            out += static_cast<char>(0xC0 | (c >> 6));
            out += static_cast<char>(0x80 | (c & 0x3F));
        } else if (c < 0x10000) {
            out += static_cast<char>(0xE0 | (c >> 12));
            out += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (c & 0x3F));
        } else {
            out += static_cast<char>(0xF0 | (c >> 18));
            out += static_cast<char>(0x80 | ((c >> 12) & 0x3F));
            out += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (c & 0x3F));
        }
    }

    // The character at `i`, moving `i` past it; nullopt (and one byte on) for a malformed sequence.
    std::optional<char32_t> nextUtf8(std::string_view text, std::size_t& i) {
        const auto lead = static_cast<unsigned char>(text[i++]);
        if (lead < 0x80) {
            return lead;
        }
        int length = 0;
        char32_t c = 0;
        if ((lead & 0xE0) == 0xC0 && lead >= 0xC2) {
            length = 1;
            c = lead & 0x1F;
        } else if ((lead & 0xF0) == 0xE0) {
            length = 2;
            c = lead & 0x0F;
        } else if ((lead & 0xF8) == 0xF0 && lead <= 0xF4) {
            length = 3;
            c = lead & 0x07;
        } else {
            return std::nullopt;
        }
        if (i + length > text.size()) {
            return std::nullopt;
        }
        for (int k = 0; k < length; ++k) {
            const auto next = static_cast<unsigned char>(text[i + k]);
            if ((next & 0xC0) != 0x80) {
                return std::nullopt;
            }
            c = (c << 6) | (next & 0x3F);
        }
        // overlong forms, surrogates and values past Unicode are not UTF-8
        if ((length == 2 && c < 0x800) || (length == 3 && (c < 0x10000 || c > 0x10FFFF)) || (c >= 0xD800 && c <= 0xDFFF)) {
            return std::nullopt;
        }
        i += length;
        return c;
    }

    std::atomic<Encoding> gChoice { Encoding::Auto };
    std::atomic<Encoding> gLastAuto { Encoding::Auto };

    bool isAscii(std::string_view bytes) {
        for (const char c : bytes) {
            if (static_cast<unsigned char>(c) >= 0x80) {
                return false;
            }
        }
        return true;
    }

    std::string lowerAscii(std::string text) {
        for (char& c : text) {
            if (c >= 'A' && c <= 'Z') {
                c = static_cast<char>(c - 'A' + 'a');
            }
        }
        return text;
    }

    // The folder after "text" in the path ("text/polish/game/map.msg" -> "polish"), lower case.
    std::string languageFolder(const std::filesystem::path& path) {
        bool afterText = false;
        for (const auto& part : path) {
            const std::string name = lowerAscii(part.generic_string());
            if (afterText) {
                return name;
            }
            afterText = name == "text";
        }
        return {};
    }

    // Russian text is mostly lower case: а-п are 0xA0-0xAF in 866 and р-я 0xF0-0xFF in 1251, while each
    // range holds only rare signs in the other code page.
    Encoding russianEncoding(std::string_view bytes) {
        int cp866 = 0;
        int cp1251 = 0;
        for (const char c : bytes) {
            const auto b = static_cast<unsigned char>(c);
            cp866 += b >= 0xA0 && b <= 0xAF ? 1 : 0;
            cp1251 += b >= 0xF0 ? 1 : 0;
        }
        return cp866 > cp1251 ? Encoding::Cp866 : Encoding::Cp1251;
    }

    Encoding byFolder(std::string_view bytes, const std::filesystem::path& path) {
        const std::string language = languageFolder(path);
        if (language == "french" || language == "german" || language == "italian" || language == "spanish") {
            return Encoding::Cp1252;
        }
        if (language == "polish") {
            return Encoding::Cp1250;
        }
        if (language == "russian") {
            return russianEncoding(bytes);
        }
        return systemEncoding();
    }

} // namespace

std::string_view encodingName(Encoding encoding) {
    switch (encoding) {
        case Encoding::Auto:
            return "Auto";
        case Encoding::Utf8:
            return "UTF-8";
        case Encoding::Cp1250:
            return "1250";
        case Encoding::Cp1251:
            return "1251";
        case Encoding::Cp1252:
            return "1252";
        case Encoding::Cp866:
            return "866";
    }
    return "Auto";
}

std::optional<Encoding> encodingFromName(std::string_view name) {
    for (const Encoding encoding : { Encoding::Auto, Encoding::Utf8, Encoding::Cp1250, Encoding::Cp1251, Encoding::Cp1252, Encoding::Cp866 }) {
        if (encodingName(encoding) == name) {
            return encoding;
        }
    }
    return std::nullopt;
}

void setGameTextEncoding(Encoding encoding) {
    gChoice.store(encoding);
}

Encoding gameTextEncoding() {
    return gChoice.load();
}

Encoding lastAutoEncoding() {
    return gLastAuto.load();
}

Encoding systemEncoding() {
#ifdef _WIN32
    switch (GetACP()) {
        case 1250:
            return Encoding::Cp1250;
        case 1251:
            return Encoding::Cp1251;
        default:
            return Encoding::Cp1252;
    }
#else
    return Encoding::Cp1252;
#endif
}

Encoding effectiveGameTextEncoding() {
    if (const Encoding choice = gameTextEncoding(); choice != Encoding::Auto) {
        return choice;
    }
    if (const Encoding last = lastAutoEncoding(); last != Encoding::Auto) {
        return last;
    }
    return systemEncoding();
}

bool hasUtf8Bom(std::string_view bytes) {
    return bytes.size() >= 3 && bytes.substr(0, 3) == "\xEF\xBB\xBF";
}

bool isValidUtf8(std::string_view bytes) {
    std::size_t i = 0;
    while (i < bytes.size()) {
        if (!nextUtf8(bytes, i)) {
            return false;
        }
    }
    return true;
}

Encoding detectEncoding(std::string_view bytes, const std::filesystem::path& path) {
    if (const Encoding choice = gameTextEncoding(); choice != Encoding::Auto) {
        return choice;
    }
    if (hasUtf8Bom(bytes)) {
        gLastAuto.store(Encoding::Utf8);
        return Encoding::Utf8;
    }
    if (isAscii(bytes)) {
        return byFolder(bytes, path); // nothing to tell by; the file keeps it when its first special letter comes
    }
    const Encoding detected = isValidUtf8(bytes) ? Encoding::Utf8 : byFolder(bytes, path);
    gLastAuto.store(detected);
    return detected;
}

std::string toUtf8(std::string_view bytes, Encoding encoding) {
    const Table* table = tableOf(encoding);
    if (table == nullptr || isAscii(bytes)) {
        return std::string(bytes);
    }
    std::string out;
    out.reserve(bytes.size() + bytes.size() / 2);
    for (const char c : bytes) {
        const auto b = static_cast<unsigned char>(c);
        appendUtf8(out, b < 0x80 ? char32_t(b) : char32_t((*table)[b - 0x80]));
    }
    return out;
}

Encoded fromUtf8(std::string_view text, Encoding encoding, std::optional<char> replacement) {
    Encoded result;
    if (tableOf(encoding) == nullptr || isAscii(text)) {
        result.bytes = std::string(text);
        return result;
    }
    const Reverse& reverse = reverseTableOf(encoding);
    result.bytes.reserve(text.size());
    std::size_t i = 0;
    while (i < text.size()) {
        const std::optional<char32_t> c = nextUtf8(text, i);
        if (c && *c < 0x80) {
            result.bytes += static_cast<char>(*c);
            continue;
        }
        if (c) {
            if (const auto it = reverse.find(*c); it != reverse.end()) {
                result.bytes += static_cast<char>(it->second);
                continue;
            }
        }
        if (replacement) {
            result.bytes += *replacement;
            continue;
        }
        result.unencodable = c.value_or(0xFFFD);
        return result;
    }
    return result;
}

std::string describeCharacter(char32_t character) {
    char code[16];
    std::snprintf(code, sizeof(code), "U+%04X", static_cast<unsigned>(character));
    std::string text = "'";
    appendUtf8(text, character);
    return text + "' (" + code + ")";
}

} // namespace geck::text
