#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

#include "editor/helper/FloorArea.h"
#include "util/Constants.h"

using namespace geck;

namespace {

// The floor of part of the map, one letter per tile and set, '.' for no floor; the rest is empty.
class Floor {
public:
    Floor(int column, int row, std::vector<std::string> rows)
        : _column(column)
        , _row(row)
        , _rows(std::move(rows)) { }

    std::string at(int tileIndex) const {
        const int c = tileIndex % MAP_WIDTH - _column;
        const int r = tileIndex / MAP_WIDTH - _row;
        if (r < 0 || r >= static_cast<int>(_rows.size()) || c < 0 || c >= static_cast<int>(_rows[r].size()) || _rows[r][c] == '.') {
            return {};
        }
        return std::string(1, _rows[r][c]);
    }

    // The drawing with only the tiles found from the one at (column, row) left in it.
    std::vector<std::string> from(int column, int row) const {
        std::vector<std::string> left(_rows.size());
        for (std::size_t r = 0; r < _rows.size(); ++r) {
            left[r].assign(_rows[r].size(), '.');
        }
        for (const int index : floor_area::connected(index_(column, row), [this](int i) { return at(i); })) {
            const int c = index % MAP_WIDTH - _column;
            const int r = index / MAP_WIDTH - _row;
            left.at(r).at(c) = _rows[r][c];
        }
        return left;
    }

private:
    int index_(int column, int row) const { return (_row + row) * MAP_WIDTH + _column + column; }

    int _column;
    int _row;
    std::vector<std::string> _rows;
};

using Lines = std::vector<std::string>;

} // namespace

TEST_CASE("a tile's set is its art name without the number", "[floor_area]") {
    CHECK(floor_area::tileSetOf("crbm004.frm") == "crbm");
    CHECK(floor_area::tileSetOf("CRBM007.FRM") == "crbm");
    CHECK(floor_area::tileSetOf("tepflr12.frm") == "tepflr");
    CHECK(floor_area::tileSetOf("edg4001.frm") == "edg");
    CHECK(floor_area::tileSetOf("reserved.frm") == "reserved");
    CHECK(floor_area::tileSetOf("").empty());
}

TEST_CASE("a building's floor is taken without the ground and the next building", "[floor_area]") {
    // An L-shaped house on open ground, and another with the same floor that only meets it at a corner.
    const Floor floor(40, 30, {
                                  "eeeeeeeeee",
                                  "ecccccccee",
                                  "ecccccccee",
                                  "eeeeecccee",
                                  "eeeeeeeecc",
                                  "eeeeeeeecc",
                              });
    CHECK(floor.from(2, 1) == Lines{
              "..........",
              ".ccccccc..",
              ".ccccccc..",
              ".....ccc..",
              "..........",
              "..........",
          });
    CHECK(floor.from(9, 5) == Lines{
              "..........",
              "..........",
              "..........",
              "..........",
              "........cc",
              "........cc",
          });
}

TEST_CASE("floor areas stop at the edge of the map, and empty floor has none", "[floor_area]") {
    // The last tile of one row and the first of the next are neighbours by number only.
    const auto edges = [](int index) { return std::string(index == MAP_WIDTH - 1 || index == MAP_WIDTH ? "c" : ""); };
    CHECK(floor_area::connected(MAP_WIDTH - 1, edges) == std::vector<int>{ MAP_WIDTH - 1 });
    CHECK(floor_area::connected(5, edges).empty());
    CHECK(floor_area::connected(-1, edges).empty());
    CHECK(floor_area::connected(TILES_PER_ELEVATION, edges).empty());

    const auto everywhere = [](int) { return std::string("c"); };
    CHECK(floor_area::connected(0, everywhere).size() == static_cast<std::size_t>(TILES_PER_ELEVATION));
}

