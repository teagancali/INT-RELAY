<!-- Text for the release page. Put the Windows and the Mac ZIP in the same release, never the Mac one alone. -->
0.8.0 was published under the old name, INT RELAY.

**Watch alerts, map tools, live prediction odds and optional on-device AI**, for Mac and Windows.

## Install

**Mac** (Apple silicon, macOS 13 or later): download `INT-RELAY-0.8.0-mac.zip` below, open it and drag INTMON to Applications. The first time, macOS blocks it because it has no paid Apple signature. Click Done, open **System Settings → Privacy & Security**, scroll down and click **Open Anyway**.

**Windows** (10 and 11): download `INT-RELAY-0.8.0.zip` below, extract it and open `INTMON.exe`. If Windows warns you, click **More info**, then **Run anyway**. Already on 0.6.0 or later? Open Settings and press Update. Your settings and layouts are kept.

## What changed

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

By Teagan Cali. Built on [NORAD@home](https://github.com/ChrisToumanian/norad-at-home) 1.30.0 by Chris Toumanian. Free and open source under the MIT License.
