# GECK Map Editor TODO

## Legacy F2_Mapper_Dims Missing Features

Audited and folded into **[docs/feature-gap-audit.md](docs/feature-gap-audit.md)** (2026-07-03).
Most of the old items here were wrong-premised: batch-property-editing and advanced-search are
features *neither* reference mapper actually has, and script-assignment + a template/prefab system
Gecko already ships. The one genuine Dims parity gap is the **minimap**. See the audit for the full
corrected list and the prioritized adopt backlog.

---

## Current TODO Items

### Usability

- [ ] Ctrl+C - copy object, Ctrl+V paste object

### Hex palette

- [ ] mark special hexes - unwalkable, wall, wall s.t. (shoot through)

### Execute map

- [ ] revert the change when the game closes
- [ ] (future maybe) Steam launch support — removed. Only the executable/GOG install type is
      supported now. Launching FO2 via `steam://run/<appid>` worked, but playtesting the *edited*
      map did not: the Steam path couldn't locate the install dir to copy the map into and patch
      `ddraw.ini`. Reviving it means resolving the Steam install path (parse
      `steamapps/libraryfolders.vdf` + `appmanifest_38410.acf`), then reusing the executable
      path's map-copy + ddraw.ini step. (Detection of a Steam-*installed* copy as a regular
      executable install is still supported.)

### Panels
- [ ] panels should be displayed above the SFML widget, so that when a panel is closed it doesn't cause redrawing of the SFML widget

### Presets
- [ ] TBD: paint a pattern of tiles

### Code Quality / Architecture
- [ ] Break up `EditorWidget` into smaller controllers/services for editing, input/tool orchestration, and rendering coordination
- [ ] Move application/workspace lifecycle out of `MainWindow` and into dedicated controllers or services
- [ ] Refactor map reading and writing into smaller section-level parsers/serializers and add round-trip coverage
- [ ] Replace placeholder inventory mutations with a shared model-backed inventory editing service used by all inventory UIs
- [ ] Remove remaining `const_cast` usage by fixing const-correctness and ownership boundaries

### Known bugs

- [ ] placing lights - light.frm
- [ ] scroll block drawing mode draws the rectangle in the isometric projection (diagonal) instead of screen projection
- [ ] file browser panel has issues with resizing. It is sometimes impossible to change its size or requires several clicks
- [ ] make sure changing elevations works with the recent changes (probably not)

### Game text encoding (done, to be checked in the program)

- [x] Non-English text shows as garbage (location, critter and item names, dialogs): `.msg` bytes are
      read without conversion and displayed as UTF-8. The editor must work with any language version.
      - Convert in one shared place when `.msg` files are read and written, not list by list.
      - Setting "Game text encoding": Auto (default) or manual 1250, 1251, 1252, 866, UTF-8; show what
        Auto picked, e.g. "Auto (1250)".
      - Auto order per file: UTF-8 (BOM or valid multi-byte text), then the language folder
        (french/german/italian/spanish: 1252, polish: 1250, russian: 866 or 1251 by byte distribution),
        otherwise (english and others) the Windows code page. A manual choice overrides all of it.
      - Save in the encoding the file was read in; lines that were not edited stay byte for byte.
      - Refuse to save a character the encoding does not have and name it; never write `?`.
      - Edited map names are currently written to `map.msg` as UTF-8 (seen in code, not reproduced).
      - Use the game's language folder instead of the hard-coded `text/english/`, falling back to
        `english` when a file is missing.
      - Check the other text sources too, e.g. the dialog preview converts text to Latin-1.

### Self-contained download (planned, not started)

- [ ] An installer that downloads the original's workflow, Python, critter kit and game packs from
      HogLord69's releases, so that the Tools menu works without the original beside it. The plan:
      [docs/installer-plan.md](docs/installer-plan.md).