namespace {

// The walls of part of the map, one letter per hex: W wall, F fence, # blocker.
std::vector<floor_area::WallHex> wallsAt(int column, int row, const std::vector<std::string>& rows) {
    std::vector<floor_area::WallHex> walls;
    for (std::size_t r = 0; r < rows.size(); ++r) {
        for (std::size_t c = 0; c < rows[r].size(); ++c) {
            const int hex = (row + static_cast<int>(r)) * 200 + column + static_cast<int>(c);
            if (rows[r][c] == 'W') {
                walls.push_back({ hex, floor_area::WallKind::WALL });
            } else if (rows[r][c] == 'F') {
                walls.push_back({ hex, floor_area::WallKind::FENCE });
            } else if (rows[r][c] == '#') {
                walls.push_back({ hex, floor_area::WallKind::BLOCKER });
            }
        }
    }
    return walls;
}

int tileAt(int x, int y) {
    return y * MAP_WIDTH + x;
}

// The tiles of one or more rectangles, given by their first and last tile each way, in ascending order.
struct Rect {
    int x0, x1, y0, y1;
};
std::vector<int> tilesOf(const std::vector<Rect>& rects) {
    std::vector<int> tiles;
    for (int index = 0; index < TILES_PER_ELEVATION; ++index) {
        const int x = index % MAP_WIDTH;
        const int y = index / MAP_WIDTH;
        for (const Rect& rect : rects) {
            if (x >= rect.x0 && x <= rect.x1 && y >= rect.y0 && y <= rect.y1) {
                tiles.push_back(index);
                break;
            }
        }
    }
    return tiles;
}

// The house in Modoc's main map (modmain.map) at hex column 92, row 53: every visible piece of its
// walls. The gaps of one hex hold its doors and blockers.
const std::vector<std::string> HOUSE = {
    "WWWWWWWWWWW.WWWWWWWWWWW",
    "W......................",
    "W.......W.............W",
    "......................W",
    "W.......W.............W",
    "WWWWWWWWW.............W",
    "W.....................W",
    "W.......W.............W",
    "W.....................W",
    "W.......W.............W",
    "........W.............W",
    "W.......W.............W",
    "........W.............W",
    "WWWWWWWWWWWWWWW.......W",
    "..............W.......W",
    "......................W",
    "..............WWW.WWWWW",
};

} // namespace

TEST_CASE("walls close the rooms of a house, whatever its floor", "[floor_area]") {
    const auto walls = wallsAt(92, 53, HOUSE);
    const Rect small{ 46, 49, 27, 28 };
    const Rect middle{ 46, 49, 29, 32 };
    const std::vector<Rect> large{ { 50, 56, 27, 32 }, { 53, 56, 33, 34 } }; // L-shaped

    CHECK(floor_area::room(tileAt(47, 27), walls) == tilesOf({ small }));
    CHECK(floor_area::room(tileAt(49, 32), walls) == tilesOf({ middle }));
    CHECK(floor_area::room(tileAt(50, 30), walls) == tilesOf(large));
    CHECK(floor_area::room(tileAt(56, 34), walls) == tilesOf(large));

    // The whole house from any of its rooms.
    const auto house = tilesOf({ small, middle, large[0], large[1] });
    CHECK(floor_area::building(tileAt(47, 27), walls) == house);
    CHECK(floor_area::building(tileAt(56, 34), walls) == house);
}

TEST_CASE("outside its walls there is no room and no building", "[floor_area]") {
    const auto walls = wallsAt(92, 53, HOUSE);
    for (const int tile : { tileAt(47, 26), tileAt(45, 28), tileAt(57, 30), tileAt(48, 34), tileAt(0, 0) }) {
        CHECK(floor_area::room(tile, walls).empty());
        CHECK(floor_area::building(tile, walls).empty());
    }
    CHECK(floor_area::room(tileAt(47, 27), {}).empty());
    CHECK(floor_area::room(-1, walls).empty());
    CHECK(floor_area::building(TILES_PER_ELEVATION, walls).empty());
}

