# Web guide

OPTIONS -> SYSTEM -> WEB GUIDE (`web_guide=0|1` in `tmc3ds.ini`, off by default). While it is on the cell shows
an address such as `192.168.1.50:8080`; a browser on the same network that opens it sees the game in progress: all of
Hyrule drawn with the game's own graphics, Link on it, and a marker for every heart, item, sword skill, kinstone, shells
chest, rupee chest and dungeon item; those already taken carry a green check, and a box hides them. Each kind can be
shown or hidden, or all at once. The page is in the game's language: English, French, German, Spanish
or Italian, and Russian with the USA ROM's Russian fan translation. The item and region names come from the ROM; the bosses'
are the figurines', copied into the page's texts (`TEXT` in `index.html`). Four sections, each with its own address, so the browser's back button works:

| Section | Address | What it has |
|---|---|---|
| Map | `#map` | The list of what is missing, in groups that fold; a click flies the map to it. For something inside, the map marks the entrance, a card shows the room and "See it from inside" opens the place. |
| Dungeons | `#dungeons`, `#dungeons/1/0` (dungeon, floor) | The six dungeons and the Royal Crypt: completed or not, things found. Each one: its boss and mini-bosses, rooms visited, and floor by floor its whole plan with everything marked, fights included. Over the plan: the floors in a column to pick from, and an icon with taken/total for each thing (map, compass, keys, hearts, items, kinstones, shells, rupees), of the floor or, at a press, of the whole dungeon. |
| Indoors | `#caves`, `#caves/12` | Some 200 caves, houses, Minish holes and the like, by region; each opens as one picture of its rooms. Those with nothing to find are behind a box. |
| Inventory | `#items` | The items owned. |

The rooms of a place are only downloaded when it is opened. The button with the target, or the name of the place at the
bottom left, goes to where Link is: the floor or cave he is in, with his face on it, and from then on the page follows him
through doors until the map is moved by hand.

It is read only: it answers `GET` and nothing a browser sends changes the game. There is no password, so anyone on
the same network can open it while it is on.

## How it works

`platform/3ds/source/web_guide_3ds.c`, one thread below the game's priority (core 1 when the app has a share of it).
The game thread only runs `WebGuide_Tick` (the switch): the data is the snapshot the bottom screen takes anyway
(`port_second_screen_state.h`). The browser does the drawing.

| Request | Answer |
|---|---|
| `/` | `romfs:/web/index.html`, ~75 KB, no outside resources |
| `/places` | the list of places of the ROM's region, `romfs:/web/places-usa.json` or `places-eu.json`, ~45 KB (below) |
| `/icons` | 172 icons of 24x24 RGBA5551 from the ROM: items 0-127, the kinstone pieces 101-118, Link's face (the pause map's marker) and the pause map's marks (its sprites 0x5B-0x73; the numbers with no sprite are empty) |
| `/marks` | what the game's map marks, from the ROM's tables: `[kind, index, icon, x, y]` of each (below) |
| `/gfx/room/A/R` | a room's map (area A, room R), as pieces |
| `/gfx/tiles/A/SET` | a tile set and its palettes, as pieces |
| `/gfx/meta/A` | an area's metatiles, as pieces |
| `/gfx/zones/A` | areas 1 and 2 only (Minish village, Hyrule Town): the tiles the game swaps by where Link is, with their regions |
| `/gfx/tree` | the tree object that hides a Minish hole: tiles, palette and sprite piece |
| `/gfx/common` | the palettes the game loads once, which every room starts from |
| `/map` | the pause map, 240x160 RGB565 little endian (76800 bytes); 503 until the bottom screen has painted its map |
| `/events` | server-sent events, one connection per page |
| anything else | 404; another method, 405 |

A piece is a 16-byte head (destination, unpacked size, stored size, packed or not) and its bytes exactly as the ROM has
them: the console does not unpack or draw anything, the page does (`web_guide_rom_3ds.c`). The page keeps them in the
browser's cache, by version and ROM, so only the first visit downloads them.

