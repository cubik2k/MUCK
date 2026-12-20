#include "FloorArea.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <map>
#include <optional>
#include <utility>

#include "editor/HexagonGrid.h"
#include "util/Constants.h"

namespace geck::floor_area {

namespace {

    constexpr int HEXES_PER_TILE = 2; // each way

    // How readily walls close a room: the widest opening in a straight wall that counts as closed, how
    // far a wall reaches past its last piece, which closes corners whose pieces don't quite meet, and
    // whether invisible blockers standing in line with a wall carry it on.
    struct Closing {
        int opening;
        int reach;
        bool blockers;
    };
    // Tried in turn until the room closes; each closes all that the ones before it do.
    constexpr std::array<Closing, 6> CLOSINGS = { {
        { 1, 0, false },
        { 1, 1, false },
        { 1, 1, true },
        { 2, 1, true },
        { 3, 1, true },
        { 4, 1, true },
    } };
    // A building takes a neighbouring room only when it closes by one of the first of them, so that
    // the space between two houses is not taken for a room.
    constexpr std::size_t NEIGHBOR_CLOSINGS = 4;
    // Closed only by a later one, so small a space is the thickness of a wall or a doorway.
    constexpr std::size_t SMALLEST_LOOSE_ROOM = 3;

    // The borders between tiles that walls run along.
    class Borders {
    public:
        Borders(const std::vector<WallHex>& walls, Closing closing)
            : _aboveTile(TILES_PER_ELEVATION, false)
            , _leftOfTile(TILES_PER_ELEVATION, false) {
            std::map<int, Line> byRow;
            std::map<int, Line> byColumn;
            for (const WallHex& wall : walls) {
                const bool visible = wall.kind != WallKind::BLOCKER;
                if (!visible && !closing.blockers) {
                    continue;
                }
                const int column = wall.hex % HexagonGrid::GRID_WIDTH;
                const int row = wall.hex / HexagonGrid::GRID_WIDTH;
                byRow[row][column] |= visible;
                byColumn[column][row] |= visible;
            }
            for (const auto& [row, columns] : byRow) {
                forEachTileAlong(columns, closing, [&, y = firstTileAfter(row)](int x) { mark(_aboveTile, x, y); });
            }
            for (const auto& [column, rows] : byColumn) {
                forEachTileAlong(rows, closing, [&, x = firstTileAfter(column)](int y) { mark(_leftOfTile, x, y); });
            }
        }

        bool above(int x, int y) const { return isMarked(_aboveTile, x, y); }
        bool leftOf(int x, int y) const { return isMarked(_leftOfTile, x, y); }

    private:
        // The occupied hexes along a row or a column: whether each has a visible piece, or a blocker only.
        using Line = std::map<int, bool>;

        // A line of wall has the tile its hex starts, or the next one, on its far side.
        static int firstTileAfter(int hexLine) { return (hexLine + HEXES_PER_TILE - 1) / HEXES_PER_TILE; }

        // Calls `visit` for the tiles whose whole side lies along a stretch of wall. Half a side is a
        // wall's end past the corner, inside the next room.
        template <typename Visit>
        static void forEachTileAlong(const Line& line, Closing closing, Visit visit) {
            for (auto place = line.begin(); place != line.end();) {
                int first = place->first;
                int last = first;
                int pieces = place->second ? 1 : 0;
                for (++place; place != line.end(); ++place) {
                    const auto [hex, visible] = *place;
                    if (hex - last > (visible ? closing.opening + 1 : 1)) {
                        break; // a blocker carries a wall on only from the very next hex
                    }
                    last = hex;
                    pieces += visible ? 1 : 0;
                }
                if (pieces < 2) {
                    continue; // a single piece has no direction: a pillar, or a wall going the other way
                }
                first = std::max(0, first - closing.reach);
                last += closing.reach;
                for (int tile = firstTileAfter(first); tile * HEXES_PER_TILE + HEXES_PER_TILE - 1 <= last; ++tile) {
                    visit(tile);
                }
            }
        }

        static void mark(std::vector<bool>& borders, int x, int y) {
            if (x < MAP_WIDTH && y < MAP_HEIGHT) {
                borders[y * MAP_WIDTH + x] = true;
            }
        }
        static bool isMarked(const std::vector<bool>& borders, int x, int y) {
            return x < MAP_WIDTH && y < MAP_HEIGHT && borders[y * MAP_WIDTH + x];
        }

        std::vector<bool> _aboveTile;
        std::vector<bool> _leftOfTile;
    };

    struct Space {
        std::vector<int> tiles;
        bool closed = true; // it does not reach the edge of the map
    };

