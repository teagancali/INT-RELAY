# INT RELAY versions

How the numbers work: the last number goes up for fixes (0.5.1) and the middle one for new features (0.6.0). Version 1.0.0 is saved for when it feels finished. Change it in `src/version.h` and add an entry here.

## Next version

- INT RELAY runs on Macs with Apple silicon, macOS 13 or later
- Map: the panel on the right is now a small box that grows and shrinks with what is in view. Drag it to move it or change its size
- The menu on the left can be dragged wider or narrower, keeps its place when you switch something, and has an "All off" button
- Dashboard panels have a Compact button that hides the numbers on the side. The View menu does it for all of them, and can close the gaps
- A panel you turn on appears in the part of the Dashboard you are looking at
- The date, uptime and local time are a thin strip above the Dashboard, and world clocks can be a second one. Both are in the View menu
- City search suggests places as you type and finds small towns and postal codes worldwide
- Local news follows your home base in any country, in its own language, and widens to the region when a town has little news
- Reset panel layout goes back to the arrangement INT RELAY starts with
- The Default Dashboard layout stays in the title bar after you move a panel and restart
- Aircraft that send no call sign show a dash or their registration instead of "@@@@@@@@"
- Icons and names on the map keep their place instead of flickering, most of all on the National and World views
- Zooming the map moves smoothly, and dragging it no longer competes with new frames
- The Widget, Screen saver and Settings buttons are drawn on the Newswire page too

## 0.6.1 (2026-12-29)

- Air Traffic says when the daily flight limit is reached and what time planes return, instead of "Checking air traffic…"

## 0.6.0 (2026-12-29)

- The screen saver now looks like your Dashboard, with world clocks along the top. It can follow your Dashboard, use any saved layout, or have its own
- Screen saver settings: pick the style, choose or edit its layout, and turn the clocks or motion off
- The mirrored reflection under the map and screen saver is gone
- The desktop widget can show the readings from any saved layout
- INT RELAY checks GitHub for a newer version when it opens, and the Update button in Settings installs it. Your settings and layouts are kept. You can turn the check off on the About page

## 0.5.1 (2026-12-29)

- New copies open with a complete Dashboard, saved as "Default". Change it and save your own with +
- Newswire: a much larger Prediction Odds panel with seven-day charts, every date or name, money bet, subject tabs and marks for odds that just moved
- Panels keep their place on the Dashboard while their data is missing
- Saved places moved into a menu on the Local tab
- The military filter is now a switch in the sidebar, under Traffic

## 0.5.0 (2026-12-29)

First numbered version. Built on NORAD@home 1.30.0, with these changes:

- Dashboard: panels you can move and resize, saved layouts, a lock, undo, and redrawn weather, radar, Deep Space Network, news and traffic panels with smooth motion
- Map: Local, National and World views, worldwide flights, a military filter, category highlights, saved places, replay and event history
- Newswire page, prediction market odds, economic calendar and travel advisories
- Local, world, conflict and cyber news from known outlets, with a feed editor
- Lightning, night mode, full view and a true black background
- A welcome screen that asks for your home base, and a quick tour (File menu)
- Lower processor use, and the Mac version and original updater removed
- INT RELAY name and icon, its own version number and an About page
