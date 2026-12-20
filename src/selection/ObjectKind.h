#pragma once

#include "format/map/MapObject.h"
#include "format/pro/Pro.h"
#include "util/Constants.h"
#include "util/Types.h"

namespace geck::selection {

/**
 * @brief Which selection-filter kind an object belongs to (see SelectionLayers::objectKinds).
 *
 * Decided from the PID alone, as the engine does. The markers come first because they share a proto
 * type with ordinary pieces: exit grids and scroll blockers are MISC, blocking hexes are SCENERY.
 */
inline ObjectKind objectKindOf(const MapObject& object) {
    if (object.isExitGridMarker()) {
        return ObjectKind::EXIT_GRID;
    }
    if (object.isScrollBlocker() || WallBlockers::isBlockingHexPid(object.pro_pid)) {
        return ObjectKind::BLOCKER;
    }

    switch (static_cast<Pro::OBJECT_TYPE>(object.objectType())) {
        case Pro::OBJECT_TYPE::ITEM:
            return ObjectKind::ITEM;
        case Pro::OBJECT_TYPE::CRITTER:
            return ObjectKind::CRITTER;
        case Pro::OBJECT_TYPE::SCENERY:
            return ObjectKind::SCENERY;
        case Pro::OBJECT_TYPE::WALL:
            return ObjectKind::WALL;
        default:
            return ObjectKind::OTHER;
    }
}

} // namespace geck::selection
