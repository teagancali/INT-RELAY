# INT RELAY

![INT RELAY icon](src/icon.png)

**Version 0.5.1** · [What changed](CHANGELOG.md)

INT RELAY is a Windows program that shows live public data: aircraft, ships, satellites, weather, quakes, news and more, on a map, a movable dashboard, a newswire, a desktop widget and a screen saver.

It started from [NORAD@home](https://github.com/ChrisToumanian/norad-at-home) 1.30.0, an open source program by Chris Toumanian (ZIPFX), and most of what you see has since been rebuilt and upgraded by Teagan. It has no connection with the North American Aerospace Defense Command.

## Guides

- [Every reading and its source](READINGS.md)
- [How each instrument works, and the optional local files it can read](INSTRUMENTS.md)
- [Map layers and object details](MAP-DETAILS.md)
- [Making a skin](SKINS.md)

## Build

Put the `bin` folder of a 64-bit MinGW-w64 POSIX toolchain on PATH, then run:

```powershell
.\build.ps1 -Test
```

The program is written to `dist\INT RELAY.exe`. A copy with the extension `.scr` is the screen saver. Add `-Package` to also make a ZIP with everything needed to run it on another PC.

## License

INT RELAY is open source under the [MIT License](LICENSE), like NORAD@home. Use it, change it, share it or sell it, as long as you include the copyright and license notices. The live data belongs to its sources, and some of them set their own terms.

## Sources and credits

See the [instrument source directory](READINGS.md) for additional feeds and the [station catalog notes](third_party/stations/README.md) for offline data and credits.

### Where the readings come from

| Reading | Source | How the HUD uses it |
| --- | --- | --- |
| Current weather and seven-day forecast | [Open-Meteo](https://open-meteo.com/) · [Forecast API](https://open-meteo.com/en/docs) | The HUD rounds temperatures, converts units, draws symbols from weather codes and shows the highest hourly precipitation chance for each day. |
| City and postal code search | [Open-Meteo Geocoding API](https://open-meteo.com/en/docs/geocoding-api) · [GeoNames](https://www.geonames.org/) | Place names, regions and coordinates for the shared weather, aircraft, vessel, satellite and launch location. |
| Windowed and full-size widget map detail | [Mapzen Terrain Tiles](https://registry.opendata.aws/terrain-tiles/) · [OpenFreeMap](https://openfreemap.org/) · © [OpenMapTiles](https://openmaptiles.org/) · © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright) | [Land and ocean contours, waterways and close-up streets](MAP-DETAILS.md#map-backgrounds). |
| Offline maps | [Natural Earth](https://www.naturalearthdata.com/) · [GeoNames](https://www.geonames.org/) ([CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)) · [OurAirports](https://ourairports.com/data/) | The [atlas](third_party/maps/README.md) contains city names, coastlines, country and state borders, region labels, terrain, major roads and summits. The [station catalog](third_party/stations/README.md) adds airports, US peaks and lookout sites. |
| Aircraft positions, flight IDs and telemetry | [adsb.lol](https://www.adsb.lol/) · [ADS-B API](https://www.adsb.lol/docs/open-data/api) · [ODbL 1.0](https://opendatacommons.org/licenses/odbl/1-0/) | The HUD filters airborne reports, converts nautical miles to miles and reads the selected aircraft’s altitude, ground speed, vertical speed and track from the same snapshot. |
| Vessel positions and details | Data: [AISHub contributors](https://www.aishub.net/) · [Terms](https://www.aishub.net/terms) · [Open Waters AIS](https://openwaters.io/api/ais/) | Anonymous snapshots for personal, noncommercial use. Distance, bearing and type labels are calculated locally. |
| Star chart | [D3-Celestial](https://github.com/ofrohn/d3-celestial) © 2015 Olaf Frohn · [BSD-3-Clause license](third_party/sky/LICENSE) · [Astronomy Engine](https://github.com/cosinekitty/astronomy) | The [catalog tool](tools/sky-catalog.mjs) packs bright stars and constellation outlines into a [small table](third_party/sky/catalog.inc). The HUD calculates local positions and planetary brightness offline. |
| Infrastructure | [California ISO](https://www.caiso.com/todays-outlook) · [Open-Meteo](https://open-meteo.com/en/docs) · [Global Power Plant Database, WRI et al., 2021](third_party/energy/README.md) (reduced offline catalog, CC BY 4.0) |
| Satellite orbits and names | [CelesTrak](https://celestrak.org/) · [General Perturbations data](https://celestrak.org/NORAD/documentation/gp-data-formats.php) | Active satellites in CSV format, including six-digit catalog numbers. All positions and distances are estimates calculated locally. |
| Upcoming rocket launches | [The Space Devs](https://thespacedevs.com/) · [Launch Library 2](https://thespacedevs.com/llapi) | Mission names, launch providers, pads, schedules and status. The HUD computes distances, countdowns and the ten-minute warning locally. |
| Now playing | [Windows media sessions](https://learn.microsoft.com/en-us/uwp/api/windows.media.control.globalsystemmediatransportcontrolssessionmanager) · [Windows audio meter](https://learn.microsoft.com/en-us/windows/win32/api/endpointvolume/nf-endpointvolume-iaudiometerinformation-getpeakvalue) | The active player supplies the metadata. Windows provides the output level. |
| Network adapter | [Windows IP Helper](https://learn.microsoft.com/en-us/windows/win32/iphlp/ip-helper-start-page) · [ipify](https://www.ipify.org/) | Windows provides the interface, speed and local IP. The optional HTTPS lookup supplies the public IP. |
| Temperatures and fans | [NVIDIA NVML](https://docs.nvidia.com/deploy/nvml-api/latest/api/group__nvmlDeviceQueries.html) · [Windows GPU performance data](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/d3dkmthk/ns-d3dkmthk-_d3dkmt_adapter_perfdata) · [Windows drive temperatures](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntddstor/ns-ntddstor-_storage_temperature_info) | Local sensor data and supported [GPU warning levels](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/d3dkmthk/ns-d3dkmthk-_d3dkmt_adapter_perfdatacaps) and [drive warnings](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntddstor/ns-ntddstor-_storage_temperature_data_descriptor). Optional WMI sensor sources are listed [above](#temperatures-and-fans). |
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