TEST_CASE("openings in a wall close a room up to four hexes wide", "[floor_area]") {
    const auto roomWith = [](const std::string& front) {
        return floor_area::room(tileAt(22, 22), wallsAt(40, 41, {
                                                                    "WWWWWWWWWWWWW",
                                                                    "W...........W",
                                                                    "W...........W",
                                                                    "W...........W",
                                                                    "W...........W",
                                                                    "W...........W",
                                                                    front,
                                                                }));
    };
    const auto whole = tilesOf({ { 20, 25, 21, 23 } });
    CHECK(roomWith("WWWWWWWWWWWWW") == whole);
    CHECK(roomWith("WWWWW.WWWWWWW") == whole);
    CHECK(roomWith("WWWW....WWWWW") == whole);
    CHECK(roomWith("WWW......WWWW").empty());
    // A corner whose pieces stop a hex short of each other.
    CHECK(roomWith("WWWWWWWWWWWW.") == whole);
}

TEST_CASE("a fence closes a yard but is no part of a building", "[floor_area]") {
    // A house of 3x3 tiles standing inside a fence.
    const auto walls = wallsAt(40, 41, {
                                           "FFFFFFFFFFFFFFFFF",
                                           "F...............F",
                                           "F...............F",
                                           "F...............F",
                                           "F...WWWWWWW.....F",
                                           "F...W.....W.....F",
                                           "F...W.....W.....F",
                                           "F...W.....W.....F",
                                           "F...W.....W.....F",
                                           "F...W.....W.....F",
                                           "F...WWWWWWW.....F",
                                           "F...............F",
                                           "F...............F",
                                           "F...............F",
                                           "FFFFFFFFFFFFFFFFF",
                                       });
    const auto house = floor_area::room(tileAt(23, 24), walls);
    CHECK(house.size() == 9);
    CHECK(floor_area::building(tileAt(23, 24), walls) == house);

    const auto yard = floor_area::room(tileAt(20, 21), walls);
    CHECK(yard.size() == 8 * 7 - 9);
    // With nothing but the fence around it, the yard is all there is to take.
    CHECK(floor_area::building(tileAt(20, 21), walls) == yard);
}

// The adobe house in WM1's Flagstaff (arvillag.map), hex column 106, row 63: its corner at the lower
// left has only blockers, and its front wall an opening of three hexes with the door in it.
TEST_CASE("blockers in line with a wall close the corner it leaves open", "[floor_area]") {
    const std::vector<std::string> adobe = {
        "W#WWWWWWWWWWWWWW#",
        "W...............W",
        "W...............W",
        "W...............W",
        "W...............W",
        "W...............W",
        "W...............W",
        "#...............W",
        "#.#.W.W...W.W.W.W",
        ".W#W#W##.W#W#W#W#",
    };
    const auto house = tilesOf({ { 53, 60, 32, 35 } });
    CHECK(floor_area::room(tileAt(56, 34), wallsAt(106, 63, adobe)) == house);
    CHECK(floor_area::building(tileAt(56, 34), wallsAt(106, 63, adobe)) == house);

    // Blockers standing apart from any wall, such as those under furniture, close nothing.
    std::vector<std::string> open = adobe;
    for (std::size_t r = 1; r < open.size(); ++r) {
        open[r][0] = r > 2 && r < 8 ? '#' : '.';
    }
    open[0][0] = '.';
    open[0][1] = '.';
    CHECK(floor_area::room(tileAt(56, 34), wallsAt(106, 63, open)).empty());
}

TEST_CASE("two houses with an alley between them are two buildings", "[floor_area]") {
    const std::string full = "WWWWWWWWW";
    const std::string side = "W.......W";
    const std::string alley = "........";
    std::vector<std::string> rows{ full + alley + full };
    for (int i = 0; i < 5; ++i) {
        rows.push_back(side + alley + side);
    }
    rows.push_back(full + alley + full);
    const auto walls = wallsAt(40, 41, rows);
    CHECK(floor_area::building(tileAt(21, 22), walls) == tilesOf({ { 20, 23, 21, 23 } }));
}
