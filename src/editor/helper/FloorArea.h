#pragma once

#include <functional>
#include <string>
#include <string_view>
#include <vector>

/**
 * @brief Finds the floor of a room or of a building from one of its tiles.
 *
 * By its walls: a floor tile covers 2x2 hexes, and a wall standing along a row or a column of hexes
 * runs between two rows or columns of tiles. Those borders are what closes a room, whatever its floor
 * is made of. Measured on Fallout 2's own maps, a closed room found this way is the very area its
 * makers laid with one set of tiles.
 *
 * By its tiles, for a place no walls close: Fallout 2 lays a floor with tiles of one set, whose art
 * shares a name and differs in its number (crbm004, crbm007), and the ground around it with another.
 */
namespace geck::floor_area {

enum class WallKind {
    WALL,
    FENCE,   ///< closes a yard, but is no wall of a building
    BLOCKER, ///< an invisible blocker, which carries on the wall it stands in line with
};

/// A hex with a piece of wall on it.
struct WallHex {
    int hex = -1;
    WallKind kind = WallKind::WALL;
};

/**
 * @brief The tiles of the room @p start is in, in ascending order; empty when walls don't close it.
 *
 * Doors, doorways and other openings up to four hexes wide in a straight wall count as closed, the
 * wider ones only where the room stays open otherwise. A fence closes a yard as a wall does a room.
 */
std::vector<int> room(int start, const std::vector<WallHex>& walls);

/**
 * @brief The tiles of the building @p start is in: its room, the rooms on the other side of that
 * room's walls, and so on. Fences don't count here, unless nothing else closes the place: then it is
 * the room alone. Empty when nothing closes it.
 */
std::vector<int> building(int start, const std::vector<WallHex>& walls);

/// The set a tile belongs to: its art's name up to the first digit, in lower case.
std::string tileSetOf(std::string_view artName);

/**
 * @brief The tiles joined to @p start, edge to edge, by tiles of the same set, in ascending order.
 * @param setOf The set of the tile at an index of the 100x100 grid; empty where there is no floor.
 */
std::vector<int> connected(int start, const std::function<std::string(int tileIndex)>& setOf);

} // namespace geck::floor_area
