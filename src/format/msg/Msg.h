#pragma once

#include "format/IFile.h"
#include "util/TextEncoding.h"

#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace geck {

/// One line of a `.msg` file, preserved for lossless round-trip: a blank line, a `#` comment (or any
/// non-message line), or a `{id}{audio}{text}` message with an optional trailing `# ...` inline comment.
/// `raw` is the line content (sans EOL) as the file's bytes, in its own encoding, and is canonical for
/// serialisation, so an unedited line is reproduced exactly. `audio`, `text` and `inlineComment` are
/// UTF-8, converted from the file's encoding.
struct MsgLine {
    enum class Kind {
        Blank,
        Comment,
        Message,
    };

    Kind kind = Kind::Blank;
    std::string raw;
    int id = -1;
    std::string audio;
    std::string text;
    std::string inlineComment;
};

/// A Fallout 2 `.msg` file. Parsed line-by-line — the way the engine's message parser reads it, field by
/// field (message.cc) — so a single model both serves id->text lookups (message / getMessages) for the
/// read-only consumers AND round-trips losslessly (lines / finalNewline / setMessageText) for editing.
class Msg : public IFile {
public:
    struct Message {
        int id = 0;
        std::string audio;
        std::string text;
    };

    /// `lines` as read from a file in `encoding`: their `raw` in its bytes, their fields in UTF-8.
    /// `utf8Bom` keeps the BOM the file started with, and `crlf` its Windows line ends, for the next save.
    Msg(std::filesystem::path path, std::vector<MsgLine> lines, bool finalNewline = true,
        text::Encoding encoding = text::Encoding::Utf8, bool utf8Bom = false, bool crlf = false);

    /// Construct from an id->message map, synthesising the matching `{id}{audio}{text}` lines. For
    /// programmatic/synthetic construction (tests, generated messages). Text in UTF-8, saved as UTF-8.
    Msg(std::filesystem::path path, std::map<int, Message> messages);

    /// The message with `id`, or a default-constructed one if absent (legacy lookup behaviour).
    const Message& message(int id);
    const std::map<int, Message>& getMessages() const;

    /// Lossless round-trip view: every line in order, and whether the file ended with a newline.
    const std::vector<MsgLine>& lines() const { return _lines; }
    bool finalNewline() const { return _finalNewline; }

    /// The encoding the file is in and is saved in, and whether it starts with a UTF-8 BOM.
    text::Encoding encoding() const { return _encoding; }
    bool utf8Bom() const { return _utf8Bom; }
    bool crlf() const { return _crlf; }

    /// Set message `id`'s UTF-8 text, keeping its audio + inline comment, or append a new `{id}{}{text}`
    /// line if absent (upsert). Updates both the line (for round-trip) and the lookup index. Throws
    /// std::runtime_error, changing nothing, when the file's encoding has not got a character of it.
    void setMessageText(int id, const std::string& text);

private:
    std::vector<MsgLine> _lines;
    bool _finalNewline = true;
    text::Encoding _encoding = text::Encoding::Utf8;
    bool _utf8Bom = false;
    bool _crlf = false;
    std::map<int, Message> _messages; // id -> message, derived from the Message lines for fast lookup
};

} // namespace geck
