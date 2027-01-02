# INTMON versions

INTMON was called INT RELAY up to and including 0.8.0.

How the numbers work: the last number goes up for fixes (0.5.1) and the middle one for new features (0.6.0). Version 1.0.0 is saved for when it feels finished. Change it in `src/version.h` and in the download links in the README, and add an entry here.

## 1.0.1 (2027-01-02)

- OSINTwire now reads a public X list out of the box
- The list is read every 35 seconds, which stays safely inside X's limit. Closing and reopening the app does not use up the limit
- Add source puts your own X lists and RSS feeds beside it. Turn them on or off, or remove them, in Settings, Sources
- Settings, Sources also has switches for The War Zone, USNI News, Breaking Defense, Naval News, The Aviationist, Bellingcat, War Department news and State Department travel advisories, all off to start
- The last posts are saved, so they show as soon as the app opens and stay up if X stops answering for a while
- Monitor the Situation's automated reports are now a switch, in Settings, Sources and under Alerts & OSINT, and start off
- Choose sources on the OSINTwire opens the switches for everything that feeds it
- OSINTwire can make a small sound for each new post. It is off until you turn it on, and follows Mute all sound and quiet hours
- AI analysis on the OSINTwire: shorter points that name the account they came from, points with no source left out, opinions skipped, and no rewrite while the posts are unchanged
- The sidebar now reads Map, OSINTwire, Newswire, Watch and Analysis, then Dashboard
- New sounds throughout: a wire machine typing, then dry tones. War alerts sound the tones twice

**Fixed**

- Fixed a crash that could close the app while it checked for breaking news
- The Dashboard fills at once when the app opens: panels show their last readings, marked with their time, while new ones load
- Zooming the map no longer stalls or blurs when zooming in from far out
- Alerts keep arriving promptly on a Mac with the window closed: macOS no longer puts the app to sleep
- Snooze and Dismiss on the alert banner also close the pop-up
- The time on the Air Traffic panel is no longer cut off
- Long satellite numbers no longer crowd the Satellites panel

## 1.0.0 (2027-01-02)

**New**

- Breaking-event alerts. INTMON counts how many outlets are reporting strikes, missiles, closures, a leader targeted or war, by region, and national and local emergencies
- A terminal-style pop-up card for each alert, which slides in and deciphers itself, with a turning alert light, Open, Snooze and Dismiss
- Newswire: a strip across the top for the event, and a situation page with counts by kind, reports every ten minutes, related odds and a timeline
- Newswire: an OSINTwire of early, unverified reports beside the news, refreshed about twice a minute while it is on screen. It never raises an alert by itself
- The alert pop-up appears whichever page is open, and the banner shows on both the Newswire and OSINTwire
- An OSINTwire tab in the sidebar, with Polymarket odds for what is being posted. Its page: the posts with their photos and a larger viewer, filter tabs, AI analysis of the last ten minutes every minute with the local model, a moving pace chart, related odds, Risk watch and Pause
- Step-by-step setup for the local model in Settings, AI, and a button to open Ollama when it is installed but not running
- Point at a tab in the sidebar to read what its page is for
- New sounds for war, world, national and local alerts, and for snooze and dismiss
- "Mute all sound" in Settings, General, in the tray menu and on the situation page
- Alert settings: choose the kinds, add your own words, turn the sound off, set quiet hours or snooze

**Changed**

- The news keeps being watched with the window closed to the tray, and refreshes every three minutes while alerts are on
- A headline about a strike on a country now pins the country struck on the map
- New posts, reports and alerts decipher into place, as new headlines do

**Fixed**

- OSINTwire, alert settings and the AI setup steps now fit on laptop screens, including the pace chart, odds, Risk watch and the Mute and quiet hours buttons
- Small windows: the Newswire panels, the alert banner and the footer no longer overlap or collapse, and the Watch cards show their whole text
- Dismiss on the alert pop-up also takes the banner down
- The local model's replies are no longer cut off or run together
- Mac: the OSINTwire sidebar icon shows, and text that has to be cut short ends in "…"

