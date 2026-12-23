# Changes in cubik2k's fork

Modified from [HogLord69/MUCK](https://github.com/HogLord69/MUCK), commit `87ae844` of 2026-12-19, under the same [Apache License 2.0](LICENSE). The history of this repository shows each change line by line.

## 1.1.5 (2026-12-23)

### Added

- World map: an area's size can be changed, Small, Medium or Large, under **Position and size**. Its circle grows from the top-left corner that `world_pos` sets, as the game draws it. **Save city.txt** changes only the `size` lines beside the `world_pos` ones, and adds the key under the section header when an area has none; **Revert** drops the changes. Files: `src/writer/city/CityTxtWorldPos.h`, `src/writer/city/CityTxtWorldPos.cpp`, `src/editor/worldmap/WorldMapScene.h`, `src/editor/worldmap/WorldMapScene.cpp`, `src/ui/worldmap/WorldMapWidget.h`, `src/ui/worldmap/WorldMapWidget.cpp`, `tests/general/test_city_world_pos.cpp`, `tests/general/test_worldmap_scene.cpp`.

### Fixed

- A map saved under a new name kept the old name in its header, and the game finds a map in maps.txt by that name: a copy of a map was taken for the map it was made from. Every save (Save, Save As, Play, and the `gecko-cli` commands that write maps) now writes the name of the file it saves to, upper-cased as the original mapper does. The **Filename** field in Map Header shows it and is no longer edited by hand. Files: `src/writer/map/MapWriter.h`, `src/writer/map/MapWriter.cpp`, `src/state/MapSaveService.cpp`, `src/ui/core/EditorWidget.cpp`, `src/ui/panels/MapInfoPanel.cpp`, `src/cli/MapEditTools.cpp`, `src/cli/MapGenerator.cpp`, `tests/CMakeLists.txt`, `tests/general/test_map_header_filename.cpp`.

## 1.1.4 (2026-12-21)

### Fixed

- World map: a second **Save city.txt** in one session put the areas moved before the first save back where they were, as each save started from city.txt as it was read. Each save now starts from the last one. Files: `src/editor/worldmap/WorldMapScene.h`, `src/ui/worldmap/WorldMapWidget.cpp`, `tests/general/test_worldmap_scene.cpp`.

## 1.1.3 (2026-12-21)

### Fixed

- Names of places, critters and items, and dialogs, in a language other than English showed wrong letters: the game's `.msg` texts were shown as UTF-8 whatever their code page. They are converted when read, and back when saved, in the encoding they were read in; lines that were not edited stay as they were, with their line ends and a UTF-8 BOM. A letter the file's encoding hasn't got is not saved, and the message names it. Files: `src/util/TextEncoding.h`, `src/util/TextEncoding.cpp`, `src/format/msg/Msg.h`, `src/format/msg/Msg.cpp`, `src/reader/msg/MsgReader.cpp`, `src/writer/msg/MsgSerializer.cpp`, `src/resource/MapNameEditor.cpp`, `src/CMakeLists.txt`, `tests/CMakeLists.txt`, `tests/general/test_text_encoding.cpp`, `tests/general/test_msg_roundtrip.cpp`.
- The dialogue preview draws a letter with the game font's glyph for the texts' code page, not Latin-1's. File: `src/ui/dialogs/DialogueScreenWidget.cpp`.

### Added

- **Game text encoding** in Preferences, on the Text Editor tab: Auto, 1250, 1251, 1252, 866 or UTF-8. Auto takes UTF-8 when a file is in it, else the language folder (`text/polish` is 1250, `text/russian` 866 or 1251), else the code page of Windows, and shows what it picked. Files: `src/ui/Settings.h`, `src/ui/Settings.cpp`, `src/ui/dialogs/SettingsDialog.h`, `src/ui/dialogs/SettingsDialog.cpp`.
- Texts are read from the language of `fallout2.cfg` (`language` in `[system]`), from `text/english` when that folder hasn't got a file. Files: `src/resource/DataFileSystem.h`, `src/resource/DataFileSystem.cpp`, `src/resource/ResourceRepository.h`, `tests/general/test_data_file_system.cpp`.

## 1.1.2 (2026-12-21)

The **About** window is shorter, so that it fits smaller screens, and links to this list. File: `src/ui/dialogs/AboutDialog.cpp`.

### Added

- World map: a filter for the areas, all of them, those known at start or those hidden at start, and **Only the mod's**, which leaves the areas a mod adds or changes. Files: `src/editor/worldmap/WorldMapScene.h`, `src/editor/worldmap/WorldMapScene.cpp`, `src/ui/worldmap/WorldMapView.h`, `src/ui/worldmap/WorldMapView.cpp`, `src/ui/worldmap/WorldMapWidget.h`, `src/ui/worldmap/WorldMapWidget.cpp`, `src/resource/DataFileSystem.h`, `src/resource/DataFileSystem.cpp`, `tests/general/test_data_file_system.cpp`.
- World map: an area can be moved, by typing its X and Y or by dragging it with **Move areas with the mouse** ticked. **Save city.txt** changes only the `world_pos` lines and keeps a copy of the file as it was, **Revert** drops the moves, and quitting with unsaved moves asks first. Files: `src/writer/city/CityTxtWorldPos.h`, `src/writer/city/CityTxtWorldPos.cpp`, the world map files above, `src/ui/core/MainWindow.cpp`, `src/CMakeLists.txt`, `tests/CMakeLists.txt`, `tests/general/test_city_world_pos.cpp`.

## 1.1.1 (2026-12-20)

### Added

- **Ctrl+1**, **Ctrl+2** and **Ctrl+3** switch to elevation 1, 2 and 3, as in gecko. When the map has no such elevation, a message over the map and in the status bar says so. Files: `src/ui/core/MainWindow.h`, `src/ui/core/MainWindow.cpp`, `src/ui/core/EditorHints.h`, `src/ui/core/EditorHints.cpp`, `tests/qt/test_editor_hints.cpp`, `tests/qt/test_ui_regressions.cpp`.
- The scroll blocker rectangle shows that it is on: a tick in the Edit menu, the selection menu's text and a hint in the status bar. **Esc**, a right-click or another tool ends it, besides **B**, and the selection filter set before comes back. Files: `src/ui/input/InputHandler.h`, `src/ui/input/InputHandler.cpp`, `src/ui/core/EditorWidget.h`, `src/ui/core/EditorWidget.cpp`, `src/ui/core/MainWindow.h`, `src/ui/core/MainWindow.cpp`, `src/ui/core/EditorHints.h`, `src/ui/core/EditorHints.cpp`, `tests/qt/test_input_handler.cpp`, `tests/qt/test_editor_hints.cpp`, `tests/qt/test_ui_regressions.cpp`.
- **Selection Panel** on the map's right-click menu, when one thing is selected: opens the panel, or brings it in front of the tabs that cover it, and hides it when it is in view. Files: `src/ui/core/MainWindow.h`, `src/ui/core/MainWindow.cpp`, `src/ui/core/EditorWidget.cpp`, `tests/qt/test_ui_regressions.cpp`.

### Fixed

- The dialogue editor could show the wrong talking head or background: when another was picked while one was still loading, the late answer replaced it. By [cambragol](https://github.com/cambragol/MUCK), commit `1144044`. File: `src/ui/dialogs/DialogueEditorDialog.cpp`.
- The scroll blocker rectangle ran diagonally instead of along the dragged rectangle. It follows the rectangle now, is undone in one step, and skips hexes that already hold a scroll blocker. From [gecko](https://github.com/JanSimek/gecko), commit `a89e980`. Files: `src/editor/HexagonGrid.h`, `src/editor/HexagonGrid.cpp`, `src/ui/core/EditorWidget.cpp`, `tests/general/test_hexagon_grid.cpp`.
- What was selected on one elevation stayed selected after a change to another, so Delete or Rotate could act on objects out of sight. From gecko, the same commit. File: `src/ui/core/EditorWidget.cpp`.
- Messages in `.msg` files whose text runs over several lines were lost. From gecko, commit `9e9ad0a`. Files: `src/reader/msg/MsgReader.cpp`, `tests/general/test_msg_roundtrip.cpp`, `tests/general/test_reading_msg.cpp`.
- Light sources were invisible and could not be clicked, as their art is one transparent pixel. The editor shows a marker on their hex; the map and pictures made of it are unchanged. After the description of gecko's pull request 183. Files: `src/editor/Object.h`, `src/editor/Object.cpp`, `src/rendering/MapSpriteLoader.h`, `src/rendering/MapSpriteLoader.cpp`, `src/ui/core/EditorController.cpp`, `src/util/Constants.h`, `tests/CMakeLists.txt`, `tests/general/test_light_markers.cpp`.

### Version

- The version, and what it adds, in `CMakeLists.txt`, `README.md` and `src/ui/dialogs/AboutDialog.cpp`.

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
