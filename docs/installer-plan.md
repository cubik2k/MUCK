# Plan: a self-contained cubik2k M.U.C.K. with its own installer

Status: **future work, not started** (2026-12-21). The map editor works without it; only the Tools
menu and other games' pieces need the original M.U.C.K. beside it.

## Goal

Whoever downloads this fork gets everything, the Tools menu and other games' pieces included,
without installing HogLord69's M.U.C.K. first. Nobody else's files are put on this repository: the
installer downloads them from HogLord69's own releases.

## What the original's download holds

`Install-MUCK.bat` of the original reads `MUCK-parts.json` from
https://github.com/HogLord69/MUCK/releases/latest and downloads each part it lists, checked by its
SHA256. An install of 2026-12-21 has nine parts:

| Part | What is in it |
|---|---|
| `MUCK-windows-x64.zip` | the program, and `workflow`, `python`, `critter_kit`, `stamps` |
| `MUCK-assets-Fallout-2.zip` | `workflow/base`: a working copy of Fallout 2 with the Restoration Project, for the tools |
| `MUCK-assets-Fallout-1`, `-Nevada`, `-Nevada-Extended`, `-Sonora`, `-Olympus-2207`, `-Resurrection`, `-Story-of-the-Jackal` | `games`: other games' pieces |

About 6 GB unpacked. The tools are found in Preferences > Mod Tools, else in `workflow` beside
`MUCK.exe`, else in a folder above it (`ModToolsRunner::resolveRoot`).

## Stage 0. Look before changing anything

1. Read `MUCK-parts.json` of the current release and how HogLord69 names his release tags.
2. `workflow/config.json` has `"gecko": "../gecko.exe"` while the program is `MUCK.exe` now: find out
   how the tools start the editor.
3. Look through `workflow` for absolute paths.
4. Check the licences of `workflow`, `critter_kit` (it carries Blender) and the game packs; for the
   installer it is enough that they may be downloaded from HogLord69's releases.
5. Check that the full-download detection (`ui/assets/BundledSetup`) recognises the new layout.

## Stage 1. `Install-MUCK-cubik2k.bat`

Made from the original's `Install-MUCK.bat` (Apache 2.0, credited), working the same way: it
downloads only the parts that are missing or changed, checks each SHA256, and carries on where it
stopped.

- `MUCK-cubik2k-parts.json`, in this fork's release, lists this fork's program from its own release,
  and HogLord69's parts by full address **of one tested release**, so that a new release of his does
  not come in untested.
- From HogLord69's main part only `workflow`, `python`, `critter_kit`, `stamps`, `Map workflow.bat`
  and `Set up other games.bat` are unpacked; not his program and not `Update MUCK.bat`.
- Game packs: all of them, as in the original, or a choice (to be decided).
- The user's own files are never written over: `workflow/config.json`, `workflow/mod`, `build` and
  the user's mod, as in the original.
- Run inside an installed folder, the same file updates it.

## Stage 2. Program changes

1. Its own settings folder (e.g. `%LOCALAPPDATA%\MUCK-cubik2k`), with the settings of
   `%LOCALAPPDATA%\gecko\gecko` copied once at the first start, so that the original and this fork
   stop changing each other's settings (to be decided).
2. Whatever stage 0 shows: the program's name for `workflow`, the full-download detection.
3. Logic tests for moving the settings.

## Stage 3. Release

- `pakuj.ps1` also writes `MUCK-cubik2k-parts.json` with the sums.
- The release holds the installer, the parts list and the program's zip; the zip stays for those
  who have the original.
- README, the zip's `README.txt` and CHANGES.md say how to install and where the parts come from.
  Version 1.2.0.

## Stage 4. Moving over on the author's PC

1. Install into a new folder (e.g. `D:\MUCK_cubik2k`); `D:\MUCK_PL` stays for building.
2. Carry over the own files from the original's `workflow`: `config.json`, `mod`.
3. Check the Tools menu, other games' pieces and the WM1 mod.
4. Only then remove the original's folder.

## Stage 5. Tests

- Install into an empty folder on a PC without the original.
- Stop a download and run the installer again.
- An update leaves the user's own files in `workflow` as they are.
- The Tools menu, Set up other games, and other games' pieces in the palette.

## To decide

1. All game packs, or a choice?
2. Its own settings folder: yes or no?
3. Install folder on the author's PC.