## 0.9.2 (2026-12-31)

**Changed**

- Top bar: AI sits on the left and Night and Full view at the far right on every page, with the logo in the room between them
- Top bar and the row under it are shorter, so pages get more room
- A narrow window shows Night as its moon alone when there is no room for the word

**Fixed**

- Screen saver: the city clocks across the top show the whole time with AM or PM, instead of cutting it short
- Screen saver: the Quasar skin's small dials show the right minutes, and appear for one-digit hours too
- Switching between AM/PM and 24-hour now updates the Map's city times and the Newswire ticker at once
- Odds widget: pointing at the start of a chart says "1 hour ago" or "under an hour ago", not "1 hours ago" or "0 hours ago"
- "While you were away" says "1 hour" and "1 day" correctly
- Odds widget: a resize that fails can no longer write past the end of its picture

## 0.9.1 (2026-12-31)

**New and changed**

- A setting for the clock: AM/PM is now the default, and "24-hour" in Settings, General brings the old style back. UTC stays 24-hour
- Dashboard and Map each keep their own list of sources, so turning one on for the map leaves the Dashboard alone
- Dashboard: adding panels no longer shrinks the page or leaves bars at the sides; it scrolls instead
- A bigger INTMON logo in the middle of the top bar on every page, Full view too, and brighter
- Newswire: a small "Event history" box shows what each source has just brought in, and new headlines decode into place
- Newswire: point at Risk watch to see what its numbers mean
- Newswire: local time comes first in the clocks, with Los Angeles added
- Newswire: the odds chart keeps its room on smaller windows

**Fixed**

- Newswire: the big odds chart was missing on many screens. It now shows, and takes much more of the page
- Newswire: a slight sideways scroll no longer cuts the first letter off lines in a list

## 0.9.0 (2026-12-31)

**New**

- Newswire: far more prediction odds. Seven subjects instead of three (conflict, politics, economy, tech, crypto, science, culture), each with its own tab, and the big card takes turns through up to six of the busiest from each
- Newswire: the odds say when they were last updated, and say so in red when they stop arriving
- Newswire: the big odds chart runs the width of the card, with a fill of short dashes, green where the chance rose and red where it fell. Drag along it to read any moment
- Dashboard: new headlines decode into place, and the launch strip and space station passes turn over like a departure board
- Dashboard: network latency is a heartbeat, one beat for each reply; a lost reply is a flat line
- Dashboard: a turning globe while a panel loads for the first time
- Screen saver: stars streak past behind the Voyager distances
- Dashboard: a new "Prediction odds" panel. It takes turns through the busiest Polymarket questions, each with its week in green and red dashes, the high and low, and a countdown bar. Point across the chart to read any moment. Add it under Readings, next to National economies
- The desktop widget can be dragged anywhere and resized: the corner sizes it, the right and bottom edges add columns and rows. Right-click it for the menu, double-click to open the app. "Lock widget" in the tray menu makes clicks pass through again
- Newswire: "Why did it move?" under the odds chart finds headlines from around its sharpest move, and says so when there are none
- Newswire: ASK answers a question from what is on the dashboard
- Watch: say it in words ("tankers near Taiwan") and confirm the watch it fills in
- Newswire: "While you were away" after an hour or more: new top stories, odds that swung, watches on alert
- Map: "What is this?" on a plane, satellite or ship
- All five work without the AI model; with it, the wording is its own and marked "AI, can be wrong". The app supplies the numbers
- A new Polymarket widget for the desktop: drag it anywhere, pull its corner to any size, point across the chart to read the week, step or pause the questions, keep it on top if you like. Open it from the File menu or the tray
- Dashboard: history graphs are filled with short upright dashes, the generation mix is a ring of them with the total in the middle, and small air pollution maps are drawn in them
- A new logo in the same dashes: the dish sways and sends out rings, and the name rises into place when the window opens. It is also on the welcome screen, the About page and the app icon
- A new AI switch at the top, with a pixel star and a track of dashes that fills as it turns on. It is there with or without the model: greyed out without it, and a click leads to Settings, AI
- Newswire: a small purple star marks what the model wrote, and pointing at it says it can be wrong

