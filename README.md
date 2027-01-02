<div align="center">

<img src="docs/images/logo.png" width="420" alt="INTMON">

### The whole world on one screen

Live aircraft, ships, satellites, weather, earthquakes, markets, breaking-war and emergency alerts,<br>
and OSINTwire early reports, for Mac and Windows. **Free, open source, no account and no API key.**

[![Latest release](https://img.shields.io/github/v/release/teagancali/INTMON?label=release&color=2ea3c7)](https://github.com/teagancali/INTMON/releases/latest)
![macOS 13 or later on Apple silicon](https://img.shields.io/badge/macOS-13%2B%20Apple%20silicon-2ea3c7)
![Windows 10 and 11](https://img.shields.io/badge/Windows-10%20%7C%2011-2ea3c7)
[![MIT License](https://img.shields.io/badge/license-MIT-2ea3c7)](LICENSE)

## [⬇ Download for Mac](https://github.com/teagancali/INTMON/releases/download/v1.0.1/INTMON-1.0.1-mac.zip) &nbsp;·&nbsp; [⬇ Download for Windows](https://github.com/teagancali/INTMON/releases/download/v1.0.1/INTMON-1.0.1.zip)

[Install](#install) · [What changed](docs/CHANGELOG.md) · [Guides](#guides) · [Credits](docs/sources.md)

</div>

![INTMON dashboard in motion: news, Deep Space Network, space stations, satellites, air traffic, day and night and flight restrictions](docs/images/dashboard.gif)

## New in 1.0

**OSINTwire** is a page of early, unverified reports as they are posted: photos and video, how fast posts are coming, related Polymarket odds, Risk watch and an optional AI analysis by a model on your own computer.

<a href="docs/images/osintwire.gif"><img src="docs/images/osintwire.gif" alt="OSINTwire page in motion with live posts, posting pace, prediction odds and risk watch"></a>

<sub>OSINTwire reads a built-in X list out of the box. Add your own X lists and RSS feeds, and turn sources on or off, in Settings. Everything on it is unverified, and the AI summary can be wrong.</sub>

**Breaking-event alerts** for war, major national events and emergencies near you. The pop-up appears whichever page you are on, with Open, Snooze and Dismiss, and you can mute it or set quiet hours.

<a href="docs/images/newswire-alert.png"><img src="docs/images/newswire-alert.png" alt="Newswire showing a war alert banner and the OSINTwire pane"></a>

## What it does

<table>
<tr>
<td width="50%" valign="top">
<a href="docs/images/mac-world.png"><img src="docs/images/mac-world.png" alt="World map with live aircraft, ships, satellites and news"></a>
<br><b>🌍 Live map</b><br>Planes, ships, satellites, quakes, fires and headlines. Click anything for the details.
</td>
<td width="50%" valign="top">
<a href="docs/images/mac-newswire.png"><img src="docs/images/mac-newswire.png" alt="Newswire with headlines, risk watch and markets"></a>
<br><b>📰 Newswire</b><br>50+ news feeds, top stories, regions heating up, trending searches, prediction odds with a chart and an event history.
</td>
</tr>
<tr>
<td width="50%" valign="top">
<a href="docs/images/mac-dashboard-panels.png"><img src="docs/images/mac-dashboard-panels.png" alt="Dashboard filled with instrument panels"></a>
<br><b>🎛️ Dashboard</b><br>Drag and resize 100+ readings and layers into your own layout. Its source list is separate from the Map's.
</td>
<td width="50%" valign="top">
<a href="docs/images/mac-map-tools.png"><img src="docs/images/mac-map-tools.png" alt="Map toolbox with a drawn area around a city"></a>
<br><b>🧭 Map tools</b><br>Measure, circle, draw and note. GPS jamming and dated satellite pictures.
</td>
</tr>
<tr>
<td width="50%" valign="top">
<a href="docs/images/mac-watch.png"><img src="docs/images/mac-watch.png" alt="Watch alerts setup"></a>
<br><b>👁️ Watch and alerts</b><br>Be told when something changes near a place you care about.
</td>
<td width="50%" valign="top">
<a href="docs/images/mac-screensaver.png"><img src="docs/images/mac-screensaver.png" alt="Screen saver with world clocks and panels"></a>
<br><b>🖥️ Screen saver</b><br>Put a spare monitor to work, with night mode and eight skins.
</td>
</tr>
</table>

Also a desktop widget, a Polymarket odds widget, times in AM/PM (or 24-hour, in Settings), and optional AI that runs on your own computer through [Ollama](https://ollama.com/download).

## Install

**Mac** (Apple silicon, macOS 13 or later): open the ZIP and drag INTMON to **Applications**. The first time, click **Done** on the warning, then **System Settings → Privacy & Security → Open Anyway**.

**Windows** (10 and 11): choose **Extract All** and open **INTMON.exe**. If Windows warns you, click **More info**, then **Run anyway**.

**To update,** open Settings and choose the update button.

## Good to know

- Your settings stay on your computer. Your chosen location or map area is sent to the data services that need it ([details](docs/instruments.md#privacy-and-optional-inputs)).
- The data comes from free public services and can be late or missing. Don't use INTMON for navigation, flight planning or emergencies.
- Found a bug? [Open an issue](https://github.com/teagancali/INTMON/issues).

## Guides

[Readings](docs/readings.md) · [Instruments](docs/instruments.md) · [Map details](docs/map-details.md) · [Skins](docs/skins.md) · [Mac](macos/README.md) · [Sources and credits](docs/sources.md)

<details>
<summary><b>Build it yourself</b></summary>

**Windows:** with a 64-bit MinGW-w64 POSIX toolchain on PATH, run `.\windows\build.ps1 -Test`. Add `-Package` to make a ZIP.

**Mac:** with Apple's command line tools, run `bash macos/build.sh --test`.

</details>

## License

[MIT](LICENSE). Built on [NORAD@home](https://github.com/ChrisToumanian/norad-at-home) 1.30.0 by Chris Toumanian (ZIPFX), since rebuilt and expanded by Teagan Cali. Not connected with the North American Aerospace Defense Command. Live data belongs to its sources ([credits](docs/sources.md)).
