<!-- Text for the release page. Put the Windows and the Mac ZIP in the same release, never the Mac one alone. -->
**INT RELAY is now INTMON**, for Mac and Windows.

## Install

**Mac** (Apple silicon, macOS 13 or later): download `INTMON-1.0.1-mac.zip` below, open it and drag INTMON to Applications. The first time, macOS blocks it because it has no paid Apple signature. Click Done, open **System Settings → Privacy & Security**, scroll down and click **Open Anyway**.

**Windows** (10 and 11): download `INTMON-1.0.1.zip` below, extract it and open `INTMON.exe`. If Windows warns you, click **More info**, then **Run anyway**.

**Coming from INT RELAY?** Download the file above and use it in place of the old app. Its Update button cannot install this version. Your settings and layouts are kept.

## New in 1.0.1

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

## Fixed in 1.0.1
- Fixed a crash that could close the app while it checked for breaking news
- The Dashboard fills at once when the app opens: panels show their last readings, marked with their time, while new ones load
- Zooming the map no longer stalls or blurs when zooming in from far out
- Alerts keep arriving promptly on a Mac with the window closed: macOS no longer puts the app to sleep
- Snooze and Dismiss on the alert banner also close the pop-up
- The time on the Air Traffic panel is no longer cut off
- Long satellite numbers no longer crowd the Satellites panel

## New in 1.0.0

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
- The news keeps being watched with the window closed to the tray, and refreshes every three minutes while alerts are on
- A headline about a strike on a country now pins the country struck on the map
- New posts, reports and alerts decipher into place, as new headlines do

## Fixed in 1.0.0

- OSINTwire, alert settings and the AI setup steps now fit on laptop screens, including the pace chart, odds, Risk watch and the Mute and quiet hours buttons
- Small windows: the Newswire panels, the alert banner and the footer no longer overlap or collapse, and the Watch cards show their whole text
- Dismiss on the alert pop-up also takes the banner down
- The local model's replies are no longer cut off or run together
- Mac: the OSINTwire sidebar icon shows, and text that has to be cut short ends in "…"

## New in 0.9.2

- A tidier top bar: AI on the left, Night and Full view at the far right on every page, and less empty space under the logo

## Fixed in 0.9.2

- Screen saver: the city clocks across the top show the whole time with AM or PM, instead of cutting it short
- Screen saver: the Quasar skin's small dials show the right minutes, and appear for one-digit hours too
- Switching between AM/PM and 24-hour updates the Map's city times and the Newswire ticker at once
- The odds widget and "While you were away" no longer say "1 hours" or "1 days"
- Odds widget: a resize that fails can no longer write past the end of its picture

## New in 0.9.1

- A setting for the clock: AM/PM is now the default, and "24-hour" in Settings, General brings the old style back. UTC stays 24-hour
- Dashboard and Map each keep their own list of sources, so turning one on for the map leaves the Dashboard alone
- Dashboard: adding panels no longer shrinks the page or leaves bars at the sides; it scrolls instead
- A bigger INTMON logo in the middle of the top bar on every page, Full view too, and brighter
- Newswire: a small "Event history" box shows what each source has just brought in, and new headlines decode into place
- Newswire: point at Risk watch to see what its numbers mean
- Newswire: local time comes first in the clocks, with Los Angeles added
- Newswire: the odds chart keeps its room on smaller windows

## Fixed in 0.9.1

- Newswire: the big odds chart was missing on many screens. It now shows, and takes much more of the page
- Newswire: a slight sideways scroll no longer cuts the first letter off lines in a list

## New in 0.9.0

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

## Fixed in 0.9.0

- Mac: the countdown bar under the featured odds moves smoothly instead of once a second

By Teagan Cali. Built on [NORAD@home](https://github.com/ChrisToumanian/norad-at-home) 1.30.0 by Chris Toumanian. Free and open source under the MIT License.
