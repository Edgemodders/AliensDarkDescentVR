# Notes for AI agents

For Claude Code or any other coding agent asked to install, build or change this mod. People should read [README.md](README.md), [INSTALL.md](INSTALL.md) and [BUILD.md](BUILD.md).

## What this is

A UEVR profile for *Aliens: Dark Descent*: settings, a Lua script and a C++ plugin. It changes the view and how the mouse is read, and nothing else. Windows only. Run every command from the repo's root, in PowerShell.

## Rules

- **No gameplay or data changes.** Never touch game files, saves, stats or difficulty, and never write to the game's folder.
- Close the game and UEVR before installing. UEVR rewrites `config.txt` when the game closes, so an edit made while it runs is lost. `install.ps1` stops if either is running. Ask the user to close them; do not end them yourself, since a mission may be unsaved.
- The pointer's behaviour was tuned by hand in a headset. Do not change it as a side effect of other work.
- You cannot see the headset. Passing tests do not prove that it looks or feels right, so say what still needs a try in the game.

## Install it for the user

1. Check that these exist, and ask about any you cannot find:
   - The game, from Steam. Its exe must be called `AliensDarkDescentGameSteam-Win64-Shipping.exe`, because UEVR finds the profile by that name.
   - UEVR 1.05 or newer, from <https://github.com/praydog/UEVR/releases>. Use no other source.
   - SteamVR and a PC headset.
2. See what is installed now. This changes nothing:

   ```powershell
   powershell -ExecutionPolicy Bypass -File install.ps1 -Check
   ```

3. Install or update:

   ```powershell
   powershell -ExecutionPolicy Bypass -File install.ps1
   ```

   Exit code 0 means the files arrived and were compared. 1 means the game or UEVR is running. 2 means a file did not arrive. An update keeps the user's settings; `-ResetSettings` replaces them, so ask first. Earlier files are kept in `%APPDATA%\UnrealVRMod\DarkDescentVR-backups`.

4. Run `-Check` again. The DLL and the Lua script must both say `same as in this folder`.
5. Tell the user the steps under "Play" in INSTALL.md. Injecting UEVR and putting on the headset are theirs to do.

You do not need to build anything to install: the built plugin is in `profile\plugins`.

## Build it

Needs Visual Studio Build Tools 2022 with "Desktop development with C++". The script test also needs Python 3 and `lupa`.

```powershell
cmd /c .\build.bat        # C++ tests, then build\dark_descent_mouse.dll
pip install lupa
python -X utf8 tests\test_script.py profile\scripts\dark_descent_vr.lua
powershell -ExecutionPolicy Bypass -File tests\test_install.ps1
```

Each exits with 0 when it passes. `build.bat` finds the compiler itself, so no developer prompt is needed. It installs nothing.

To ship a changed plugin:

1. Copy `build\dark_descent_mouse.dll` to `profile\plugins`.
2. Run `powershell -ExecutionPolicy Bypass -File package.ps1`, which makes the zip in `dist` again.
3. Run `install.ps1` and ask the user to try it in the game.
4. Commit the DLL, the zip and the source together. The Checks workflow fails if the zip and `profile` differ.

A new build never has the same hash as the DLL in the repo, even from the same source, because the compiler writes the time into it. That is not a fault.

## Where to change what

| Change | File |
|---|---|
| Marker look, cursor hiding, HUD size | `profile\scripts\dark_descent_vr.lua` |
| Click, rotate and pan rules | `source\router.hpp` |
| HUD height and sideways position | `source\hud.hpp` |
| Where the crosshair points in the world | `source\aim.hpp` |
| Reading the mouse, UEVR callbacks, the `.ini` | `source\plugin.cpp` |
| Default settings | `profile\config.txt`, `profile\plugins\dark_descent_mouse.ini` |

`router.hpp`, `hud.hpp` and `aim.hpp` do not need the game, so they have tests. Add a test when you change a rule. Read "Things that were hard to find out" in BUILD.md before changing the cursor or HUD code.

Keep the files in `profile` byte for byte: `.gitattributes` turns off line ending changes there. `source\uevr_include` is UEVR's own code, so do not edit it.

## When something does not work

Read `%APPDATA%\UnrealVRMod\AliensDarkDescentGameSteam-Win64-Shipping\log.txt` after a run and look for `[DarkDescentVR]`.

- **No such lines:** UEVR did not load the script or plugin. Run `-Check` and look at the exe's name.
- **`ERROR` lines:** the script says which part failed. A game or UEVR update is the usual cause.
- **Lines but a wrong pointer or HUD:** `aim:` and `buttons:` lines show what the plugin decided. Check that Auto Adjust UI is on in UEVR's menu.

The log can hold the user's Windows name in paths. Remove it before posting the log anywhere.

## Do not suggest again

These were tried in the headset and dropped:

- A crosshair that follows the head ("look to click").
- Showing the crosshair only while Tab is held.
- Binding F5 or F9, which the game uses in missions.
