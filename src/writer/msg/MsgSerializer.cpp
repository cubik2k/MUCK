#include "writer/msg/MsgSerializer.h"

#include "reader/TextParsing.h"

#include <string>
#include <vector>

namespace geck::writer {

std::string serializeMsg(const Msg& msg) {
    std::vector<std::string> raws;
    raws.reserve(msg.lines().size());
    for (const MsgLine& line : msg.lines()) {
        raws.push_back(line.raw);
    }
    // The lines are already in the file's encoding; its BOM and line ends, taken off when it was read,
    // come back.
    std::string out = msg.utf8Bom() ? std::string("\xEF\xBB\xBF") : std::string();
    for (std::size_t i = 0; i < raws.size(); ++i) {
        for (const char c : raws[i]) {
            if (c == '\n' && msg.crlf()) {
                out += '\r'; // a message that runs over several lines keeps the file's line ends inside it
            }
            out += c;
        }
        if (i + 1 < raws.size() || msg.finalNewline()) {
            out += msg.crlf() ? "\r\n" : "\n";
        }
    }
    return out;
}

} // namespace geck::writer
