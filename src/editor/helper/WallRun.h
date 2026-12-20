#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace geck {

struct MapObject;
namespace resource {
    class GameResources;
}

/**
 * @brief Finds the pieces that make up one wall or fence, starting from one of them.
 *
 * Fallout 2 builds a wall from pieces standing along a row or a column of the hex grid. A straight
 * wall therefore has its pieces on one row or on one column, one or two hexes apart: a hex between
 * two of them is empty, or holds a door or an invisible blocker. A wall along a row also has
 * invisible blockers on the odd columns of the next row, which close the zigzag of its hexes.
 */
namespace wall_run {

    enum class Role : std::uint8_t {
        WALL,
        FENCE,   ///< kept apart from WALL, so a fence that meets a house does not take the house along
        BLOCKER, ///< an invisible piece that only blocks its hex
        DOOR,
    };

    struct Piece {
        int hex = -1;
        Role role = Role::WALL;
    };

    enum class Extent : std::uint8_t {
        STRAIGHT,  ///< the straight stretch through the piece, up to the corners at its ends
        CONNECTED, ///< everything that stretch is joined to, round the corners
    };

    /**
     * @brief Indices into @p pieces of the wall @p seed belongs to, in ascending order: its own kind
     * of piece, with the doors standing in it and the blockers belonging to it. Empty unless the
     * seed is a WALL or a FENCE.
     */
    std::vector<std::size_t> collect(const std::vector<Piece>& pieces, std::size_t seed, Extent extent);

    /// Whether a wall-type object is a visible wall, a fence or an invisible blocker, by its art.
    Role wallRoleOf(const MapObject& wall, resource::GameResources& resources);

    /// Whether a piece is of the corrugated sheets Fallout 2 calls a fence but also builds sheds from.
    bool isSheetMetal(const MapObject& wall, resource::GameResources& resources);

} // namespace wall_run

} // namespace geck
