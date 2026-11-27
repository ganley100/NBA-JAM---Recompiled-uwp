# NBA JAM Recomp on Xbox One / Series (Dev Mode)

Two separate UWP apps, each with its own tile, save data and ROM folder:

| App | Package | Game |
|---|---|---|
| **NBA JAM** | `NBAJam.appx` | NBA JAM (1993), rev 3.01 |
| **NBA JAM Tournament Edition** | `NBAJamTE.appx` | NBA JAM T.E., rev 4.0 |

Each app opens straight into its game. If the ROMs are missing, it shows a screen that says which
files it needs and where to put them.

**No game data is included.** You copy your own ROM files to the console (see step 3).

## 1. Get the packages

Download the **NBAJam-Xbox-UWP** and **NBAJamTE-Xbox-UWP** artifacts from the latest
*Xbox UWP* run on the repository's Actions tab, or build them yourself (see *Building* below).
Each one contains:

```
NBAJam.appx                      (or NBAJamTE.appx)
Dependencies/Microsoft.VCLibs.x64.14.00.appx
NBAJamRecomp.cer                 (self-signed certificate; optional on Xbox)
```

## 2. Install with the Xbox Device Portal

1. Put the console in Developer Mode and open **Dev Home**. Turn on the Device Portal and note
   the address it shows (for example `https://192.168.1.50:11443`).
2. On a PC, open that address in a browser and go to **Home > My games & apps > Add**.
3. Choose `NBAJam.appx`, click **Next**, add the dependency
   `Dependencies/Microsoft.VCLibs.x64.14.00.appx`, then click **Start** to install.
4. Repeat for `NBAJamTE.appx`.
5. **Recommended:** in Dev Home or the Device Portal, open the app's details (on the app's
   tile: *View details*, or right-click it in the list) and change **App type** from *App* to
   **Game**. As a *Game*, the app gets far more CPU and GPU time and the full screen.

## 3. Copy your ROMs

Start one of the apps once. It creates this folder, which **both** apps read:

**`D:\DevelopmentFiles\NBAJamRecomp\roms`**

You can reach it two ways:

* **Device Portal:** File explorer > **DevelopmentFiles** > NBAJamRecomp > roms, then **Upload**.
* **From a PC on the same network:** open `\\<console IP>\DevelopmentFiles` in File Explorer. Dev
  Home shows the user name and password under *Remote Access* / *Manage Xbox network credentials*.

| App | Files it accepts |
|---|---|
| NBA JAM | MAME romset `nbajam.zip` |
| NBA JAM T.E. | MAME romset `nbajamte.zip` |

Files are found by CRC32, so the file names don't matter. ZIP files work as they are, and so do
subfolders.

If the app can't reach DevelopmentFiles, its screen shows the fallback folder instead:
*File explorer > LocalAppData > NBAJamRecomp.NBAJam_... > LocalState > roms*, one per app.
That `LocalState` folder also holds `nbajam_recomp.ini` (settings), `saves/` (NVRAM, high
scores), `screenshots/` and `nbajam_recomp.log`. The log has a line saying whether the
DevelopmentFiles folder could be opened.

## Controls (Xbox controller)

| Button | Action |
|---|---|
| Left stick / D-pad | move |
| A (or Y) | shoot / jump |
| B | pass / steal |
| X, RB, LB or RT | turbo |
| Menu (Start) | start |
| View (Back) | insert coin |
| View + Menu together | back to the app's menu |

On the app's menu: **A** to play, **B** to go back, **Y** for online play.
Up to 4 controllers are supported.

## Notes

* UWP has no desktop OpenGL, so the video goes through SDL's Direct3D 11 renderer. The CRT
  shaders of the PC version are not available; scanlines are drawn as an overlay instead.
* Online play (UDP) works between consoles and PCs that have the same ROMs. In Dev Mode, the
  console's firewall may block incoming connections, so it's easier to have the PC host.
* Each app has its own LocalState folder, so ROMs, settings and saves are not shared between
  NBA JAM and T.E.

## Building

You need Windows with Visual Studio 2022, its *Universal Windows Platform development* workload
and CMake 3.21 or later. SDL 2.30.9 is downloaded when you configure.

```bat
cmake -S platform/uwp -B build/uwp -G "Visual Studio 17 2022" -A x64 ^
      -DCMAKE_SYSTEM_NAME=WindowsStore -DCMAKE_SYSTEM_VERSION=10.0
cmake --build build/uwp --config Release -- /p:GenerateAppxPackageOnBuild=true ^
      /p:AppxPackageSigningEnabled=true /p:PackageCertificateThumbprint=<thumbprint>
```

The certificate's subject must be `CN=NBAJamRecomp`, which is the package publisher. Change it
with `-DNBAJAM_PUBLISHER=...`. `.github/workflows/xbox-uwp.yml` shows how to make a
self-signed certificate. The packages are written to `build/uwp/AppPackages/<app>/`.

To redraw the tile and splash images: `python3 tools/uwp_assets.py` (needs Pillow).
