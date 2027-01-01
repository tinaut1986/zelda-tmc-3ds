# Save states

PLAN P1.8 and P1.8b. In every build: the STATES tab on the bottom screen, and `SITE SAVESTATE` /
`LOADSTATE` / `DELSTATE` / `STATES` on the in-game FTP server in debug builds
(`tools/tmc-link/tmc-link.py savestate`, `loadstate N`, `states`).

Code: `platform/3ds/source/save_state_3ds.c` (files and jobs, the two formats),
`save_state_reader_3ds.c` (the thread that reads the list and the pictures),
`state_symbols_3ds.c` (the names of the game's globals and functions),
`state_pointers_3ds.c` (which words are pointers), `state_blob_3ds.c` (the reserved table),
`tools/gen_state_symbols.py` (fills it after the link), `tools/state-census/census.py` (checks
a state for pointers nobody covers), the STATES tab in `bottom_compact_3ds.inc`.

## Files

`states/tmc-state<id>.bin` in the data folder, with the top screen at the time in
`states/tmc-state<id>.thm` (200x120 RGB565). The list is open ended, newest first; the
number shown is the position in it (so it changes when a state is saved or deleted), the
id only names the file. A save is written beside the old file and swapped in, so a failed
one leaves the old state alone.

The list is read the first time the tab opens, on a thread of its own, newest ids first and
the pictures on the screen in between: the game and the tabs go on meanwhile. A save, load or
delete asked for before it ends waits for it, and the thread stays off the card while one runs.

A state is a header (where, when, health, rupees, the build that saved it) and the game's
globals: everything the game keeps, including the emulated GBA memory (`gEwram`, `gVram`...),
the entities, the room, the player.

## Format 2: independent of the build

A state written by any build loads into any other build of the same ROM, whatever the game's
sources did in between (a global added, moved or removed, a function moved).

| Part | How |
|---|---|
| the game's `.data` / `.bss` objects (the brackets of `3dsx.ld`) | by **name**, with their size |
| pointers inside them | as relocations: another global's name + offset, or a function / constant of the game by the hash of its name + offset |
| pointers into the ROM image | moved on load: the image is allocated at boot, every word that points into the old place is moved |
| audio bookkeeping (`gMPlay*`) | not saved; the room music is restarted from its id |

The names come from the linked ELF: `tools/gen_state_symbols.py` runs after the link (CMake
POST_BUILD) and patches the table into `gStateSymbolBlob` (`state_blob_3ds.c`); the CIA is made
from that ELF. A binary that was not post-processed has no table and saves format 1.

On load: the file is read and parsed whole before anything is touched; each global is copied
back by name (a global this build no longer has is dropped, a new one keeps its live value, a
resized one gets the part both have); ROM pointers are moved; the relocations are applied; the
entity lists are checked and repaired (below); the room music restarts.

Format 1 (a raw copy of `.data`/`.bss` with the game pinned at fixed addresses by
`3dsx.ld`: data at 0x65D000 and `.bss` at 0x665000 since 2027-01-01 (the import of GBA saves; 0x658000 and 0x660000 since 2026-12-25 (the web guide); 0x654000 and 0x65C000 since 2026-12-16 (the colour grade and the turbo button together grew the read-only data past 0x650000); data at 0x650000 and `.bss` at 0x658000 since 2026-11-23, when the colour grade grew it past 0x64C000; data at 0x64C000 and `.bss` at 0x654000 since 2026-11-19, second move (0x648000 and 0x650000 earlier that day; 0x644000 and 0x64C000 since 2026-10-25, second move; 0x640000 and 0x648000 earlier that day; data at 0x63C000 since 2026-10-24, 0x63A000 since 2026-10-21, 0x634000 since 2026-10-19; format 2 states, which carry their globals by name, are not affected by a move of the pins), `.bss` at 0x640000 before 2026-10-25 (data at 0x630000 before, 0x620000 / .bss 0x630000 before RetroAchievements)) is still read, and loads only into a build
with the same layout fingerprint.

## What to keep in mind when changing the game's code

**Adding, removing, renaming or resizing a global is safe** (renaming loses its value in old
states). Except while issue #19 is open: a resize that moves the globals after it (the statics
of `port/port_linked_stubs.c` sit among the game's) left a state of the Minish Woods drawing wrong tiles.

**A new global that holds a pointer** needs to be covered, or a state keeps a stale address
after a rebuild and the game crashes on load. `state_pointers_3ds.c` has the rules:

1. A word that is exactly the start of a function or constant of the game, or of another saved
   global, is a pointer. Nothing to do.
2. A pointer into the *middle* of another global (an entity link, a table of pointers into
   `sTileSetsResolved`) is recognised only where the holder is known: add it to `kInner`. For
   a table of pointers into the middle of constants (`gBgAnimations`), `kConstInner`.
3. Globals bigger than 16 KB (tile maps, the emulated memories) are saved but never scanned,
   except the first word of `gMapBottom` / `gMapTop` (`kHeadOnly`: their BG settings pointer).
   A word pointing into the middle of `gScreen` or `gScriptExecutionContextArray` is a pointer in
   any holder (`kInnerTargets`). Each entity's `scriptContext` field (+0x84) points into the
   latter; states written before 2026-10-13 hold it unrelocated, so on load it is put back from
   `gEntityScriptCtxTable` (`RepairEntityScriptContexts`), which `Port_SetEntityScriptCtx` keeps
   equal to it.
4. A word that is exactly the start of a slot of `gEntities` / `gAuxPlayerEntities` is a pointer in
   any holder (`kSlotTargets`): a static or a manager field that keeps an entity (as
   `gSleepBubbleEntity` did, Luma dump 14) needs no rule. The middle of a slot still does.
5. `kNotSaved`: runtime objects and audio bookkeeping.

A pointer to something that is not the game's code, constants or globals (a heap object, a
libctru handle) cannot be saved: keep it out of the game's globals, or in `kNotSaved`.

**Check a change** with the census: save a state, fetch it, run it against the ELF of the
build that wrote it:

    tools/state-census/census.py tmc-state8.bin build-3ds/game/tmc-3ds.elf --uncovered

It lists words of the saved globals that point into the binary and that no relocation covers.
Most are numbers that look like addresses (positions, tile pairs, packed script data); one
that is really a pointer needs a rule. The real test is to save, change the game's code (any
global or function), rebuild, install and load: the position must be exact and the game must
go on.

