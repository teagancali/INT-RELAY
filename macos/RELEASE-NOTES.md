<!-- Text for the release page. Put the Windows and the Mac ZIP in the same release, never the Mac one alone. -->
**INT RELAY is now INTMON**, for Mac and Windows.

## Install

**Mac** (Apple silicon, macOS 13 or later): download `INTMON-0.8.6-mac.zip` below, open it and drag INTMON to Applications. The first time, macOS blocks it because it has no paid Apple signature. Click Done, open **System Settings → Privacy & Security**, scroll down and click **Open Anyway**.

**Windows** (10 and 11): download `INTMON-0.8.6.zip` below, extract it and open `INTMON.exe`. If Windows warns you, click **More info**, then **Run anyway**.

**Coming from INT RELAY?** Download the file above and use it in place of the old app. Its Update button cannot install this version. Your settings and layouts are kept.

## New in 0.8.6

- Map: the National button has a menu. Add other countries by name and it zooms to the one you pick; the United States is the default

## Fixed in 0.8.6

- Map: removed the Israel button from the satellite picture bar
- Local news has Dallas outlets: FOX 4, WFAA, NBC 5, CBS News Texas and Dallas Express
- Dashboard: Local news no longer disappears when your home base has no local feed; it searches for your town instead
- Map: GPS jamming no longer draws green boxes where GPS is working

## What changed in 0.8.5

- Satellite pictures: a day that cannot be loaded now says so and is tried again after two minutes
- Satellite pictures are smoother and finer on close views
- The globe and map show the drawn map where the satellite had no daylight, instead of black
- Newswire: with one place picked, the bottom ticker and "Right now" stick to that place too
- Official notices no longer repeat a company's name
- Deep Space Network: long spacecraft names are no longer cut off
- Map toolbox: clicking its button no longer closes it straight away

## What changed in 0.8.4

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

By Teagan Cali. Built on [NORAD@home](https://github.com/ChrisToumanian/norad-at-home) 1.30.0 by Chris Toumanian. Free and open source under the MIT License.
