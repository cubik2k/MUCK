#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace geck::text {

/// The encoding of the game's text files. The game reads them as bytes in the code page its fonts are
/// drawn for: 1252 for the English, French, German, Italian and Spanish versions, 1250 for Polish,
/// 1251 or 866 for Russian. Inside the editor text is UTF-8; it is converted when a file is read and
/// converted back when it is written.
enum class Encoding {
    Auto, ///< only as the setting: decided per file by detectEncoding
    Utf8,
    Cp1250,
    Cp1251,
    Cp1252,
    Cp866,
};

/// "Auto", "UTF-8", "1250", "1251", "1252", "866", the names the settings file keeps.
[[nodiscard]] std::string_view encodingName(Encoding encoding);
[[nodiscard]] std::optional<Encoding> encodingFromName(std::string_view name);

/// The user's choice, for every file read from now on. Auto unless set.
void setGameTextEncoding(Encoding encoding);
[[nodiscard]] Encoding gameTextEncoding();

/// What Auto picked for the last file with text beyond ASCII, or Auto when there was none yet.
[[nodiscard]] Encoding lastAutoEncoding();

/// The single-byte encoding of this computer's Windows code page, 1252 when it is none of the others.
[[nodiscard]] Encoding systemEncoding();

/// The encoding to use where no file says it: the choice, else what Auto last picked, else the system's.
[[nodiscard]] Encoding effectiveGameTextEncoding();

/// The encoding of `bytes`, a file at `path` such as "text/polish/game/map.msg":
///  1. the choice, when it is not Auto;
///  2. UTF-8, when the bytes start with its BOM, or have text beyond ASCII that is valid UTF-8;
///  3. the language folder: french, german, italian and spanish 1252, polish 1250, russian 866 or 1251
///     by which bytes it uses most;
///  4. the system's, for english and any other folder.
[[nodiscard]] Encoding detectEncoding(std::string_view bytes, const std::filesystem::path& path);

[[nodiscard]] bool isValidUtf8(std::string_view bytes);
[[nodiscard]] bool hasUtf8Bom(std::string_view bytes);

/// `bytes` in `encoding` as UTF-8. Lossless: a byte the code page leaves undefined becomes the control
/// character of the same number, and fromUtf8 turns it back into that byte.
[[nodiscard]] std::string toUtf8(std::string_view bytes, Encoding encoding);

struct Encoded {
    std::string bytes;
    std::optional<char32_t> unencodable; ///< the first character `encoding` has not got; nothing is lost silently
};

/// UTF-8 `text` in `encoding`. With `replacement` set, a character the encoding has not got becomes it
/// (for drawing only); without, `unencodable` names the first one and `bytes` must not be written.
[[nodiscard]] Encoded fromUtf8(std::string_view text, Encoding encoding, std::optional<char> replacement = std::nullopt);

/// "'Ж' (U+0416)", for messages about a character an encoding cannot hold.
[[nodiscard]] std::string describeCharacter(char32_t character);

} // namespace geck::text
