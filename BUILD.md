# Build

You only need this to change the plugin. A built copy is in `profile\plugins`.

## You need

- Windows 10 or 11, 64-bit
- [Visual Studio Build Tools 2022](https://visualstudio.microsoft.com/downloads/) with **Desktop development with C++**
- Python 3 and `pip install lupa`, only for the script test

The UEVR 1.05 plugin headers are included in `source\uevr_include`.

## Commands

Run these in the project folder. In PowerShell, write `cmd /c .\build.bat`.

```bat
build.bat            runs the C++ tests, then builds the plugin
build.bat tests      only the tests
build.bat plugin     only the plugin
python -X utf8 tests\test_script.py profile\scripts\dark_descent_vr.lua
powershell -ExecutionPolicy Bypass -File tests\test_install.ps1
```

The plugin ends up in `build\dark_descent_mouse.dll`. To use it, close the game and copy it to `profile\plugins` and to `plugins` in your installed UEVR profile.

To make the zip for players:

```bat
powershell -ExecutionPolicy Bypass -File package.ps1
```

Add `-Check` to see whether the zip in `dist` still matches the `profile` folder. GitHub runs all of these on each push.

## What is where

| File | Purpose |
|---|---|
| `profile\` | Exactly what gets installed |
| `profile\scripts\dark_descent_vr.lua` | Draws the marker and crosshair, and fits the HUD to the game camera |
| `source\plugin.cpp` | Connects everything to UEVR and the game |
| `source\router.hpp` | Decides whether a mouse press is a click, a rotate or a pan |
| `source\hud.hpp` | HUD height and sideways position |
| `source\aim.hpp` | Keeps the crosshair and marker on one line of sight |
| `install.ps1` | Installs, updates or removes the profile |
| `package.ps1` | Makes the zip for players |
| `tests\` | Tests that run without the game |

## How the pointer works

The mouse moves the crosshair on the HUD. The plugin draws a line from your eye through the crosshair to the board, works out which pixel of the game's own flat camera sees that spot, and puts the real mouse there. The game then handles the click as usual.

## Things that were hard to find out

- Unreal ignores the position of a mouse cursor's outer widget, so the script moves the part inside it (`WS_Cursor`).
- The game loads a second cursor when you open the map, so the script moves every loaded cursor.
- UEVR takes the HUD tilt from the camera pitch and then drops that pitch for the 3D view. The plugin changes the pitch just before that step, which is why only the HUD moves.
- UEVR rewrites `config.txt` when the game closes. Edit it only while the game and UEVR are closed.
- The game uses F5 and F9 itself, so do not bind those.
