#include <catch2/catch_test_macros.hpp>

#include "format/msg/Msg.h"
#include "reader/msg/MsgReader.h"
#include "util/TextEncoding.h"
#include "writer/msg/MsgSerializer.h"

#include <stdexcept>
#include <string>

using namespace geck;
using text::Encoding;

namespace {

// The setting is the whole program's; each test leaves it as Auto.
struct ChoiceGuard {
    explicit ChoiceGuard(Encoding encoding) { text::setGameTextEncoding(encoding); }
    ~ChoiceGuard() { text::setGameTextEncoding(Encoding::Auto); }
};

// "Spęd niewolników" (Slave pen) in UTF-8 and in 1250. The literals are split so that no hex escape
// swallows the letter after it.
const std::string kUtf8 = "Sp\xC4\x99" "d niewolnik\xC3\xB3" "w";
const std::string kCp1250 = "Sp\xEA" "d niewolnik\xF3" "w";

} // namespace

TEST_CASE("1250 text converts to UTF-8 and back", "[text_encoding]") {
    CHECK(text::toUtf8(kCp1250, Encoding::Cp1250) == kUtf8);
    const text::Encoded back = text::fromUtf8(kUtf8, Encoding::Cp1250);
    CHECK_FALSE(back.unencodable.has_value());
    CHECK(back.bytes == kCp1250);
}

TEST_CASE("every byte of each code page comes back as it was", "[text_encoding]") {
    std::string all;
    for (int b = 0; b < 256; ++b) {
        all += static_cast<char>(b);
    }
    for (const Encoding encoding : { Encoding::Cp1250, Encoding::Cp1251, Encoding::Cp1252, Encoding::Cp866 }) {
        const std::string utf8 = text::toUtf8(all, encoding);
        CHECK(text::isValidUtf8(utf8));
        const text::Encoded back = text::fromUtf8(utf8, encoding);
        CHECK_FALSE(back.unencodable.has_value());
        CHECK(back.bytes == all);
    }
}

TEST_CASE("a letter the code page has not got is named, or replaced only when asked", "[text_encoding]") {
    const std::string zhe = "\xD0\x96"; // Cyrillic Zhe
    const text::Encoded refused = text::fromUtf8("a" + zhe, Encoding::Cp1250);
    REQUIRE(refused.unencodable.has_value());
    CHECK(*refused.unencodable == U'\u0416');
    CHECK(text::fromUtf8("a" + zhe, Encoding::Cp1250, '?').bytes == "a?");
    CHECK(text::fromUtf8(zhe, Encoding::Cp1251).bytes == "\xC6");
    CHECK(text::fromUtf8(zhe, Encoding::Cp866).bytes == "\x86");
}

TEST_CASE("Auto: UTF-8 first, then the language folder, then the system", "[text_encoding]") {
    CHECK(text::detectEncoding(kUtf8, "text/english/game/map.msg") == Encoding::Utf8);
    CHECK(text::detectEncoding("\xEF\xBB\xBF{1}{}{A}", "text/english/game/map.msg") == Encoding::Utf8);
    CHECK(text::detectEncoding(kCp1250, "text/polish/game/map.msg") == Encoding::Cp1250);
    CHECK(text::detectEncoding(kCp1250, "/Text/German/game/map.msg") == Encoding::Cp1252);
    CHECK(text::detectEncoding(kCp1250, "text/english/game/map.msg") == text::systemEncoding());
    CHECK(text::lastAutoEncoding() == text::systemEncoding());
    CHECK(text::detectEncoding("{1}{}{Arroyo}", "text/polish/game/map.msg") == Encoding::Cp1250);

    // "привет" in 866 and in 1251
    CHECK(text::detectEncoding("\xAF\xE0\xA8\xA2\xA5\xE2", "text/russian/game/map.msg") == Encoding::Cp866);
    CHECK(text::detectEncoding("\xEF\xF0\xE8\xE2\xE5\xF2", "text/russian/game/map.msg") == Encoding::Cp1251);
}

TEST_CASE("a chosen encoding wins over Auto", "[text_encoding]") {
    const ChoiceGuard guard(Encoding::Cp1251);
    CHECK(text::detectEncoding(kUtf8, "text/polish/game/map.msg") == Encoding::Cp1251);
    CHECK(text::effectiveGameTextEncoding() == Encoding::Cp1251);
    CHECK(text::encodingFromName("866") == Encoding::Cp866);
    CHECK(text::encodingFromName("Auto") == Encoding::Auto);
    CHECK_FALSE(text::encodingFromName("latin2").has_value());
}

TEST_CASE("a 1250 .msg is read in UTF-8 and saved in 1250, unedited lines byte for byte", "[text_encoding]") {
    const std::string file = "# Nazwy\r\n{1500}{}{" + kCp1250 + "}  # " + kCp1250 + "\r\n{1501}{}{Arroyo}\r\n";
    Msg msg = parseMsg("text/polish/game/map.msg", file);

    CHECK(msg.encoding() == Encoding::Cp1250);
    CHECK(msg.getMessages().at(1500).text == kUtf8);
    CHECK(writer::serializeMsg(msg) == file);

    msg.setMessageText(1501, "\xC5\xBB" "abi Ogon"); // "Żabi Ogon"
    CHECK(writer::serializeMsg(msg)
        == "# Nazwy\r\n{1500}{}{" + kCp1250 + "}  # " + kCp1250 + "\r\n{1501}{}{\xAF" "abi Ogon}\r\n");

    CHECK_THROWS_AS(msg.setMessageText(1501, "\xD0\x96"), std::runtime_error);
    CHECK(msg.getMessages().at(1501).text == "\xC5\xBB" "abi Ogon"); // nothing changed by the refusal
}

TEST_CASE("a UTF-8 .msg keeps its BOM", "[text_encoding]") {
    const std::string file = "\xEF\xBB\xBF{100}{}{" + kUtf8 + "}\n";
    const Msg msg = parseMsg("text/english/game/map.msg", file);
    CHECK(msg.encoding() == Encoding::Utf8);
    CHECK(msg.utf8Bom());
    CHECK(msg.getMessages().at(100).text == kUtf8);
    CHECK(writer::serializeMsg(msg) == file);
}
