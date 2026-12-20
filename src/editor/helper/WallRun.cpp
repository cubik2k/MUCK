#include "WallRun.h"

#include <algorithm>
#include <cctype>
#include <exception>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>

#include <spdlog/spdlog.h>

#include "editor/HexagonGrid.h"
#include "format/map/MapObject.h"
#include "resource/GameResources.h"
#include "util/HexLine.h"

namespace geck::wall_run {

namespace {

    using HexSet = std::unordered_set<int>;

    constexpr int OFF_GRID = -1;

    int step(int hex, int columns, int rows) {
        const int column = hex % HexagonGrid::GRID_WIDTH + columns;
        const int row = hex / HexagonGrid::GRID_WIDTH + rows;
        if (hex < 0 || column < 0 || column >= HexagonGrid::GRID_WIDTH || row < 0 || row >= HexagonGrid::GRID_HEIGHT) {
            return OFF_GRID;
        }
        return row * HexagonGrid::GRID_WIDTH + column;
    }

    // The hexes of a wall: those with its pieces, and the single hexes it passes over between two.
    struct Wall {
        HexSet pieces;
        HexSet gaps;
    };

    // Follows the line through `start` both ways, over gaps of one hex.
    Wall straightThrough(const HexSet& solid, int start, int columns, int rows) {
        Wall wall;
        wall.pieces.insert(start);
        for (const int way : { 1, -1 }) {
            int hex = start;
            while (true) {
                const int next = step(hex, way * columns, way * rows);
                const int afterNext = step(next, way * columns, way * rows);
                if (solid.contains(next)) {
                    hex = next;
                } else if (solid.contains(afterNext)) {
                    wall.gaps.insert(next);
                    hex = afterNext;
                } else {
                    break;
                }
                wall.pieces.insert(hex);
            }
        }
        return wall;
    }

    // Everything joined to `start`: pieces on neighbouring hexes, and along a line over a gap of one.
    Wall connectedTo(const HexSet& solid, int start) {
        Wall wall;
        wall.pieces.insert(start);
        std::vector<int> open{ start };
        const auto reach = [&](int hex) {
            if (solid.contains(hex) && wall.pieces.insert(hex).second) {
                open.push_back(hex);
            }
        };
        while (!open.empty()) {
            const int hex = open.back();
            open.pop_back();
            for (const int neighbor : hexline::hexNeighbors(hex)) {
                reach(neighbor);
            }
            for (const auto& [columns, rows] : { std::pair{ 1, 0 }, std::pair{ -1, 0 }, std::pair{ 0, 1 }, std::pair{ 0, -1 } }) {
                const int next = step(hex, columns, rows);
                const int afterNext = step(next, columns, rows);
                if (!solid.contains(next) && solid.contains(afterNext)) {
                    wall.gaps.insert(next);
                    reach(afterNext);
                }
            }
        }
        return wall;
    }

    // The hexes under a row's odd columns, where its blockers stand.
    HexSet hexesBelowRow(const Wall& wall) {
        HexSet below;
        for (const HexSet* hexes : { &wall.pieces, &wall.gaps }) {
            for (const int hex : *hexes) {
                if (const int under = step(hex, 0, 1); hex % 2 != 0 && under != OFF_GRID) {
                    below.insert(under);
                }
            }
        }
        return below;
    }

} // namespace

std::vector<std::size_t> collect(const std::vector<Piece>& pieces, std::size_t seed, Extent extent) {
    if (seed >= pieces.size() || step(pieces[seed].hex, 0, 0) == OFF_GRID
        || (pieces[seed].role != Role::WALL && pieces[seed].role != Role::FENCE)) {
        return {};
    }
    const Role kind = pieces[seed].role;
    const int start = pieces[seed].hex;

    HexSet solid;
    for (const Piece& piece : pieces) {
        if (piece.role == kind) {
            solid.insert(piece.hex);
        }
    }

    Wall wall;
    HexSet blockersBelow;
    if (extent == Extent::CONNECTED) {
        wall = connectedTo(solid, start);
        blockersBelow = hexesBelowRow(wall);
    } else {
        // A corner piece belongs to two stretches; the longer one is taken.
        Wall row = straightThrough(solid, start, 1, 0);
        Wall column = straightThrough(solid, start, 0, 1);
        if (row.pieces.size() > column.pieces.size()) {
            wall = std::move(row);
            blockersBelow = hexesBelowRow(wall);
            // Some walls have a visible piece where the others have a blocker. One with another
            // piece under it is the start of a wall going the other way, and is left out.
            for (const int hex : blockersBelow) {
                if (solid.contains(hex) && !solid.contains(step(hex, 0, 1))) {
                    wall.pieces.insert(hex);
                }
            }
        } else {
            wall = std::move(column);
        }
    }

    std::vector<std::size_t> found;
    for (std::size_t i = 0; i < pieces.size(); ++i) {
        const Piece& piece = pieces[i];
        const bool inLine = wall.pieces.contains(piece.hex) || wall.gaps.contains(piece.hex);
        if ((piece.role == kind && wall.pieces.contains(piece.hex))
            || (piece.role == Role::DOOR && inLine)
            || (piece.role == Role::BLOCKER && (inLine || blockersBelow.contains(piece.hex)))) {
            found.push_back(i);
        }
    }
    return found;
}

namespace {

    // Pieces are told apart by their art, not by the proto's name, which a translation changes.
    std::string artNameOf(const MapObject& wall, resource::GameResources& resources) {
        std::string art;
        try {
            art = resources.frmResolver().resolve(wall.frm_pid);
        } catch (const std::exception& e) {
            spdlog::debug("WallRun: no art for FID {}: {}", wall.frm_pid, e.what());
            return {};
        }
        art.erase(0, art.find_last_of("/\\") + 1);
        std::ranges::transform(art, art.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return art;
    }

    constexpr std::string_view SHEET_METAL_ART = "tfe";

} // namespace

Role wallRoleOf(const MapObject& wall, resource::GameResources& resources) {
    // art/walls/block*.frm are the invisible pieces, fen*.frm and tfe*.frm Fallout 2's fences.
    const std::string name = artNameOf(wall, resources);
    if (name.starts_with("block")) {
        return Role::BLOCKER;
    }
    return name.starts_with("fen") || name.starts_with(SHEET_METAL_ART) ? Role::FENCE : Role::WALL;
}

bool isSheetMetal(const MapObject& wall, resource::GameResources& resources) {
    return artNameOf(wall, resources).starts_with(SHEET_METAL_ART);
}

} // namespace geck::wall_run
