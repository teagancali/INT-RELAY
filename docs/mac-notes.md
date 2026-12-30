# Building INT RELAY on a Mac

**The Mac version is built.** The [Mac guide](../macos/README.md) says how to build it, how it works and how it differs from Windows. These are the notes it was planned with. The rules on releases below still apply. One thing changed: it is for Apple silicon only.

## To do next time on the Mac: the fixes from 2026-12-30

Six bugs were fixed on Windows, on the branch `pc-fixes` (commit `55130a2`, made on top of `a0cccde`). They have **not been built or tried on a Mac**. The plan is to bring them in along with the next new features.

The Mac app is built from the same files in `src/`, so nothing has to be written again. Get the branch, build it and check it:

```sh
git status                 # save or commit any unfinished Mac work first
git fetch origin
git switch main && git pull
git switch -c next-version
git merge origin/pc-fixes
bash macos/build.sh --test
```

These four change what the Mac app does. Check each one on screen:

- [ ] **Newswire clock** (`wire.cpp`, `wire.hpp`, `main.cpp`). Set a home city in another time zone. The city shows its own time and the Mac's clock says LOCAL. With a home city in the Mac's own time zone there is one clock, with the city's name. Until the weather has loaded there is only LOCAL.
- [ ] **Smallest Newswire window** (`wire.cpp`, `Wire::render`). Make the window as narrow as it goes. Below 650 points there is one column: Live wire, Top stories and Reader. Risk watch and Military aircraft come back when the window is wider.
- [ ] **Close the gaps** (`panel-board.hpp`, `tidy`). Use it until no panel moves, then once more. One Undo takes back the last real change.
- [ ] **Tour with `widgetOff`** (`welcome.inc`, `guideText`). Close the app, set `"widgetOff": true` in the settings file and open the Quick tour. Pages 4 and 5 describe the buttons that are there. Set it back afterwards.

These two should change nothing on a Mac:

- [ ] **Names in a narrow Newswire** (`wire.cpp`). The Mac already had this. Its `#ifdef __APPLE__` lines were removed so that Windows uses the same code. Check that Risk watch, Military aircraft, Shipping chokepoints and the Reader look as before.
- [ ] **`--quit`** (`main.cpp`). It was for PowerShell on Windows.

`src/tests/test.cpp` has a new check for the clock, and `build.sh --test` runs it.

When all of it passes, merge into `main`, change the version in `src/version.h`, and give "Next version" in the [changelog](CHANGELOG.md) its number. Test Windows again with `windows/build.ps1` if shared files changed. Then release the Windows and Mac ZIPs together. Delete this section when it is done.

## Set up the Mac

1. Install Apple's command line tools. Accept the window that opens.

   ```sh
   xcode-select --install
   ```

2. Get the project.

   ```sh
   git clone https://github.com/teagancali/INT-RELAY.git
   cd INT-RELAY
   git switch -c mac-version
   ```

3. Check that `src/version.h` says 0.6.0 or later. Older versions do not have the Dashboard screen saver, its layout settings or the updater.

Requirements: the macOS 15 SDK or newer. The app itself is meant to run on macOS 13 and later.

## Where things stand

INT RELAY is a Windows program (C++17, Win32, GDI and GDI+). It began as a fork of NORAD@home 1.30.0, which had a Mac app. That Mac code was removed from INT RELAY, but commit `76427f4` in this repository still has all of it:

- `macos/`: 20 files, about 3,900 lines, with the window, settings, sensors, drawing layer and build script
- `__APPLE__` sections inside many files in `src/`, which `macos/` depends on
- `.github/workflows/mac.yml`: builds and tests on GitHub's own Macs

The old Mac app had the map, a simpler "Readings" page, the widget, the full-screen saver and settings. These parts of INT RELAY have never had a Mac version:

| Part | Windows code |
| --- | --- |
| Dashboard with movable panels | `panel-board.hpp`, `panel-grid.hpp`, `starter-layout.hpp` |
| Newswire and Prediction Odds | `wire.cpp`, `wire.hpp`, `wire-window.inc`, `wire-feeds.inc` |
| Local, National and World views, places menu, Replay | `map-views.inc`, `map-chips.inc` |
| Night mode | `night-window.inc` |
| Welcome screen and tour | `welcome.inc` |
| About page | `settings.cpp` |
| Dashboard screen saver, with its own layout and world clocks | `screensaver.cpp` (`SaverBoard`, `renderBoard`, `boardClocks`), `map-chips.inc` (`editSaver`) |
| Screen saver style and layout menus, and "Readings shown" for the widget | `settings.cpp`, `main.cpp` |
| Update check and Update button | `updater.cpp`, `updater.hpp`, `main.cpp` (`pollUpdate`) |

## First step: prove the Mac can build the old app

This separates problems with the Mac from problems with the port. It uses a second folder and leaves the project alone.

```sh
git worktree add ../old-mac 76427f4
cd ../old-mac
bash macos/build.sh --test
open "build/NORAD@home.app"
```

## Then the port