    Space spaceAround(int start, const Borders& borders) {
        Space space;
        std::vector<bool> seen(TILES_PER_ELEVATION, false);
        seen[start] = true;
        space.tiles.push_back(start);
        const auto reach = [&](int x, int y, bool walled) {
            if (walled) {
                return;
            }
            if (x < 0 || x >= MAP_WIDTH || y < 0 || y >= MAP_HEIGHT) {
                space.closed = false;
                return;
            }
            if (const int index = y * MAP_WIDTH + x; !seen[index]) {
                seen[index] = true;
                space.tiles.push_back(index);
            }
        };
        for (std::size_t i = 0; i < space.tiles.size(); ++i) { // grows as tiles are reached
            const int x = space.tiles[i] % MAP_WIDTH;
            const int y = space.tiles[i] / MAP_WIDTH;
            reach(x, y - 1, borders.above(x, y));
            reach(x, y + 1, borders.above(x, y + 1));
            reach(x - 1, y, borders.leftOf(x, y));
            reach(x + 1, y, borders.leftOf(x + 1, y));
        }
        return space;
    }

    class Rooms {
    public:
        explicit Rooms(std::vector<WallHex> walls)
            : _walls(std::move(walls)) { }

        // The room around a tile by the first of the closings that closes it; when none does, the open
        // space the last of them leaves.
        Space around(int start, std::size_t closings) {
            Space space;
            for (std::size_t i = 0; i < closings; ++i) {
                if (!_borders[i]) {
                    _borders[i].emplace(_walls, CLOSINGS[i]);
                }
                space = spaceAround(start, *_borders[i]);
                if (space.closed && (i == 0 || space.tiles.size() >= SMALLEST_LOOSE_ROOM)) {
                    return space;
                }
            }
            space.closed = false;
            return space;
        }

    private:
        std::vector<WallHex> _walls;
        std::array<std::optional<Borders>, CLOSINGS.size()> _borders;
    };

    std::vector<WallHex> onMap(std::vector<WallHex> walls, bool withFences) {
        std::erase_if(walls, [withFences](const WallHex& wall) {
            return wall.hex < 0 || wall.hex >= HexagonGrid::POSITION_COUNT || (!withFences && wall.kind == WallKind::FENCE);
        });
        return walls;
    }

    bool isTile(int index) {
        return index >= 0 && index < TILES_PER_ELEVATION;
    }

} // namespace

std::vector<int> room(int start, const std::vector<WallHex>& walls) {
    if (!isTile(start)) {
        return {};
    }
    Space space = Rooms(onMap(walls, true)).around(start, CLOSINGS.size());
    if (!space.closed) {
        return {};
    }
    std::ranges::sort(space.tiles);
    return std::move(space.tiles);
}

std::vector<int> building(int start, const std::vector<WallHex>& walls) {
    if (!isTile(start)) {
        return {};
    }
    Rooms rooms(onMap(walls, false));
    Space first = rooms.around(start, CLOSINGS.size());
    if (!first.closed) {
        return room(start, walls); // what only a fence closes has no rooms beyond it
    }

    std::vector<int> found = std::move(first.tiles);
    std::vector<bool> known(TILES_PER_ELEVATION, false); // in the building, or known to be outside it
    for (const int index : found) {
        known[index] = true;
    }
    const auto visit = [&](int x, int y) {
        if (x < 0 || x >= MAP_WIDTH || y < 0 || y >= MAP_HEIGHT || known[y * MAP_WIDTH + x]) {
            return;
        }
        // All the tiles of an open space are outside, so they are looked at once.
        const Space next = rooms.around(y * MAP_WIDTH + x, NEIGHBOR_CLOSINGS);
        for (const int index : next.tiles) {
            if (!known[index]) {
                known[index] = true;
                if (next.closed) {
                    found.push_back(index);
                }
            }
        }
    };
    for (std::size_t i = 0; i < found.size(); ++i) { // grows as rooms are added
        const int x = found[i] % MAP_WIDTH;
        const int y = found[i] / MAP_WIDTH;
        visit(x - 1, y);
        visit(x + 1, y);
        visit(x, y - 1);
        visit(x, y + 1);
    }
    std::ranges::sort(found);
    return found;
}

std::string tileSetOf(std::string_view artName) {
    std::string set;
    for (const unsigned char c : artName) {
        if (std::isdigit(c) || c == '.') {
            break;
        }
        set.push_back(static_cast<char>(std::tolower(c)));
    }
    return set;
}

std::vector<int> connected(int start, const std::function<std::string(int tileIndex)>& setOf) {
    if (!isTile(start)) {
        return {};
    }
    const std::string set = setOf(start);
    if (set.empty()) {
        return {};
    }

    std::vector<bool> seen(TILES_PER_ELEVATION, false);
    std::vector<int> found{ start };
    seen[start] = true;
    const auto reach = [&](int column, int row) {
        if (column < 0 || column >= MAP_WIDTH || row < 0 || row >= MAP_HEIGHT) {
            return;
        }
        const int index = row * MAP_WIDTH + column;
        if (!seen[index]) {
            seen[index] = true;
            if (setOf(index) == set) {
                found.push_back(index);
            }
        }
    };
    for (std::size_t i = 0; i < found.size(); ++i) { // grows as tiles are reached
        const int column = found[i] % MAP_WIDTH;
        const int row = found[i] / MAP_WIDTH;
        reach(column - 1, row);
        reach(column + 1, row);
        reach(column, row - 1);
        reach(column, row + 1);
    }
    std::ranges::sort(found);
    return found;
}

} // namespace geck::floor_area
