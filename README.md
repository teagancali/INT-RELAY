<div align="center">

<img src="docs/images/logo.png" width="128" alt="INT RELAY icon">

# INT RELAY

**A situation monitoring dashboard for Windows and Mac. The world's live public data on one screen.**

Aircraft, ships, satellites, storms, earthquakes, rocket launches, markets and breaking news, on a live map, a dashboard you arrange yourself, and a newsroom-style wire.

[![Latest release](https://img.shields.io/github/v/release/teagancali/INT-RELAY?label=release&color=2ea3c7)](https://github.com/teagancali/INT-RELAY/releases/latest)
![Windows 10 and 11](https://img.shields.io/badge/Windows-10%20%7C%2011-2ea3c7)
![macOS 13 or later, Apple silicon](https://img.shields.io/badge/macOS-13%2B%20Apple%20silicon-2ea3c7)
[![MIT License](https://img.shields.io/badge/license-MIT-2ea3c7)](LICENSE)

### ⬇ Download

**[Windows](https://github.com/teagancali/INT-RELAY/releases/download/v0.7.0/INT-RELAY-0.7.0.zip)** &nbsp;·&nbsp; **[Mac](https://github.com/teagancali/INT-RELAY/releases/download/v0.7.0/INT-RELAY-0.7.0-mac.zip)**

[Install](#install) · [Features](#features) · [Guides](#guides) · [Build it](#build-it-yourself) · [Credits](#sources-and-credits) · [What changed](docs/CHANGELOG.md)

</div>

![Dashboard on a Mac with news, Deep Space Network, space stations, satellites, air traffic, day and night, orbits and flight restrictions](docs/images/mac-dashboard.png)

INT RELAY is a free, open source program built for optimal passive situation monitoring. Leave it running on a spare monitor or as your screen saver, and see what is happening with a glance. It gathers information that is already public, from flight trackers and weather services to space agencies and news feeds, and keeps it updating in one place. You don't need an account or an API key.

## Install

### Mac

For Macs with Apple silicon (M1 or later) and macOS 13 or later.

1. **[Download INT RELAY for Mac](https://github.com/teagancali/INT-RELAY/releases/download/v0.7.0/INT-RELAY-0.7.0-mac.zip)** and open the ZIP.
2. Drag **INT RELAY** into your **Applications** folder and open it.
3. The first time only, macOS says it can't check the app, because it has no paid Apple signature. Click **Done**, open **System Settings → Privacy & Security**, scroll down and click **Open Anyway**.

### Windows

For Windows 10 and 11.

1. **[Download INT RELAY for Windows](https://github.com/teagancali/INT-RELAY/releases/download/v0.7.0/INT-RELAY-0.7.0.zip)**, right-click the ZIP and choose **Extract All**.
2. Open **INT RELAY.exe** in the new folder.
3. The first time only, Windows may show a blue warning, because the app isn't code signed. Click **More info**, then **Run anyway**.

### Then

<img src="docs/images/mac-welcome.png" width="435" alt="Welcome window asking for your home base, with suggestions for New York">

Type your city or postal code, anywhere in the world, and pick it from the list. A short tour shows you every part of the app while the first data arrives.

**To update,** open Settings and choose the update button. INT RELAY looks for a newer version when it opens, checks that the download is intact, and keeps your settings and layouts. You can turn the check off under **Settings → About**.

Windows versions before 0.6.0 have no Update button. Quit the app, then replace `INT RELAY.exe` and `INT RELAY.scr` with the new ones, and leave your other files in place.

## Features

### 🌍 Live map

![World map covered with live aircraft, satellites, ships, lightning, fires and news](docs/images/mac-world.png)

- **Three views.** Jump between Local, National and World. The Local menu keeps your saved places.
- **Click anything.** Planes, ships, satellites, quakes, fires, launches and headlines open a report with the details.
- **Military only.** One switch narrows the planes to military flights.
- **Replay.** Play back the last hour the app has recorded.
- **Event history.** Watch each update arrive, with its source and size. Drag its edge, or the info box's, to make it bigger or smaller.

![Map of the United States with flights, fires, storms, flight restrictions and headlines](docs/images/mac-national.png)

### 🎛️ Dashboard

![Dashboard on Windows filled with weather, radar, space, news, ship, flight restriction and solar panels](docs/images/windows-dashboard.png)

- **Make it yours.** Drag and resize panels, and they snap together. Lock the layout when you like it.
- **Compact or expanded.** Every panel has a button for its side numbers, and one slider makes all of them larger or smaller.
- **Save several layouts** and switch between them with a click.
- **More than 100 readings and layers,** including weather and radar, air quality, the ISS, NASA's Deep Space Network, flight restrictions, internet outages and, on Windows, your PC's hardware.

### 📰 Newswire

![Newswire with live headlines, top stories, risk watch, military aircraft and shipping chokepoints](docs/images/mac-newswire.png)

- **Live wire.** More than 50 news feeds in one stream, sorted by topic, plus local news for your home base in any country.
- **Top stories,** ranked by how many outlets are carrying them.
- **Risk watch.** See which regions are filling the headlines, and how fast that is changing.
- **At a glance.** World clocks, market prices, military aircraft, shipping chokepoints, the economic calendar and official notices.

### 📈 Prediction odds

<img src="docs/images/odds.png" width="660" alt="Prediction odds panel with a seven-day chart and a list of markets">

See what people are betting on Polymarket about conflict, politics and the economy, with seven-day charts and daily moves. These are bets, not facts, and nothing here is financial advice.

### 🖥️ Screen saver, widget and night mode

![Screen saver with world clocks above news, space, satellite, air traffic and flight restriction panels](docs/images/mac-screensaver.png)

- **Screen saver** that matches your Dashboard, with world clocks along the top. Give it its own layout, or switch to a full size map or the classic wall.
- **Desktop widget** that keeps your chosen readings on the desktop.
- **Eight skins,** or [make your own](docs/skins.md).
- **Night mode** dims the screen, and can start by itself at sunset.

The [Mac guide](macos/README.md) lists the few things that differ between Mac and Windows.

### 👁️ Watch, analysis and map tools

- **Watch board.** Ready-made switches, build-your-own sentences, or watch a place and be told when it is busier than usual. It watches while INT RELAY is open. FAA restrictions and weather alerts are United States only, and ships are not included.
- **Alerts.** A colour, a two-pip sound, a pop-up with the satellite icon (amber or red) or a jump to the map.
- **Map.** Worldwide GPS jamming (a day old), satellite pictures (a day old), areas and notes you draw, measuring, and a spinning globe for a wall screen. The tools open from a small button on the map, which you can drag anywhere (Circle measures a radius: click the center, then the edge).
- **Notices.** OFAC sanctions actions and website blocking measured by OONI.
- **Optional AI.** With [Ollama](https://ollama.com/download) installed, add or remove a small model in Settings for summaries and explanations that are written automatically as you read. It runs on your computer and can be wrong. The AI switch at the top pauses it and frees its memory. With AI on, a Right now box on the Newswire sums up the last 15 minutes and refreshes every five. Each Newswire box scrolls up and down, and sideways to read lines that are cut off (Shift and the wheel with a plain mouse). Resting on a headline shows it in full with its summary.

## Your privacy

Your settings are saved on your computer. To get nearby results, the app sends your chosen location or map area to the data services it uses. The [instrument guide](docs/instruments.md#privacy-and-optional-inputs) explains what is sent and when. The update check asks GitHub for the latest version number and sends nothing about you or your settings.

## Good to know

The data comes from free public services, so it can be late, incomplete or briefly missing, and some services limit daily requests. Don't use INT RELAY for navigation, flight planning or emergencies.

## Guides

| Guide | What's inside |
| --- | --- |
| [Readings and sources](docs/readings.md) | Every reading, what it shows and where it comes from |
| [Instruments](docs/instruments.md) | How each instrument works, and the optional local files it can read |
| [Map details](docs/map-details.md) | Map layers, search and object reports |
| [Skins](docs/skins.md) | Changing a skin or making your own |
| [Mac](macos/README.md) | What differs on a Mac, and how that version works |
| [What changed](docs/CHANGELOG.md) | The history of each version |

Found a bug or have an idea? [Open an issue](https://github.com/teagancali/INT-RELAY/issues).

## Build it yourself

**Windows:** INT RELAY is written in C++17. Put the `bin` folder of a 64-bit MinGW-w64 POSIX toolchain on PATH, then run:

```powershell
.\windows\build.ps1 -Test
```

The program is written to `dist\INT RELAY.exe`. A copy with the extension `.scr` is the screen saver. Add `-Package` to also make a ZIP with everything needed to run it on another PC.

**Mac:** with Apple's command line tools (`xcode-select --install`), run:

```sh
bash macos/build.sh --test
```

The app is written to `build/mac/INT RELAY.app`. GitHub also [builds and tests both versions](https://github.com/teagancali/INT-RELAY/actions) after every change.

## Where it came from

INT RELAY started from [NORAD@home](https://github.com/ChrisToumanian/norad-at-home) 1.30.0, an open source program by Chris Toumanian (ZIPFX). Much of it has since been rebuilt and expanded by Teagan Cali. It has no connection with the North American Aerospace Defense Command.

## License

INT RELAY is open source under the [MIT License](LICENSE), like NORAD@home. Use it, change it, share it or sell it, as long as you include the copyright and license notices. The live data belongs to its sources, and some of them set their own terms.

## Sources and credits

INT RELAY depends on the people and organizations who share their data and code. The [reading directory](docs/readings.md) lists sources by category, and the [station catalog notes](src/third_party/stations/README.md) cover the offline data.

The Newswire also uses [Polymarket](https://polymarket.com/) for odds, [Yahoo Finance](https://finance.yahoo.com/) and [Coinbase](https://www.coinbase.com/) for prices, [Forex Factory](https://www.forexfactory.com/) for the economic calendar, [IMF PortWatch](https://portwatch.imf.org/) for shipping, [adsb.lol](https://www.adsb.lol/) for military aircraft (with [adsb.fi](https://adsb.fi/), for personal non-commercial use, when adsb.lol's daily limit is spent), and the [US State Department](https://travel.state.gov/) and [CISA](https://www.cisa.gov/) for official notices. World flights come from [adsb.lol](https://www.adsb.lol/) and the [OpenSky Network](https://opensky-network.org/). Headlines belong to their publishers.

<details>
<summary><b>Show the full source and credit list</b></summary>

### Where the readings come from

| Reading | Source | How the HUD uses it |
| --- | --- | --- |
| Current weather and seven-day forecast | [Open-Meteo](https://open-meteo.com/) · [Forecast API](https://open-meteo.com/en/docs) | The HUD rounds temperatures, converts units, draws symbols from weather codes and shows the highest hourly precipitation chance for each day. |
| City and postal code search | [Open-Meteo Geocoding API](https://open-meteo.com/en/docs/geocoding-api) · [GeoNames](https://www.geonames.org/) | Place names, regions and coordinates for the shared weather, aircraft, vessel, satellite and launch location. |
| Postal codes and places the search above does not find | [Nominatim](https://nominatim.org/) · © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright) | Asked once, only when you press Search. |
| Windowed and full-size widget map detail | [Mapzen Terrain Tiles](https://registry.opendata.aws/terrain-tiles/) · [OpenFreeMap](https://openfreemap.org/) · © [OpenMapTiles](https://openmaptiles.org/) · © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright) | [Land and ocean contours, waterways and close-up streets](docs/map-details.md#map-backgrounds). |
| Offline maps | [Natural Earth](https://www.naturalearthdata.com/) · [GeoNames](https://www.geonames.org/) ([CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)) · [OurAirports](https://ourairports.com/data/) | The [atlas](src/third_party/maps/README.md) contains city names, coastlines, country and state borders, region labels, terrain, major roads and summits. The [station catalog](src/third_party/stations/README.md) adds airports, US peaks and lookout sites. |
| Aircraft positions, flight IDs and telemetry | [adsb.lol](https://www.adsb.lol/) · [ADS-B API](https://www.adsb.lol/docs/open-data/api) · [ODbL 1.0](https://opendatacommons.org/licenses/odbl/1-0/) | The HUD filters airborne reports, converts nautical miles to miles and reads the selected aircraft’s altitude, ground speed, vertical speed and track from the same snapshot. |
| Vessel positions and details | Data: [AISHub contributors](https://www.aishub.net/) · [Terms](https://www.aishub.net/terms) · [Open Waters AIS](https://openwaters.io/api/ais/) | Anonymous snapshots for personal, noncommercial use. Distance, bearing and type labels are calculated locally. |
| Star chart | [D3-Celestial](https://github.com/ofrohn/d3-celestial) © 2015 Olaf Frohn · [BSD-3-Clause license](src/third_party/sky/LICENSE) · [Astronomy Engine](https://github.com/cosinekitty/astronomy) | The [catalog tool](src/tools/sky-catalog.mjs) packs bright stars and constellation outlines into a [small table](src/third_party/sky/catalog.inc). The HUD calculates local positions and planetary brightness offline. |
| Infrastructure | [California ISO](https://www.caiso.com/todays-outlook) · [Open-Meteo](https://open-meteo.com/en/docs) · [Global Power Plant Database, WRI et al., 2021](src/third_party/energy/README.md) (reduced offline catalog, CC BY 4.0) | Grid demand, and the locations and fuel types of power plants. |
| Satellite orbits and names | [CelesTrak](https://celestrak.org/) · [General Perturbations data](https://celestrak.org/NORAD/documentation/gp-data-formats.php) | Active satellites in CSV format, including six-digit catalog numbers. All positions and distances are estimates calculated locally. |
| Upcoming rocket launches | [The Space Devs](https://thespacedevs.com/) · [Launch Library 2](https://thespacedevs.com/llapi) | Mission names, launch providers, pads, schedules and status. The HUD computes distances, countdowns and the ten-minute warning locally. |
| Now playing | [Windows media sessions](https://learn.microsoft.com/en-us/uwp/api/windows.media.control.globalsystemmediatransportcontrolssessionmanager) · [Windows audio meter](https://learn.microsoft.com/en-us/windows/win32/api/endpointvolume/nf-endpointvolume-iaudiometerinformation-getpeakvalue) | The active player supplies the metadata. Windows provides the output level. |
| Network adapter | [Windows IP Helper](https://learn.microsoft.com/en-us/windows/win32/iphlp/ip-helper-start-page) · [ipify](https://www.ipify.org/) | Windows provides the interface, speed and local IP. The optional HTTPS lookup supplies the public IP. |
| Temperatures and fans | [NVIDIA NVML](https://docs.nvidia.com/deploy/nvml-api/latest/api/group__nvmlDeviceQueries.html) · [Windows GPU performance data](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/d3dkmthk/ns-d3dkmthk-_d3dkmt_adapter_perfdata) · [Windows drive temperatures](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntddstor/ns-ntddstor-_storage_temperature_info) | Local sensor data and supported [GPU warning levels](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/d3dkmthk/ns-d3dkmthk-_d3dkmt_adapter_perfdatacaps) and [drive warnings](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntddstor/ns-ntddstor-_storage_temperature_data_descriptor). Optional WMI sensor sources are listed in the [reading directory](docs/readings.md#hardware). |
| System info and PC readings | [Microsoft Windows APIs](https://learn.microsoft.com/en-us/windows/win32/) | Windows supplies hardware details, performance counters, drive capacity, network activity, audio, power, date and time on your PC. |

Open-Meteo provides weather data under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). Review its [API service terms](https://open-meteo.com/en/pricing) before commercial use.

The HUD assigns purpose labels locally from recognized catalog names or IDs. Examples include [Starlink](https://starlink.com/business/transit) and [Direct to Cell](https://www.starlink.com/public-files/DIRECT_TO_CELL_SERVICE_FEB_25.pdf), [OneWeb](https://www.eutelsat.com/satellite-network/oneweb-leo-constellation), [Amazon Leo](https://www.aboutamazon.com/what-we-do/devices-services/amazon-leo), [Planet Flock](https://account.planet.com/pulse/sharing-first-light-images-from-tanager-2-and-superdove-flock-4j/), [Landsat](https://science.nasa.gov/missions/landsat/landsat-9-more-than-just-a-picture/), [GPS](https://www.gps.gov/gps), [Hubble](https://science.nasa.gov/mission/hubble/) and the [International Space Station](https://www.nasa.gov/international-space-station/space-station-research-and-technology/).

- GPS interference: [adsb.lol](https://adsb.lol) via [FrontieraWatch](https://frontierawatch.com), ODbL.
- Satellite pictures: [NASA GIBS](https://earthdata.nasa.gov/gibs), VIIRS.
- Sanctions notices: [Federal Register](https://www.federalregister.gov). Censorship tests: [OONI](https://ooni.org).

### Design and software

- The visual design draws on the instruments in [*Neon Genesis Evangelion*](https://www.evangelion.jp/). [Walabe8](https://www.youtube.com/@walabe8)'s [HUD/GUI 2 video](https://www.youtube.com/watch?v=Y2hiCw8EnnE&t=3s) was a reference for the graph and its guide marks.
- [Winamp](https://winamp.com/) inspired the segmented timer, level bars and scrolling track display.
- [Neofetch](https://github.com/dylanaraps/neofetch) by Dylan Araps inspired the terminal-style **System info** block.
- The C++ [SGP4 implementation by aholinch](https://github.com/aholinch/sgp4/tree/master/src/cpp) is bundled with its [public domain license](src/third_party/sgp4/LICENSE).
- [picojson 1.3.0](https://github.com/kazuho/picojson/tree/v1.3.0) by Cybozu Labs and Kazuho Oku parses JSON. Its [license and copyright notice](src/third_party/picojson-LICENSE.txt) ship in the executable under **About & credits**.
- The Windows build uses [MinGW-w64](https://www.mingw-w64.org/), [GCC](https://gcc.gnu.org/) and [GNU Binutils](https://sourceware.org/binutils/).

**[All readings and data sources by category](docs/readings.md)**

</details>