## States from before a rule existed

A state keeps the raw address of any pointer the rules did not cover when it was saved, and
after a rebuild that moved the target it is stale. `LoadNamed` repairs the two known cases
instead of trusting them: the BG settings pointers of the map layers and of `gUI` that are not
one of `gScreen`'s BGs are put back on BG1 / BG2 (`RepairScreenPointers`), and a
`gBgAnimations` entry that did not come back as a relocation ends the list (a stale frame
pointer made `LoadBgAnimationGfx` fault). Both showed up as a view stuck at 240x160 and as a
crash a few seconds after the load. Any new holder of pointers that old states lack needs the
same: a rule for new states and a repair here for the old ones.

## What to keep in mind

- **Audio**: the engine's own state is not part of a state; on load the saved room music is
  stopped and requested again.
- **Jobs** run at the top of the game's main loop (`SaveState_Service` in `AgbMain`), where
  no game function is half way through. Saving needs a game running; loading works from
  anywhere (title, file select, menus).
- **A new `port/` file with runtime objects** (threads, handles, `jmp_buf`s, pointers to heap
  buffers) must be left out of the game's objects in `3dsx.ld` (see the exclusions there), or
  those objects would be saved by name and restored dead.
- **The checkout's path** must not contain a folder named `port`, `libs` or `platform` above
  the repository, or the object patterns of `3dsx.ld` stop matching; the link then fails on the
  `.bss` bracket check.
- **A pin overflowing** fails the link with an `ASSERT` naming it; raise the pin. Only format 1
  states are lost by that.

## Not done

- Pointers to heap memory other than the ROM image, if the game side has any, are kept as
  they are; they are right while the boot allocations do not change.
- States of other scenes than the ones tried (the census was run on Hyrule Field): a holder
  nobody listed shows as a crash on load into a different build. Run the census on a state of
  each new kind of room.
- Format 1 states are not converted.

## Stale words are inherited (issue #31)

A stale word does not stay in the state that brought it: loading the state puts it back in
memory, and every state saved after that, by any build, saves it again. The owner's states of
2026-10-15 (made by dev.45.7) still held, in the heads of the empty entity lists, the addresses
those heads had before RetroAchievements moved `.bss` up 0x10000; on save they were "relocated"
faithfully into the middle of `gMapTop`, and leaving the room walked a list into tile data
(`ent = 0x101e101e`, or an entity with `ENT_SCRIPTED` and no context: Luma dumps 15 to 19). A
rule added later cannot fix such a word, because by then it looks like a pointer to something
else.

So the load also checks the structures whose shape is known instead of trusting their words.
`RepairEntityLists` walks each of the nine lists of `gEntityLists` from its head over slots of
the entity pools (`gPlayerEntity`, `gAuxPlayerEntities`, `gEntities`) and of the manager pool
(`gUnk_02033290`, 32 slots of 0x40) only, rebuilds the back links and `last`, closes a list where
it leaves them, frees a live slot that no list reaches (never the player), and recounts
`gEntCount` / `gManagerCount`. The SD log says `state: entity lists repaired: N closed, M stray
slots freed` when it changed anything. The owner's Link's-room state: 6 lists closed, 2 stray
slots (a second bed cover and a thought bubble) freed; it then leaves the room cleanly.

A structure of the same kind (a pool with its own links) that shows up in a crash after a load
gets the same treatment here, not only a rule in `state_pointers_3ds.c`.

## States saved inside a subtask (the map hint that locked Link)

A subtask (pause menu, map hints, kinstone menu: `src/subtask.c`) moves the room's entity lists into
`gEntityListsBackup` in `Subtask_FadeIn` and runs on empty ones until `Subtask_FadeOut` copies them back
(`gUI.nextToLoad` 1 to 3 while `gMain.substate` is `GAMEMAIN_SUBTASK`). A state saved there has the room's
entities only in the backup, so `RepairEntityLists` took them for strays and freed them: with the NPC whose
script would give Link his controls back (the map hint of Gentari's house, area 0x20 room 00) gone, Link
stayed in `controlMode` 3 after closing the hint. Since 2026-10-17 the repair also walks the backup while a
subtask is up (its lists end at the live heads, not at the backup's). Each stray it does free is written to
the SD log (`state: stray slot N kind K id I ...`).