The new motion holds still with "Fade between readings" off, and in skins.

**Fixed**

- Mac: the countdown bar under the featured odds moves smoothly instead of once a second

## 0.8.8 (2026-12-30)

**Fixed**

- Newswire: the yellow countdown bar under the featured odds no longer flickers, and the next question shows as soon as it fills

## 0.8.7 (2026-12-30)

**New**

- Newswire: point at the big prediction odds chart to read the chance at that moment and how long ago it was. The card holds still while you do
- Newswire: the odds chart names the week's high and low

**Fixed**

- Newswire: the odds chart of a question less than a week old no longer says it starts 7 days ago
- Map: in World view, scrolling out no longer jumps inwards, and scrolling in goes to the place under the pointer
- Map: the zoom preview no longer bends the flat world map into a globe
- Map: the animation between Local, National and World uses more of the processor's cores
- Updates: opening the window of an app that was already running now looks for a new version, and a check that could not reach GitHub is tried again in five minutes instead of a day

## 0.8.6 (2026-12-30)

**New**

- Newswire: a plus on Trending searches adds a country or US state
- Map: the National button has a menu. Add other countries by name and it zooms to the one you pick; the United States is the default

**Fixed**

- Map: GPS jamming no longer draws green boxes where GPS is working; only interference is shaded
- Israel is no longer a preset anywhere: the satellite bar and Trending searches buttons, five Israeli news feeds, the shekel and Tel Aviv 35 tickers, the Watch city and the risk panel label
- Local news: added Dallas outlets (FOX 4, WFAA, NBC 5, CBS News Texas, Dallas Express)
- Dashboard: Local news no longer disappears when your home base has no local feed; it searches for your town instead

## 0.8.5 (2026-12-30)

**Fixed**

- Satellite pictures: a day that cannot be loaded now says so and is tried again after two minutes
- Satellite pictures are smoother and finer on close views
- The globe and map show the drawn map where the satellite had no daylight, instead of black
- Newswire: with one place picked, the bottom ticker and "Right now" stick to that place too
- Official notices no longer repeat a company's name
- Deep Space Network: long spacecraft names are no longer cut off
- Map toolbox: clicking its button no longer closes it straight away

## 0.8.4 (2026-12-30)

**INT RELAY is now INTMON.** Same logo, same program, new name. Settings, layouts, saved places and notes carry over. Download INTMON to move to it; the Update button in INT RELAY cannot install this release. The project page moved to github.com/teagancali/INTMON.

**New**

- Map: a spinning globe that uses the drawn map instead of satellite pictures, and you can drag any spinning globe
- Map: satellite pictures of home, Israel or wherever you are looking, with the date they were taken and arrows to step back through up to 60 days
- Map: an X on news pop-ups
- Newswire: click a place in Risk watch to narrow every box to it, with a bar across the page to show everything again
- Newswire: trending Google searches for your country, the United States and Israel
- Newswire: more sources in other languages, shown in English and marked as translated, with the original a hover away (needs the optional AI model)
- Israel: seven-digit postcodes work as a home base and in search (town level), Jerusalem Post and Haaretz headlines, the shekel and the Tel Aviv 35, and town names on wider map views

**Fixed**

- A place you search for stays marked and can be found again until you clear it
- World view shows both space stations
- Globe icons no longer turn into plain boxes
- Zooming with a trackpad or wheel keeps the spot under the pointer still
- A narrow Newswire window keeps your home clock rather than UTC
- Mac: "now playing" shows what Music or Spotify is playing

**Faster**

- The spinning globe is only redrawn when it has moved