Events: `meta` (version, ROM region, language, map regions, the COLOURS curve), `names` (item names, 16 at a time),
`places` (place names), `state` (items, counters, the save's flags and which marks show, when they change, at most once a second) and
`position` (when it changes, at most every 250 ms). A comment line every 15 s finds the pages that went away. Six
connections at most; every socket is non-blocking, and at most 4 KB go out per nap. The listener opens again by itself
after losing the Wi-Fi.

## The list of places

`tools/web-guide/gen_places.py` writes both files from the decompilation's data (positions, flags and item ids; no game
art or text), so they ship with the app; run it again if `data/map` or the gifts listed in it change. `--check ROM`
compares the chests, items and rooms with a ROM: Europe matches (415 chests and items); there was no USA ROM to check.
A place counts as taken by the save's own flag, or by the inventory for what has no flag.

The files also have what the page shows from inside. The dungeons' floors are the game's own (`gDungeonLayouts`,
`src/common.c`): rooms at their place in the area, `map_y % 0x800`. A room counts as visited by the flag its
`ROOM_VISIT_MARKER` sets, the one the game's dungeon map uses. A dungeon is completed by its `LVn_CLEAR` flag (`ENDING` for
Dark Hyrule Castle), a fight is won by its own flag, and a boss also by the dungeon's. The other interiors are the rooms
of an area joined by doors or touching each other; `INTERIORS` says what each area is and `DUNGEONS` who is fought where.

The trees that hide a Minish hole (`TREE_HIDING_PORTAL`, five on the overworld) are objects: the room's map has only a
brown filler below. `trees` in the files says where they are and the flag that says each is gone; the page draws the tree,
or the stump the game puts there (`CreateMinishEntrance`), by the save.

## What the game's map marks

`/marks` sends every mark there can be, once, and `state` says which show, so the page follows the console's map:

| Mark | Where | Shown when |
|---|---|---|
| Next goals (the elements' emblems and the red checks) | `gUnk_08128F58` | its bit of `hints` (`gSave.map_hints`) |
| Wind crests | `gUnk_08128024`, where each leaves Link | always; ticked when its bit of `crests` is set |
| Kinstone fusions | the fusion's `WorldEvent`, `_c`/`_e` | its bit is set in `fusions` and not in `fusionsDone` |

The goals are drawn larger, on top, and never join another mark's group. The five sparkling trees are a kind of their own,
ticked when the tree is gone. The game's map does not mark those, nor the wind crests on the 3DS.

## Cost

Memory: the 16 KB stack plus one block of 46 KB while on, and the 1 MB socket buffer of `net_3ds.c`, which is
shared: with AUTO UPDATE on (the default) the update check has already allocated it, and it is never freed.

The first visit takes 14-20 s to draw all of Hyrule on a 2DS (~55 KB/s per connection); the map can be used meanwhile.

Old 3DS (2DS), debug build, 2026-12-25, walking by script in the eastern hills (state 27), one run each:

| Web guide | fps | p99 ms | >25 ms | work ms |
|---|---|---|---|---|
| on, no page | 59.26, 59.28 | 24.9, 24.7 | 3 of 530, 3 of 535 | 1.85, 1.82 |
| one page, two loops downloading page, places, icons and graphics without a pause | 59.19, 59.17 | 24.9, 24.5 | 4 of 560, 5 of 536 | 1.85, 1.90 |

The first prototype (map and items only), same console and day; `>25 ms` counts late frames:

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

- Another fan translation shows the page in English, and its names only if it keeps the ROM's own letters and tables.
- What a place needs (an item, a fusion, a point of the story) is only told for the fusions; the rest is just marked.
- Rooms are drawn as the ROM has them: what the game adds while playing (doors opened, people, chests) is not in them, but for
  the trees over the Minish holes.
- The marks were checked with a save in the Cave of Flames (Deepwood Shrine completed): the bosses and the completed mark
  of the later dungeons, and the ending, were not seen with a real save.
- The way in marked for a place is one of its entrances, not the way through several rooms.
- Left for later: quests and the list of kinstone fusions.
