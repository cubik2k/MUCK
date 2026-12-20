#include <catch2/catch_test_macros.hpp>

#include <set>
#include <string>
#include <vector>

#include "editor/HexagonGrid.h"
#include "editor/helper/WallRun.h"

using namespace geck;
using namespace geck::wall_run;

namespace {

// A drawing of part of the grid: W wall, F fence, # blocker, D door, anything else empty. Its first
// character stands at an even column, as the rows of Fallout 2's walls start.
struct Drawing {
    static constexpr int COLUMN = 90;
    static constexpr int ROW = 50;

    std::vector<std::string> rows;
    std::vector<Piece> pieces;

    explicit Drawing(std::vector<std::string> lines)
        : rows(std::move(lines)) {
        for (std::size_t r = 0; r < rows.size(); ++r) {
            for (std::size_t c = 0; c < rows[r].size(); ++c) {
                const int hex = (ROW + static_cast<int>(r)) * HexagonGrid::GRID_WIDTH + COLUMN + static_cast<int>(c);
                switch (rows[r][c]) {
                    case 'W':
                        pieces.push_back({ hex, Role::WALL });
                        break;
                    case 'F':
                        pieces.push_back({ hex, Role::FENCE });
                        break;
                    case '#':
                        pieces.push_back({ hex, Role::BLOCKER });
                        break;
                    case 'D':
                        pieces.push_back({ hex, Role::DOOR });
                        break;
                    default:
                        break;
                }
            }
        }
    }

    // The drawing with only the pieces found from the one at (column, row) left in it.
    std::vector<std::string> from(int column, int row, Extent extent) const {
        const int seedHex = (ROW + row) * HexagonGrid::GRID_WIDTH + COLUMN + column;
        std::size_t seed = pieces.size();
        for (std::size_t i = 0; i < pieces.size(); ++i) {
            if (pieces[i].hex == seedHex) {
                seed = i;
            }
        }
        REQUIRE(seed < pieces.size());

        std::set<int> found;
        for (const std::size_t i : collect(pieces, seed, extent)) {
            found.insert(pieces[i].hex);
        }
        std::vector<std::string> left = rows;
        for (std::size_t r = 0; r < left.size(); ++r) {
            for (std::size_t c = 0; c < left[r].size(); ++c) {
                const int hex = (ROW + static_cast<int>(r)) * HexagonGrid::GRID_WIDTH + COLUMN + static_cast<int>(c);
                if (!found.contains(hex)) {
                    left[r][c] = '.';
                }
            }
        }
        return left;
    }
};

using Lines = std::vector<std::string>;

} // namespace

// The house in Modoc's main map (modmain.map), around hex column 92, row 53.
TEST_CASE("a house's walls are taken one straight stretch at a time", "[wall_run]") {
    const Drawing house({
        "WWWWWWWWWWWDWWW",
        "W#...#.##....#.",
        "W.......W......",
        "#.......D......",
        "W.......W......",
        "WWWWWWWWW......",
        "W..#.#.#.......",
    });

    SECTION("along a row, with the door in it and the blockers behind it") {
        CHECK(house.from(4, 0, Extent::STRAIGHT) == Lines{
                  "WWWWWWWWWWWDWWW",
                  ".#...#.#.....#.",
                  "...............",
                  "...............",
                  "...............",
                  "...............",
                  "...............",
              });
    }

    SECTION("along a column, over the blocker and the door that fill it") {
        CHECK(house.from(0, 2, Extent::STRAIGHT) == Lines{
                  "W..............",
                  "W..............",
                  "W..............",
                  "#..............",
                  "W..............",
                  "W..............",
                  "W..............",
              });
        // Between the rows this wall is broken by a blocker and by the door, one hex each.
        CHECK(house.from(8, 4, Extent::STRAIGHT) == Lines{
                  "........W......",
                  "........#......",
                  "........W......",
                  "........D......",
                  "........W......",
                  "........W......",
                  "...............",
              });
    }

    SECTION("the whole building") {
        CHECK(house.from(4, 0, Extent::CONNECTED) == house.rows);
        CHECK(house.from(8, 4, Extent::CONNECTED) == house.rows);
    }
}

// The temple corridor (arcaves.map) the request came from: two walls side by side.
TEST_CASE("a wall beside another one is left alone", "[wall_run]") {
    const Drawing corridor({
        "WWWWWWWW",
        ".#.W.#.#",
        "........",
        "........",
        "WWWWWWWW",
        ".#.#.#.W",
        ".......W",
    });

    // The visible piece on the odd column stands in for a blocker.
    CHECK(corridor.from(2, 0, Extent::STRAIGHT) == Lines{
              "WWWWWWWW",
              ".#.W.#.#",
              "........",
              "........",
              "........",
              "........",
              "........",
          });
    // Here it is the start of a wall going the other way.
    CHECK(corridor.from(2, 4, Extent::STRAIGHT) == Lines{
              "........",
              "........",
              "........",
              "........",
              "WWWWWWWW",
              ".#.#.#..",
              "........",
          });
    CHECK(corridor.from(2, 0, Extent::CONNECTED) == Lines{
              "WWWWWWWW",
              ".#.W.#.#",
              "........",
              "........",
              "........",
              "........",
              "........",
          });
}

TEST_CASE("a fence and a house it meets are separate", "[wall_run]") {
    const Drawing yard({
        "FFF.FFFWWWW",
        ".........#.",
    });
    const Lines fence{ "FFF.FFF....", "..........." };
    const Lines house{ ".......WWWW", ".........#." };
    for (const Extent extent : { Extent::STRAIGHT, Extent::CONNECTED }) {
        CHECK(yard.from(1, 0, extent) == fence);
        CHECK(yard.from(8, 0, extent) == house);
    }
}

TEST_CASE("a wall ends at a gap wider than one hex", "[wall_run]") {
    const Drawing walls({ "WWW..WWW" });
    CHECK(walls.from(0, 0, Extent::STRAIGHT) == Lines{ "WWW....." });
    CHECK(walls.from(0, 0, Extent::CONNECTED) == Lines{ "WWW....." });
}

TEST_CASE("a run stops at the edge of the map and needs a wall to start from", "[wall_run]") {
    const int width = HexagonGrid::GRID_WIDTH;
    // The last hex of one row and the first of the next are neighbours by number only.
    const std::vector<Piece> edge{ { width - 1, Role::WALL }, { width, Role::WALL }, { width + 1, Role::WALL } };
    CHECK(collect(edge, 0, Extent::STRAIGHT) == std::vector<std::size_t>{ 0 });
    CHECK(collect(edge, 1, Extent::STRAIGHT) == std::vector<std::size_t>{ 1, 2 });

    CHECK(collect({ { 100, Role::BLOCKER } }, 0, Extent::STRAIGHT).empty());
    CHECK(collect({ { 100, Role::DOOR } }, 0, Extent::CONNECTED).empty());
    CHECK(collect({ { -1, Role::WALL } }, 0, Extent::STRAIGHT).empty());
    CHECK(collect({}, 0, Extent::STRAIGHT).empty());
}