1. **Bring back the Mac folder.** `git checkout 76427f4 -- macos`
2. **Bring back the `__APPLE__` sections by hand.** Do not check out old copies of `src/`, because that would undo INT RELAY's changes. List them with `git grep -n __APPLE__ 76427f4 -- src`, and compare a file with `git diff 76427f4 -- src/data.cpp`. Keep the Windows side unchanged.
3. **Rename it.** In `Info.plist` and `build.sh`: name INT RELAY, a new bundle identifier, version from `src/version.h`. Use a new settings folder, `~/Library/Application Support/INT RELAY/`, so an installed NORAD@home is not touched.
4. **Get it to compile.** `build.sh` lists its source files by name. Files added since then need to be added or given a Mac version.
5. **Map, welcome screen and About page.** Enough to start testing.
6. **Dashboard.** `panel-grid.hpp` (where panels go) and `starter-layout.hpp` (the default layout) have no window code and should carry over. `panel-board.hpp` draws and handles the mouse with Win32.
7. **Newswire and Prediction Odds.** The requests in `wire-feeds.inc` and the sorting, grouping and risk scores in `wire.cpp` are mostly plain C++. The drawing uses GDI and GDI+.
8. **Screen saver.** The Dashboard style draws the same panels as the Dashboard, so do it after step 6. The mirrored reflection was removed on purpose. Do not bring it back from the old Mac code.
9. **Updater.** See below. Leave it out of the first Mac builds.
10. **ZIP and release.**

## Updates and releases

The Windows app asks GitHub for the project's latest release and expects a file named `INT-RELAY-<version>.zip` in it, with the version matching the tag. So:

- **Never publish a release with only the Mac file.** It would become the latest release, and Windows copies could not update from it.
- Put both files in one release, and name the Mac one `INT-RELAY-<version>-mac.zip`. The Windows app ignores other names.
- To share a Mac test build before then, mark the release as a pre-release. GitHub leaves those out of "latest".

`updater.cpp` is Windows only: WinHTTP, BCrypt, `tar.exe`, task dialogs and swapping two `.exe` files. The version and release checks in `parseRelease` can be shared. A Mac version needs its own download, SHA-256 check and window, and has to replace the whole `.app` folder. Keep these rules:

- Refuse a download whose size or SHA-256 does not match what GitHub lists.
- Never touch settings or layouts.
- Put the old version back if the new one does not start.
- Offer each new version once at launch. Stay quiet when offline.

`macos/updater.mm` follows these rules.

## Things likely to go wrong

- `wchar_t` is 4 bytes on a Mac and 2 on Windows. Anything that writes text to a file or counts characters needs a check.
- `macos/quartz.hpp` imitates only the GDI+ calls the old app used. Newer code uses more, including `saved-font.hpp`, `stamp.hpp`, the Newswire charts and gradient fills.
- `macos/macos-platform.hpp` imitates a small part of Windows. Plain GDI drawing (`HDC`, `ExtTextOutW`, `BitBlt`) is not in it, and the Newswire and the top bar are built on that.
- Fonts such as Bahnschrift, Segoe UI and Segoe Fluent Icons do not come with a Mac. Pick Mac fonts, and SF Symbols for the icons.
- `screensaver.cpp` draws the Dashboard into a Windows bitmap (`CreateDIBSection`), so it needs a Mac drawing surface.
- The Mac build used C++20 and Windows uses C++17. Shared code has to compile as both.
- CPU, GPU and fan sensors work differently. The old notes in `macos/README.md` say which readings a Mac can give.

## Keep the same behaviour

- A new copy has no saved cities. It asks for a home base, then shows the short tour.
- The first Dashboard is the "Default" layout from `starter-layout.hpp`.
- Panels keep their place while their data is missing.
- The screen saver follows the Dashboard unless it is given a layout. "Customize layout" makes a separate copy called "Screen saver", so changes there leave the Dashboard alone.
- Old settings files without the new screen saver keys open with the Dashboard style.
- Odds with a gap over 15 points between bid and ask are left out, because nobody is really trading them.
- Flight lookups stay within 480 in any 24 hours. The Mac keeps its own count, so running both computers on one internet connection can reach the provider's limit sooner.
- When that limit runs out, Air Traffic says so and gives the time flights return (`FlightGrid::caption`).
- The name and the white dish logo stay as they are.
- Keep the MIT license notice, the credit to NORAD@home and Chris Toumanian, and the credit to Teagan Cali on the About page.

## Checks

- `src/tests/panel-grid.cpp` is plain C++ and should run on the Mac as it is: `clang++ -std=c++17 src/tests/panel-grid.cpp -o /tmp/panel-grid && /tmp/panel-grid`
- `src/tests/updater.cpp` is Windows only. Its release checks are worth copying for a Mac updater.
- `macos/build.sh --test` runs the old Mac self-test. `--smoke` on the built program opens and closes its windows.
- After changing shared files in `src/`, build and test on Windows again with `windows/build.ps1`.

## Opening the app

The Mac that builds the app can open it directly. It is not signed with a paid Apple Developer ID, so on other Macs the downloaded copy may be blocked until the owner allows it in System Settings, Privacy & Security.
