# Aliens: Dark Descent VR

Play *Aliens: Dark Descent* in a VR headset with head tracking, using your normal **mouse and keyboard**.

It is a profile for [UEVR](https://github.com/praydog/UEVR) with a script and a small plugin. It only changes the view and how the mouse is read. It does not change game files, saves, stats or difficulty.

- Head-tracked view over the whole battlefield
- A HUD you can move to a comfortable height
- A glowing marker in the 3D world that shows exactly where you will click, always in line with the crosshair on the HUD
- Hold right mouse to rotate the camera

## Install

You need the game on Steam, [UEVR](https://github.com/praydog/UEVR/releases) 1.05 or newer, and a PC headset that works with SteamVR.

1. Download [AliensDarkDescentGameSteam-Win64-Shipping.zip](https://github.com/Edgemodders/AliensDarkDescentVR/raw/main/dist/AliensDarkDescentGameSteam-Win64-Shipping.zip). Do not rename or unpack it.
2. With the game closed, start `UEVRInjector.exe`, choose **Import Config** and pick the zip.
3. Start SteamVR, then the game. In UEVR, choose **OpenXR**, select the game and click **Inject**.

If you downloaded the whole project instead, close the game and UEVR and run this in its folder:

```powershell
powershell -ExecutionPolicy Bypass -File install.ps1
```

[INSTALL.md](INSTALL.md) has the first steps in the headset, updating, uninstalling and fixes for common problems.

## Build

You only need this to change the plugin. With Visual Studio Build Tools 2022 (Desktop development with C++) installed:

```powershell
cmd /c .\build.bat
```

This runs the tests and makes `build\dark_descent_mouse.dll`. [BUILD.md](BUILD.md) explains the rest.

**Using Claude Code or another AI agent?** Open this folder in it and ask it to install or build the mod. [AGENTS.md](AGENTS.md) tells it how, and Claude Code reads that by itself.

## Controls

Everything not listed here works as in the normal game.

| Control | What it does |
|---|---|
| Move the mouse | Moves the crosshair and marker together |
| Hold right mouse and move | Rotates the camera |
| Hold left mouse on open ground and move | Pans the map |
| Hold middle mouse and drag | Sets which way the squad faces (right-drag in the normal game) |
| Hold `` ` `` and move the mouse, or use the wheel | Moves the HUD. The position is saved |
| Tap `` ` `` | Switches between your HUD position and UEVR's original one, lined up with the board |
| Tap Tab | Switches marine, as normal |
| Hold Tab and click | Makes the click go to the HUD, if a button does not react |
| F7 | Recenters your view |
| F8 | Shows the UEVR cursor |
| F10 | Flat screen on or off |
| Insert | UEVR menu |

Marker colours: yellow is normal, green means you can interact, red means you cannot do that there, blue means you are aiming a skill.

## Settings

Restart the game after changing these.

- `plugins\dark_descent_mouse.ini`: mouse buttons, pan speed, drag distance, HUD position and keys. Each line is explained in the file.
- `scripts\dark_descent_vr.lua`: marker size and height, and turning its colour changes on or off, in the `SETTINGS` block at the top.

Keep **Camera > Decoupled Pitch > Auto Adjust UI** switched on in the UEVR menu. The HUD height control needs it.

## Known limits

- Tested on one PC only: the Steam version, UEVR 1.05, SteamVR through OpenXR, and a Bigscreen Beyond headset. Other headsets should work but have not been tried. Other versions of the game may use a different exe name, which needs a renamed profile folder.
- A left click does nothing on a spot that a HUD button would cover on the flat screen. This prevents pressing a hidden button by accident. Move the camera a little.
- Prompts and icons floating over crates or marines are part of the HUD, so they look out of place while the HUD is raised. Tap `` ` `` to line them up.
- Left-drag panning has passed its automated tests but has not been confirmed in the game.
- A game or UEVR update can break it. Lines in `log.txt` that start with `[DarkDescentVR]` help find out why.

## Licence

[MIT](LICENSE). The UEVR plugin headers have their own notice in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

This is an unofficial fan project. It is not connected to the makers of the game or of UEVR.
