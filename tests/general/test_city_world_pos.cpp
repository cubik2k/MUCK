#include <catch2/catch_test_macros.hpp>

#include <string>

#include "reader/city/CityTxtReader.h"
#include "writer/city/CityTxtWorldPos.h"

using namespace geck;

namespace {

// The shapes a hand-kept city.txt has: an aligned comment after the value, a section header with a
// comment, CRLF line ends, a section without world_pos, and a byte of the Polish code page.
const std::string kCity = "; City datafile\r\n"
                          "[Area 00]                ; Arroyo\r\n"
                          "area_name=Arroyo\r\n"
                          "world_pos=184,133        ; Absolute position\r\n"
                          "start_state=On\r\n"
                          "\r\n"
                          "[area 7]\r\n"
                          "area_name=G\xF3ra\r\n"
                          "  World_Pos = 923,822\r\n"
                          "\r\n"
                          "[Area 12]\r\n"
                          "area_name=No position\r\n"
                          "size=Small\r\n";

} // namespace

TEST_CASE("withWorldPos changes only the value, and keeps the comment where it was", "[city][world_pos]") {
    const std::string moved = withWorldPos(kCity, 0, 1000, 25);
    CHECK(moved.find("world_pos=1000,25        ; Absolute position\r\n") != std::string::npos);
    CHECK(moved.size() == kCity.size()); // "1000,25" is as long as "184,133"
    CHECK(parseCityTxt(moved).find(0)->worldX == 1000);
    CHECK(parseCityTxt(moved).find(7)->worldX == 923);
}

TEST_CASE("withWorldPos finds a section and a key in any case and spacing", "[city][world_pos]") {
    const std::string moved = withWorldPos(kCity, 7, 5, 6);
    CHECK(moved.find("  World_Pos = 5,6\r\n") != std::string::npos);
    CHECK(moved.find("area_name=G\xF3ra") != std::string::npos);
    CHECK(parseCityTxt(moved).find(7)->worldY == 6);
    CHECK(parseCityTxt(moved).find(0)->worldX == 184);
}

TEST_CASE("withWorldPos adds a missing key under the header, with the file's line ending", "[city][world_pos]") {
    const std::string moved = withWorldPos(kCity, 12, 300, 400);
    CHECK(moved.find("[Area 12]\r\nworld_pos=300,400\r\narea_name=No position") != std::string::npos);
    CHECK(parseCityTxt(moved).find(12)->worldX == 300);
}

TEST_CASE("withWorldPos leaves text without the section alone", "[city][world_pos]") {
    CHECK(withWorldPos(kCity, 99, 1, 2) == kCity);
    CHECK(withWorldPos("[Area 3]", 3, 1, 2) == "[Area 3]\nworld_pos=1,2");
}

TEST_CASE("withAreaSize changes only the size of its own section", "[city][size]") {
    const std::string resized = withAreaSize(kCity, 12, CityAreaSize::Large);
    CHECK(resized.find("[Area 12]\r\narea_name=No position\r\nsize=Large\r\n") != std::string::npos);
    CHECK(parseCityTxt(resized).find(12)->size == "large");
    CHECK(resized.find("world_pos=184,133        ; Absolute position\r\n") != std::string::npos);
}

TEST_CASE("withAreaSize keeps an inline comment and adds a missing key under the header", "[city][size]") {
    const std::string commented = "[Area 05]\r\nsize=Small               ; Size of circle\r\n";
    CHECK(withAreaSize(commented, 5, CityAreaSize::Medium) == "[Area 05]\r\nsize=Medium               ; Size of circle\r\n");
    const std::string added = withAreaSize(kCity, 0, CityAreaSize::Small);
    CHECK(added.find("[Area 00]                ; Arroyo\r\nsize=Small\r\narea_name=Arroyo") != std::string::npos);
    CHECK(parseCityTxt(added).find(0)->size == "small");
}
