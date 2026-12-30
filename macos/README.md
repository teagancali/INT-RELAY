# INTMON for Mac

The same map, Dashboard, Newswire, widget and screen saver as on Windows, built to run natively on Apple silicon. By Teagan Cali, built on [NORAD@home](https://github.com/ChrisToumanian/norad-at-home) by Chris Toumanian. MIT license.

**Needs** a Mac with Apple silicon (M1 or later) and macOS 13 or later. There is no Intel version.

## Install

1. Extract the ZIP and move **INTMON.app** to Applications.
2. Open it. The app has no paid Apple developer signature, so macOS blocks the first try. Open **System Settings → Privacy & Security**, scroll down and choose **Open Anyway**. This is needed once.
3. Pick your home base. A short tour shows you around.

**To update,** choose **Check for updates** in Settings. The app checks the download, replaces itself and keeps your settings and layouts. If the new version does not start, the old one comes back.

## What differs from Windows

- **Laptop size.** On screens less than 1,900 points wide everything is an eighth larger. New copies start with twelve panels that fit one laptop screen, and the rest are in the menu on the left.
- **No menu bar icon.** The Dock icon opens the window. Right-click it for the screen saver, Settings and the other options the Windows icon has.
- **Screen saver.** It runs inside the app, from the button at the bottom left. It is not listed in System Settings.
- **Sensors.** macOS does not share temperatures, fan speeds, power use or graphics memory with apps like this one. Those panels stay empty unless another program writes the [optional files](../docs/instruments.md).
- **Audio spectrum** needs macOS 14.2 and your permission. Sound stays in memory and is thrown away after each measurement.
- **Keys.** ⌘ takes the place of Ctrl. ⌃⌘F fills the screen.

## Your files

Everything is in `~/Library/Application Support/INTMON/`: settings, layouts, saved data, your own skins in `Skins/` and optional sensor files in `HUD-sources/`. Nothing there is touched by an update.

## Build

Needs only Apple's command line tools (`xcode-select --install`) with the macOS 15 SDK or newer.

```sh
bash macos/build.sh
open "build/mac/INTMON.app"
```

`--test` also runs the tests, on temporary settings and without the network. `--zip` also makes `INTMON-<version>-mac.zip` and `INT-RELAY-<version>-mac.zip` for a release (see [the release notes](../docs/mac-notes.md#updates-and-releases)). After a build with `--test`, `build/mac/tests/Contents/MacOS/tests --data <empty folder> --test --restart` tries a complete update with a copy of the app.

## How it works

The shared code in `src/` calls Windows for windows, drawing and files. The files here answer those calls with the Mac's own parts, so both versions share one set of screens.

| File | Part |
| --- | --- |
| `win32-user.mm` | Windows, mouse, keys, timers, menus and screens |
| `win32-gdi.mm`, `text.mm`, `quartz.hpp` | Drawing and text |
| `platform.mm` | Files, time, downloads and languages |
| `metrics.mm`, `media.mm` | Computer readings, sound and Now Playing |
| `updater.mm` | Update check and installation |
| `app.mm` | Start, login item and links |

Useful when testing: `--data <folder>` uses other settings, `--offline` makes no requests, and `--pictures <folder>` runs the clicks in `script.txt` and saves pictures of the windows when the app receives a USR1 signal. With `--rest`, covered windows also pause as they normally do.
