# Changes in cubik2k's fork

Modified from [HogLord69/MUCK](https://github.com/HogLord69/MUCK), commit `87ae844` of 2026-12-19, under the same [Apache License 2.0](LICENSE). The history of this repository shows each change line by line.

## 1.1.0 (2026-12-20)

### Added

- **A selection filter by kind of object**: the toolbar's **Only** menu, and a checkbox for each kind in the selection menu, which stays open while they are ticked.
- **Selecting a wall or fence**: its straight stretch with a double-click, all that is joined to it with a third click.
- **Selecting a floor**: a room's with a double-click, the whole building's with a third click, found by the walls around it.
- The same commands on the map's right-click menu.

### Fixed

- A mod's files were passed over for the game's own when their folder or file names differed in case (`Scripts` and `scripts`). They are matched without case now, and listed once.
- Maps whose extension is in capitals (`.MAP`) were missing from Browse Maps.
- A selection box showed floor and roof tiles as about to be selected when their layers were off.
- Select All took objects on hidden layers too.

### Files

Added:

- `src/editor/helper/FloorArea.h`, `src/editor/helper/FloorArea.cpp`
- `src/editor/helper/WallRun.h`, `src/editor/helper/WallRun.cpp`
- `src/selection/ObjectKind.h`
- `tests/general/test_data_file_system.cpp`, `tests/general/test_floor_area.cpp`, `tests/general/test_wall_run.cpp`
- `CHANGES.md`

Modified:

- `CMakeLists.txt`, `README.md`, `src/CMakeLists.txt`, `src/version.h.in`, `tests/CMakeLists.txt`
- `src/editor/helper/ObjectQueries.h`, `src/editor/helper/ObjectQueries.cpp`
- `src/resource/DataFileSystem.h`, `src/resource/DataFileSystem.cpp`, `src/resource/FrmResolver.cpp`
- `src/selection/SelectionManager.h`, `src/selection/SelectionManager.cpp`
- `src/ui/core/EditorWidget.h`, `src/ui/core/EditorWidget.cpp`
- `src/ui/core/MainWindow.h`, `src/ui/core/MainWindow.cpp`
- `src/ui/dialogs/AboutDialog.cpp`, `src/ui/widgets/WelcomeWidget.cpp`
- `src/util/Constants.h`, `src/util/Types.h`
- `tests/general/test_selection_manager.cpp`
