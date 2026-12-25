# Web guide (prototype)

OPTIONS -> SYSTEM -> WEB GUIDE (`web_guide=0|1` in `tmc3ds.ini`, off by default). While it is on the cell shows
an address such as `192.168.1.50:8080`; a browser on the same network that opens it sees the game in progress:
the pause map with Link on it, the rooms visited in the current area, hearts, rupees, shells and the items owned.
Unrevealed regions stay covered and items not found yet have no name. Texts are Spanish or English; the item and region
names come from the ROM, in the save's language.

It is read only: it answers `GET` and nothing a browser sends changes the game. There is no password, so anyone on
the same network can open it while it is on.

## How it works

`platform/3ds/source/web_guide_3ds.c`, one thread below the game's priority (core 1 when the app has a share of it).
The game thread only runs `WebGuide_Tick` (the switch): the data is the snapshot the bottom screen takes anyway
(`port_second_screen_state.h`). The browser does the drawing.

| Request | Answer |
|---|---|
| `/` | `romfs:/web/index.html`, ~10.5 KB, no outside resources |
| `/map` | the pause map, 240x160 RGB565 little endian (76800 bytes); 503 until the bottom screen has painted its map |
| `/events` | server-sent events, one connection per page |
| anything else | 404; another method, 405 |

Events: `meta` (version, language, map regions), `names` (item names, 16 at a time), `state` (items and counters, when
they change, at most once a second) and `position` (when it changes, at most every 250 ms). A comment line every 15 s
finds the pages that went away. Four connections at most; every socket is non-blocking, and at most 4 KB go out per nap.
The listener opens again by itself after losing the Wi-Fi.

## Cost

Memory: the 16 KB stack plus one block of 25-30 KB while on, and the 1 MB socket buffer of `net_3ds.c`, which is
shared: with AUTO UPDATE on (the default) the update check has already allocated it, and it is never freed.

Old 3DS (2DS), debug build, 2026-12-25, walking by script; `>25 ms` counts late frames:

| Scene | Web guide | fps | p99 ms | >25 ms | work ms |
|---|---|---|---|---|---|
| Minish path (state 22) | off | 59.83 | 19.8 | 0 of ~940 | 2.84 |
| | on, no page | 59.83 | 19.4 | 0 of 939 | 2.83 |
| | one page | 59.84 | 19.6 | 0 of 929 | 2.83 |
| | three pages | 59.82 | 20.0 | 0 of 932 | 2.87 |
| | one page, page and map downloaded every ~3 s | 57.98 | 19.9 | 1 of 940 (log, below) | 2.91 |
| Eastern hills, two rooms (state 27) | off | 59.34 | 24.4 | 3 of 497 | 1.78 |
| | on, no page (last of three) | 59.46 | 23.8 | 2 of 486 | 1.80 |
| | one page | 59.48 | 24.4 | 2 of 487 | 1.81 |
| | one page, page and map downloaded every ~3 s | 59.23 | 25.1 | 5 of 489 | 1.83 |

- A single frame of ~0.5 s appears now and then with the guide on or off: the debug log writing its 16 KB buffer to the SD
  (every ~115 s in three idle hours with the guide off). The first two runs with no page in state 27 had one late frame
  each: 518 ms, right after the log's buffer filled, and 70 ms, cause not found, not seen again.
- Not measured: a New 3DS, dungeons and boss fights, a weak Wi-Fi signal, hours with a page open.

## Known limits

- The rooms are those visited since the game was opened, not since the save began.
- The map needs the MAP tab to have been shown once since the game was opened.
- Left for later: quests, kinstone fusions, what is missing (with spoilers hidden).
