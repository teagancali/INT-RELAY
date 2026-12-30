# Should INTMON be rewritten in Rust?

**Recommendation: no.** A rewrite would not make the app noticeably faster, would
take many months, and would put working data feeds and the updater at risk. The
same effort spent on the existing code buys more.

This is a judgement from reading the code. Nothing was rewritten or benchmarked
in Rust, and the work estimates are estimates.

## What there is to rewrite

| Part | Size | Notes |
|---|---|---|
| Shared C++ (Windows and Mac) | about 45,000 lines | The largest files are `full-map.cpp` (4,000), `map-window.cpp` (2,600) and `render.cpp` (1,900). |
| Mac layer in `macos/` | about 6,000 lines | Much of it imitates Win32 and GDI so that the Windows code runs on a Mac. |
| Tests | about 8,000 lines | They test through C++ internals, so they would be rewritten too. |
| Third party | Astronomy Engine (C), SGP4, picojson, map data | |

## Would it be faster?

Not noticeably.

- The heavy work is pixel loops (map projection, the globe, night colors) and
  drawing through GDI and GDI+. The loops are already compiled with
  optimization. Rust compiles to the same kind of machine code, and calls into
  GDI+ cost the same from either language.
- CPU use is mostly decided by **how often** things are drawn. For example, the
  spinning globe was redrawn 60 times a second while its picture moved about 17
  times a second. Fixing that was a few lines of C++. A line-by-line rewrite
  would have carried the same waste across.
- Start-up time and memory are dominated by the map data and pictures, which
  would be the same size.

A real speed step would be drawing the map on the graphics card. That is a new
renderer, and it can be written in C++ as well as in Rust.

## Would it be easier to maintain?

Somewhat, in places.

In favor of Rust:

- The compiler rules out most memory and threading mistakes. The app starts many
  background fetches, so this counts.
- One build tool. Today the list of source files is kept by hand in both
  `windows/build.ps1` and `macos/build.sh`.
- Better types for "one of these" values than the current enums and tags.

Against:

- There is no ready-made Rust replacement for the way the two versions share
  code. The Mac layer imitates Win32. A Rust version would call Windows through
  the `windows` crate and would need a new drawing and window layer designed for
  both systems, or two user interfaces.
- The hard parts of this code are knowledge about each data feed and each
  Windows and macOS quirk. Changing language does not make those simpler.

Much of the maintenance gain can be had without a rewrite: split the largest
files, turn the `.inc` files into normal source files with headers, share one
source list between the two builds, and run the compilers' address and thread
checkers in CI.

## How much work?

For one experienced developer who knows Rust, Win32 and macOS, a rewrite with
the same features is roughly **6 to 12 months**, followed by a period of fixing
things that only show up in real use. New features would wait, or be written
twice.

## Risks to data streams

| Streams | What could go wrong |
|---|---|
| Aircraft, ships, military flights | Each service has its own fields, limits and fallbacks. A missed rule shows up as empty maps or blocked requests. |
| Satellites and space stations | SGP4 must give the same positions. A Rust crate exists, and its results would have to be checked against today's. |
| Sun, Moon, planets | Low if the C library is called directly. |
| News feeds, translation, trends | The readers tolerate malformed text and many date formats that were learned from real feeds. |
| Weather, fire, quake, traffic, energy, space weather and other feeds | Dozens of small readers. Each is easy to port and easy to get subtly wrong, and some only return data during events, so a mistake can go unseen for weeks. |
| Satellite pictures, street tiles, built-in map files | Custom binary readers. Off-by-one errors draw garbage. |
| Ham radio receivers (APRS) and local sensors | Need real equipment to test. |

## Risks to features

| Feature | Risk |
|---|---|
| Updates | **Highest.** Installed copies accept a new version only with the right ZIP name, file name, version information and, on Mac, identifier and signature. One mistake strands users on the old version. |
| Settings, layouts, saved places, notes | The JSON files must be read exactly, or people lose their setup. |
| Screen saver, tray widget, start at login | Small, but full of Windows and macOS special cases. |
| Map and panels | The largest part, and the one where "looks and feels the same" is hardest to test. |
| Seven languages | Text lookups must all be carried over. |
| Hardware readings, music, sound spectrum | Separate system interfaces on each system. |

## What to do instead

1. Measure on real hardware with a profiler (Windows Performance Analyzer,
   Instruments on Mac), one page at a time, and fix what tops the list. Likely
   places: the map's animation rate on World, National and Local, and how much
   of the window is redrawn for each frame.
2. Do the maintenance steps listed above, a little at a time.
3. Reconsider if the app gets a new graphics-card renderer. That would be the
   natural moment to choose a language for that one part.
