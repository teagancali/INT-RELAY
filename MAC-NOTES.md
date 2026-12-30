# Building INT RELAY on a Mac

Notes for starting the Mac version. Nothing here has been built yet. If you use Claude Code on the Mac, open the project folder and say: "Read MAC-NOTES.md and start the Mac version."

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

3. Check that `src/version.h` says 0.5.1 or later. Version 0.5.0 does not have the new Prediction Odds panel, default Dashboard, places menu or Military only switch.

Requirements: the macOS 15 SDK or newer. The app itself is meant to run on macOS 13 and later, on Apple silicon and Intel.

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
8. **ZIP, GitHub build and release.**

## Things likely to go wrong

- `wchar_t` is 4 bytes on a Mac and 2 on Windows. Anything that writes text to a file or counts characters needs a check.
- `macos/quartz.hpp` imitates only the GDI+ calls the old app used. Newer code uses more, including `saved-font.hpp`, `stamp.hpp`, the Newswire charts and gradient fills.
- `macos/macos-platform.hpp` imitates a small part of Windows. Plain GDI drawing (`HDC`, `ExtTextOutW`, `BitBlt`) is not in it, and the Newswire and the top bar are built on that.
- Fonts such as Bahnschrift, Segoe UI and Segoe Fluent Icons do not come with a Mac. Pick Mac fonts, and SF Symbols for the icons.
- The Mac build used C++20 and Windows uses C++17. Shared code has to compile as both.
- CPU, GPU and fan sensors work differently. The old notes in `macos/README.md` say which readings a Mac can give.

## Keep the same behaviour

- A new copy has no saved cities. It asks for a home base, then shows the short tour.
- The first Dashboard is the "Default" layout from `starter-layout.hpp`.
- Panels keep their place while their data is missing.
- Odds with a gap over 15 points between bid and ask are left out, because nobody is really trading them.
- Flight lookups stay within 480 in any 24 hours. The Mac keeps its own count, so running both computers on one internet connection can reach the provider's limit sooner.
- Keep the MIT license notice and the credit to NORAD@home.

## Checks

- `tests/panel-grid.cpp` is plain C++ and should run on the Mac as it is: `clang++ -std=c++17 tests/panel-grid.cpp -o /tmp/panel-grid && /tmp/panel-grid`
- `macos/build.sh --test` runs the old Mac self-test. `--smoke` on the built program opens and closes its windows.
- After changing shared files in `src/`, build and test on Windows again with `build.ps1`.

## Opening the app

The Mac that builds the app can open it directly. It is not signed with a paid Apple Developer ID, so on other Macs the downloaded copy may be blocked until the owner allows it in System Settings, Privacy & Security.
