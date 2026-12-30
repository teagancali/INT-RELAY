<div align="center">

<img src="images/logo.png" width="128" alt="INT RELAY icon">

# INT RELAY

**A situation monitoring dashboard for Windows. The world's live public data on one screen.**

Aircraft, ships, satellites, storms, earthquakes, rocket launches, markets and breaking news, on a live map, a dashboard you arrange yourself, and a newsroom-style wire.

[![Latest release](https://img.shields.io/github/v/release/teagancali/INT-RELAY?label=release&color=2ea3c7)](https://github.com/teagancali/INT-RELAY/releases/latest)
![Windows 10 and 11](https://img.shields.io/badge/Windows-10%20%7C%2011-2ea3c7)
[![MIT License](https://img.shields.io/badge/license-MIT-2ea3c7)](LICENSE)

### [⬇ Download for Windows](https://github.com/teagancali/INT-RELAY/releases/latest)

[Features](#features) · [Get started](#get-started) · [Guides](#guides) · [Build it](#build-it-yourself) · [Credits](#sources-and-credits) · [What changed](CHANGELOG.md)

</div>

![World map covered with live aircraft, satellites, ships, lightning, earthquakes, fires and news](images/world.png)

INT RELAY is a free, open source Windows program built for optimal passive situation monitoring. Leave it running on a spare monitor or as your screen saver, and see what is happening with a glance. It gathers information that is already public, from flight trackers and weather services to space agencies and news feeds, and keeps it updating in one place. You don't need an account or an API key.

## Features

### 🌍 Live map

![Local map of New York with ships, news stories and the event history](images/local.png)

- **Three views.** Jump between Local, National and World. The Local menu keeps your saved places.
- **Click anything.** Planes, ships, satellites, quakes, fires, launches and headlines open a report with the details.
- **Military only.** One switch narrows the planes to military flights.
- **Replay.** Play back the last hour the app has recorded.
- **Event history.** Watch each update arrive, with its source and size.

### 🎛️ Dashboard

![Dashboard filled with weather, radar, space, news, ship, flight restriction and solar panels](images/dashboard-full.png)

- **Make it yours.** Drag and resize panels, and they snap together. Lock the layout when you like it.
- **Save several layouts** and switch between them with a click.
- **More than 100 readings and layers,** including weather and radar, air quality, the ISS, NASA's Deep Space Network, flight restrictions, internet outages and your own PC's hardware.

### 📰 Newswire

![Newswire with live headlines, top stories, risk watch, military aircraft and shipping chokepoints](images/newswire.png)

- **Live wire.** More than 50 news feeds in one stream, sorted by topic.
- **Top stories,** ranked by how many outlets are carrying them.
- **Risk watch.** See which regions are filling the headlines, and how fast that is changing.
- **At a glance.** Market prices, military aircraft, shipping chokepoints, the economic calendar and official notices.

### 📈 Prediction odds

<img src="images/odds.png" width="660" alt="Prediction odds panel with a seven-day chart and a list of markets">

See what people are betting on Polymarket about conflict, politics and the economy, with seven-day charts and daily moves. These are bets, not facts, and nothing here is financial advice.

### 🖥️ Screen saver, widget and night mode

![Screen saver with world clocks above weather, radar, space, news, ship and flight restriction panels](images/screensaver.png)

- **Screen saver** that matches your Dashboard, with world clocks along the top. Give it its own layout, or switch to a full size map or the classic wall.
- **Desktop widget** that keeps your chosen readings on the desktop.
- **Eight skins,** or [make your own](SKINS.md).
- **Night mode** dims the screen, and can start by itself at sunset.

## Get started

1. **[Download the latest ZIP](https://github.com/teagancali/INT-RELAY/releases/latest)** and extract it to a folder.
2. Open **INT RELAY.exe**. The app isn't code signed, so Windows may show a warning the first time.
3. Pick your **home base**. A short tour shows you around, and the panels fill in as data arrives.

<img src="images/welcome.png" width="440" alt="Welcome window asking for your home base">

**To update,** choose **Update** in Settings. INT RELAY checks GitHub for a newer version when it opens, checks that the download is intact, and keeps your settings and layouts. You can turn the check off under **Settings → About**.

Versions before 0.6.0 have no Update button. Quit the app, then replace `INT RELAY.exe` and `INT RELAY.scr` with the new ones, and leave your other files in place.

**On a Mac?** There is a version for Apple silicon. Until it is part of a release, you can build it yourself with one command. See the [Mac guide](macos/README.md).

### Your privacy

Your settings are saved on your PC. To get nearby results, the app sends your chosen location or map area to the data services it uses. The [instrument guide](INSTRUMENTS.md#privacy-and-optional-inputs) explains what is sent and when. The update check asks GitHub for the latest version number and sends nothing about you or your settings.

### Good to know

The data comes from free public services, so it can be late, incomplete or briefly missing, and some services limit daily requests. Don't use INT RELAY for navigation, flight planning or emergencies.

## Guides

| Guide | What's inside |
| --- | --- |
| [Readings and sources](READINGS.md) | Every reading, what it shows and where it comes from |
| [Instruments](INSTRUMENTS.md) | How each instrument works, and the optional local files it can read |
| [Map details](MAP-DETAILS.md) | Map layers, search and object reports |
| [Skins](SKINS.md) | Changing a skin or making your own |
| [What changed](CHANGELOG.md) | The history of each version |

Found a bug or have an idea? [Open an issue](https://github.com/teagancali/INT-RELAY/issues).

## Build it yourself

INT RELAY is written in C++17. Put the `bin` folder of a 64-bit MinGW-w64 POSIX toolchain on PATH, then run:

```powershell
.\build.ps1 -Test
```

The program is written to `dist\INT RELAY.exe`. A copy with the extension `.scr` is the screen saver. Add `-Package` to also make a ZIP with everything needed to run it on another PC.

## Where it came from

INT RELAY started from [NORAD@home](https://github.com/ChrisToumanian/norad-at-home) 1.30.0, an open source program by Chris Toumanian (ZIPFX). Much of it has since been rebuilt and expanded by Teagan Cali. It has no connection with the North American Aerospace Defense Command.

## License

INT RELAY is open source under the [MIT License](LICENSE), like NORAD@home. Use it, change it, share it or sell it, as long as you include the copyright and license notices. The live data belongs to its sources, and some of them set their own terms.

## Sources and credits

INT RELAY depends on the people and organizations who share their data and code. The [reading directory](READINGS.md) lists sources by category, and the [station catalog notes](third_party/stations/README.md) cover the offline data.

The Newswire also uses [Polymarket](https://polymarket.com/) for odds, [Yahoo Finance](https://finance.yahoo.com/) and [Coinbase](https://www.coinbase.com/) for prices, [Forex Factory](https://www.forexfactory.com/) for the economic calendar, [IMF PortWatch](https://portwatch.imf.org/) for shipping, [adsb.lol](https://www.adsb.lol/) for military aircraft, and the [US State Department](https://travel.state.gov/) and [CISA](https://www.cisa.gov/) for official notices. World flights come from [adsb.lol](https://www.adsb.lol/) and the [OpenSky Network](https://opensky-network.org/). Headlines belong to their publishers.

<details>
<summary><b>Show the full source and credit list</b></summary>

### Where the readings come from

| Reading | Source | How the HUD uses it |
| --- | --- | --- |
| Current weather and seven-day forecast | [Open-Meteo](https://open-meteo.com/) · [Forecast API](https://open-meteo.com/en/docs) | The HUD rounds temperatures, converts units, draws symbols from weather codes and shows the highest hourly precipitation chance for each day. |
| City and postal code search | [Open-Meteo Geocoding API](https://open-meteo.com/en/docs/geocoding-api) · [GeoNames](https://www.geonames.org/) | Place names, regions and coordinates for the shared weather, aircraft, vessel, satellite and launch location. |
| Postal codes and places the search above does not find | [Nominatim](https://nominatim.org/) · © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright) | Asked once, only when you press Search. |
| Windowed and full-size widget map detail | [Mapzen Terrain Tiles](https://registry.opendata.aws/terrain-tiles/) · [OpenFreeMap](https://openfreemap.org/) · © [OpenMapTiles](https://openmaptiles.org/) · © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright) | [Land and ocean contours, waterways and close-up streets](MAP-DETAILS.md#map-backgrounds). |
| Offline maps | [Natural Earth](https://www.naturalearthdata.com/) · [GeoNames](https://www.geonames.org/) ([CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)) · [OurAirports](https://ourairports.com/data/) | The [atlas](third_party/maps/README.md) contains city names, coastlines, country and state borders, region labels, terrain, major roads and summits. The [station catalog](third_party/stations/README.md) adds airports, US peaks and lookout sites. |
| Aircraft positions, flight IDs and telemetry | [adsb.lol](https://www.adsb.lol/) · [ADS-B API](https://www.adsb.lol/docs/open-data/api) · [ODbL 1.0](https://opendatacommons.org/licenses/odbl/1-0/) | The HUD filters airborne reports, converts nautical miles to miles and reads the selected aircraft’s altitude, ground speed, vertical speed and track from the same snapshot. |
| Vessel positions and details | Data: [AISHub contributors](https://www.aishub.net/) · [Terms](https://www.aishub.net/terms) · [Open Waters AIS](https://openwaters.io/api/ais/) | Anonymous snapshots for personal, noncommercial use. Distance, bearing and type labels are calculated locally. |
| Star chart | [D3-Celestial](https://github.com/ofrohn/d3-celestial) © 2015 Olaf Frohn · [BSD-3-Clause license](third_party/sky/LICENSE) · [Astronomy Engine](https://github.com/cosinekitty/astronomy) | The [catalog tool](tools/sky-catalog.mjs) packs bright stars and constellation outlines into a [small table](third_party/sky/catalog.inc). The HUD calculates local positions and planetary brightness offline. |
| Infrastructure | [California ISO](https://www.caiso.com/todays-outlook) · [Open-Meteo](https://open-meteo.com/en/docs) · [Global Power Plant Database, WRI et al., 2021](third_party/energy/README.md) (reduced offline catalog, CC BY 4.0) | Grid demand, and the locations and fuel types of power plants. |
| Satellite orbits and names | [CelesTrak](https://celestrak.org/) · [General Perturbations data](https://celestrak.org/NORAD/documentation/gp-data-formats.php) | Active satellites in CSV format, including six-digit catalog numbers. All positions and distances are estimates calculated locally. |
| Upcoming rocket launches | [The Space Devs](https://thespacedevs.com/) · [Launch Library 2](https://thespacedevs.com/llapi) | Mission names, launch providers, pads, schedules and status. The HUD computes distances, countdowns and the ten-minute warning locally. |
| Now playing | [Windows media sessions](https://learn.microsoft.com/en-us/uwp/api/windows.media.control.globalsystemmediatransportcontrolssessionmanager) · [Windows audio meter](https://learn.microsoft.com/en-us/windows/win32/api/endpointvolume/nf-endpointvolume-iaudiometerinformation-getpeakvalue) | The active player supplies the metadata. Windows provides the output level. |
| Network adapter | [Windows IP Helper](https://learn.microsoft.com/en-us/windows/win32/iphlp/ip-helper-start-page) · [ipify](https://www.ipify.org/) | Windows provides the interface, speed and local IP. The optional HTTPS lookup supplies the public IP. |
| Temperatures and fans | [NVIDIA NVML](https://docs.nvidia.com/deploy/nvml-api/latest/api/group__nvmlDeviceQueries.html) · [Windows GPU performance data](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/d3dkmthk/ns-d3dkmthk-_d3dkmt_adapter_perfdata) · [Windows drive temperatures](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntddstor/ns-ntddstor-_storage_temperature_info) | Local sensor data and supported [GPU warning levels](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/d3dkmthk/ns-d3dkmthk-_d3dkmt_adapter_perfdatacaps) and [drive warnings](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntddstor/ns-ntddstor-_storage_temperature_data_descriptor). Optional WMI sensor sources are listed in the [reading directory](READINGS.md#hardware). |
| System info and PC readings | [Microsoft Windows APIs](https://learn.microsoft.com/en-us/windows/win32/) | Windows supplies hardware details, performance counters, drive capacity, network activity, audio, power, date and time on your PC. |

Open-Meteo provides weather data under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). Review its [API service terms](https://open-meteo.com/en/pricing) before commercial use.

The HUD assigns purpose labels locally from recognized catalog names or IDs. Examples include [Starlink](https://starlink.com/business/transit) and [Direct to Cell](https://www.starlink.com/public-files/DIRECT_TO_CELL_SERVICE_FEB_25.pdf), [OneWeb](https://www.eutelsat.com/satellite-network/oneweb-leo-constellation), [Amazon Leo](https://www.aboutamazon.com/what-we-do/devices-services/amazon-leo), [Planet Flock](https://account.planet.com/pulse/sharing-first-light-images-from-tanager-2-and-superdove-flock-4j/), [Landsat](https://science.nasa.gov/missions/landsat/landsat-9-more-than-just-a-picture/), [GPS](https://www.gps.gov/gps), [Hubble](https://science.nasa.gov/mission/hubble/) and the [International Space Station](https://www.nasa.gov/international-space-station/space-station-research-and-technology/).

### Design and software

- The visual design draws on the instruments in [*Neon Genesis Evangelion*](https://www.evangelion.jp/). [Walabe8](https://www.youtube.com/@walabe8)'s [HUD/GUI 2 video](https://www.youtube.com/watch?v=Y2hiCw8EnnE&t=3s) was a reference for the graph and its guide marks.
- [Winamp](https://winamp.com/) inspired the segmented timer, level bars and scrolling track display.
- [Neofetch](https://github.com/dylanaraps/neofetch) by Dylan Araps inspired the terminal-style **System info** block.
- The C++ [SGP4 implementation by aholinch](https://github.com/aholinch/sgp4/tree/master/src/cpp) is bundled with its [public domain license](third_party/sgp4/LICENSE).
- [picojson 1.3.0](https://github.com/kazuho/picojson/tree/v1.3.0) by Cybozu Labs and Kazuho Oku parses JSON. Its [license and copyright notice](third_party/picojson-LICENSE.txt) ship in the executable under **About & credits**.
- The Windows build uses [MinGW-w64](https://www.mingw-w64.org/), [GCC](https://gcc.gnu.org/) and [GNU Binutils](https://sourceware.org/binutils/).

**[All readings and data sources by category](READINGS.md)**

</details>
