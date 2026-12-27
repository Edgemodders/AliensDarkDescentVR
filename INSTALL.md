# Install

## You need

- *Aliens: Dark Descent* on Steam
- [UEVR](https://github.com/praydog/UEVR/releases) 1.05 or newer
- A PC VR headset working with SteamVR

## Install the profile

If you already have a UEVR profile for this game, back it up first. Installing replaces its settings.

**With the zip (easiest)**

1. Start `UEVRInjector.exe` with the game closed.
2. Choose **Import Config** and pick `AliensDarkDescentGameSteam-Win64-Shipping.zip`. Do not rename the zip: UEVR uses its name to find the game.
3. UEVR warns that the profile contains a plugin (a DLL). That is this mod's mouse control. Its source code is in the `source` folder.

**With the script**

Download or clone the whole project, close the game and UEVR, and run this in its folder:

```powershell
powershell -ExecutionPolicy Bypass -File install.ps1
```

It backs up what was there to `%APPDATA%\UnrealVRMod\DarkDescentVR-backups`. Run it again to update: your own settings stay. Add `-ResetSettings` to go back to this mod's settings, or `-Check` to see what is installed.

**By hand**

1. Close the game and UEVR.
2. Press Windows+R, type `%APPDATA%\UnrealVRMod` and press Enter.
3. Make a folder named `AliensDarkDescentGameSteam-Win64-Shipping`.
4. Copy everything inside this project's `profile` folder into it.

## Play

1. Start SteamVR and put on the headset.
2. Start the game and wait for the menu.
3. In UEVR, choose **OpenXR**, select the game in the list and click **Inject**.
4. Close the UEVR menu with **Insert** if it is open, look straight ahead and press **F7** to recenter.
5. In a mission, hold `` ` `` (under Esc on US keyboards) and use the mouse wheel to set the HUD height.

On other keyboard layouts, change `Key=` in the `[Hud]` section of `plugins\dark_descent_mouse.ini`.

## Uninstall

Run `powershell -ExecutionPolicy Bypass -File install.ps1 -Uninstall`, or delete the folder `%APPDATA%\UnrealVRMod\AliensDarkDescentGameSteam-Win64-Shipping`. The game itself was never changed.

## If something is wrong

- **No VR picture:** start SteamVR before you inject.
- **No marker or crosshair changes:** check that the `scripts` and `plugins` folders are directly inside the profile folder.
- **The HUD will not move up or down:** switch on **Camera > Decoupled Pitch > Auto Adjust UI** in the UEVR menu.
- **Anything else:** look for `[DarkDescentVR]` in `log.txt` in the profile folder.