Israel Home Front Command red alerts are not included. The official feed does not answer from outside Israel and publishes no permission for other apps, and the best known relay service does not allow use of its data without permission.

## 0.8.0 (2026-12-30)

**New**

- Newswire: a Watch tab. Switch on ready-made alerts, write your own as a sentence, or watch a place
- Map: a toolbox to measure, draw circles and areas, leave notes, see satellite pictures and a globe wall, and clear them again
- Map: GPS jamming
- Newswire: a live prediction odds card, headline cards when you rest the mouse, sideways scrolling to read cut-off headlines, and military aircraft by role
- Optional AI on your own computer, with Ollama

**Fixed**

- Newswire: the clock with your city's name shows that city's own time. When it differs from your computer's, both are there and the computer's says LOCAL
- Windows: in a small window the Newswire keeps the names in Military aircraft, Risk watch and Shipping chokepoints, instead of cutting them off
- Newswire: the smallest window shows one column instead of two that run into each other
- "Close the gaps" no longer uses up an Undo when there was nothing to close
- Windows: `--quit` works from PowerShell too
- With `widgetOff` set in the settings file, the tour describes the buttons that are there
- Military aircraft: helicopters and fighters had each other's names, and some type codes were read wrong
- Map: the tool instructions and the GPS jamming key are no longer hidden under map names
- Weather alert icons no longer spread in long rows on the World and National maps

## 0.7.0 (2026-12-30)

**New**

- INTMON runs on Macs with Apple silicon and macOS 13 or later
- Dashboard panels have a button at the top right that hides or shows the numbers on the side. The View menu does it for all of them, and can close the gaps
- Map: the panel on the right is now a small box that grows and shrinks with what is in view. Drag its edges, or those of the event history, to make them bigger or smaller
- The menu on the left can be dragged wider or narrower, keeps its place when you switch something, and has an "All off" button
- The date, uptime and local time are a thin strip above the Dashboard, and world clocks can be a second one. Both are in the View menu
- City search suggests places as you type and finds small towns and postal codes worldwide
- Local news follows your home base in any country, in its own language, and widens to the region when a town has little news
- The welcome tour has five pages and covers every part of the app

**Better**

- The Density slider shows the same panels larger or smaller and leaves your arrangement alone. Slide it back and your layout returns
- Hiding or showing the menu no longer moves panels or cuts off the last row. Every panel you turn on has a place, and a longer Dashboard scrolls
- The Dashboard starts higher up: Density and your city moved into the title bar when there is room
- Newswire clocks: Los Angeles and Sydney take the place of Kyiv and Tehran
- The screen saver sets a long Dashboard side by side to fill the screen
- A panel you turn on appears in the part of the Dashboard you are looking at
- Zooming the map moves smoothly, and icons and names keep their place instead of flickering

**Fixed**

- Windows 10: the info box on the map shows its text
- Reset panel layout goes back to the arrangement INTMON starts with
- The Default layout stays in the title bar after you move a panel and restart
- Aircraft that send no call sign show a dash or their registration instead of "@@@@@@@@"
- The Widget, Screen saver and Settings buttons are drawn on the Newswire page too
- World clocks in a narrow window show fewer cities instead of times without names

## 0.6.1 (2026-12-29)

- Air Traffic says when the daily flight limit is reached and what time planes return, instead of "Checking air traffic…"

## 0.6.0 (2026-12-29)

- The screen saver now looks like your Dashboard, with world clocks along the top. It can follow your Dashboard, use any saved layout, or have its own
- Screen saver settings: pick the style, choose or edit its layout, and turn the clocks or motion off
- The mirrored reflection under the map and screen saver is gone
- The desktop widget can show the readings from any saved layout
- INTMON checks GitHub for a newer version when it opens, and the Update button in Settings installs it. Your settings and layouts are kept. You can turn the check off on the About page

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
- INTMON name and icon, its own version number and an About page
