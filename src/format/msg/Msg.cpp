#include "Msg.h"

#include <stdexcept>
#include <utility>

namespace geck {

namespace {
    std::string messageRaw(int id, const std::string& audio, const std::string& text, const std::string& inlineComment) {
        return "{" + std::to_string(id) + "}{" + audio + "}{" + text + "}" + inlineComment;
    }
} // namespace

Msg::Msg(std::filesystem::path path, std::vector<MsgLine> lines, bool finalNewline, text::Encoding encoding, bool utf8Bom, bool crlf)
    : IFile(std::move(path))
    , _lines(std::move(lines))
    , _finalNewline(finalNewline)
    , _encoding(encoding)
    , _utf8Bom(utf8Bom)
    , _crlf(crlf) {
    // Build the id->message lookup from the message lines. A duplicate id keeps the last entry, which
    // is what the engine does (message.cc updates the existing entry).
    for (const MsgLine& line : _lines) {
        if (line.kind == MsgLine::Kind::Message) {
            _messages[line.id] = { line.id, line.audio, line.text };
        }
    }
}

Msg::Msg(std::filesystem::path path, std::map<int, Message> messages)
    : IFile(std::move(path))
    , _finalNewline(true)
    , _messages(std::move(messages)) {
    for (const auto& [id, message] : _messages) {
        MsgLine line;
        line.kind = MsgLine::Kind::Message;
        line.id = id;
        line.audio = message.audio;
        line.text = message.text;
        line.raw = messageRaw(id, message.audio, message.text, "");
        _lines.push_back(std::move(line));
    }
}

const Msg::Message& Msg::message(int id) {
    return _messages[id];
}

const std::map<int, Msg::Message>& Msg::getMessages() const {
    return _messages;
}

void Msg::setMessageText(int id, const std::string& text) {
    // The line is put together in UTF-8 and written in the file's encoding; its audio and comment came
    // from that encoding, so they go back to the same bytes.
    const auto encoded = [this](const std::string& utf8) {
        text::Encoded result = text::fromUtf8(utf8, _encoding);
        if (result.unencodable) {
            throw std::runtime_error("The text has " + text::describeCharacter(*result.unencodable)
                + ", which " + path().filename().string() + " cannot hold: it is in the "
                + std::string(text::encodingName(_encoding)) + " encoding. Nothing was saved.");
        }
        return std::move(result.bytes);
    };
    for (MsgLine& line : _lines) {
        if (line.kind == MsgLine::Kind::Message && line.id == id) {
            line.raw = encoded(messageRaw(id, line.audio, text, line.inlineComment)); // keep audio + inline comment
            line.text = text;
            _messages[id] = { id, line.audio, text };
            return;
        }
    }
    MsgLine line;
    line.kind = MsgLine::Kind::Message;
    line.id = id;
    line.text = text;
    line.raw = encoded(messageRaw(id, "", text, ""));
    _lines.push_back(line);
    _messages[id] = { id, "", text };
}

} // namespace geck
