# The Minish Cap 3DS Platform

This target builds the native dual-screen Nintendo 3DS frontend.

Outside gameplay, the bottom screen shows a procedural gold-framed Triforce;
touching it opens the existing Minish Cap Settings hierarchy.

## Console Installation

Install the CIA from the latest release (or `build-3ds/game/tmc-3ds-v<VERSION>.cia`):

```text
tmc-3ds-v<VERSION>.cia
```

Then create this directory on the SD card:

```text
sdmc:/3ds/Minish Cap 3DS/
```

Place a legally obtained clean ROM there. Any `.gba` filename is accepted.
Without a ROM there, the one in the original port's folder
(`sdmc:/3ds/The Minish Cap 3DS/`) is read in place, so it is not on the SD
twice. At the first launch with no save of its own, if the original port's
folder has saves (`*.sav`), the bottom screen asks whether to copy them here
(A) or not (B); the answer is kept in `upstream-import.txt` and not asked
again. The original folder is never written to.
The port detects USA and European game codes at runtime and activates the
matching internal data profile before boot. Expected SHA-1 values:

```text
USA:    b4bd50e4131b027c334547b4524e2dbbd4227130
Europe: cff199b36ff173fb6faf152653d1bccf87c26fb7
```

The ROM is read locally from the SD card and is never copied into the CIA.

Audio requires a working 3DS DSP firmware setup. On Luma3DS, use Rosalina's
`Dump DSP firmware` option if homebrew audio is unavailable.

## Controls

- A, B, R, L, START, SELECT and the D-pad / Circle Pad as on the GBA.
- **X and Y** (also ZL and ZR) use an item of their own, like B. Assign it on the bottom
  screen: tap A, B, X or Y in the right-hand column (the button stays selected), then the
  item in ITEMS; tapping X's or Y's item again clears that button. X/Y assignments are kept
  for every save file (`tmc.softslots` in the data folder); in a save without that item the
  button does nothing.

## Display

- Top screen: selectable Wide, Original, and Stretch aspect ratios.
- Display styles, in menu order: linearly filtered Blur, 2x sharp Bilinear,
  and centered one-pixel-per-source-pixel Pixel Perfect. Fresh installations
  start with Bilinear and Wide; valid saved choices are restored on later
  launches.
- Full View: on New 3DS and Old 3DS/2DS, selecting Wide + Pixel Perfect renders
  every room at 400x240; a room smaller than that is centred with black borders and
  interiors keep the 1x pixel size (no zoom). Dialogues keep the 400x240 view (the text box is centred); room-name
  banners, transitions and unsupported
  effects fall back safely to the established presentation.
- Scenes the GBA drew as one fixed 240x160 picture are extended in Full View with generated
  pictures in the romfs (`docs/wide-scene-extension.md`): the Minish portal cutscene (falling into
  the mushroom ring) at 400x240, its 256x320 picture centred, 240 lines of it at once; the title
  screen at 400x240, its forest extended to the whole view, the light rays coming from the top
  and the sword moving away across it. A picture of one's own in the data folder
  (`portal-cutscene-strips.bin`, `title-forest.bin`, from `tools/scene-extend/to_console.py`)
  replaces the shipped one.
- Bottom screen: 320x240 map, dungeon/status information and touch item UI.
- Rendering: the GPU renderer (PICA200, Citro3D) draws every layer; the software GBA PPU
  stays as the reference for GPU CHECK and as the fallback.
- Performance profile: selected automatically from the detected console model.
- New 3DS: requests 804 MHz, L2 cache and access to the extra application core.
- ZL and ZR (New 3DS): two more item buttons, set as X and Y are. OPTIONS -> INTERFACE -> ZL / ZR (`zl_zr_tabs=0|1`,
  ITEMS by default) gives them to the bottom screen instead: ZL the tab before, ZR the next one; their items stay stored.
- Turbo: hold the C-stick in any direction (New 3DS) or the button picked in OPTIONS -> GAME ->
  TURBO BUTTON (X or Y; `turbo_button=0|1|2`, OFF by default) and the game runs at the chosen
  2x-5x speed, on Old and New 3DS. OPTIONS -> GAME -> TURBO MODE (`turbo_mode=0|1`, HOLD by
  default) picks how it triggers: HOLD runs while the button is down, TOGGLE latches on each
  press until pressed again; the C-stick stays hold-based in both. The button is not an item
  button while assigned: its old item stays stored and comes back when the turbo moves to the
  other button or OFF. Meanwhile the button shows the turbo's own icon (a fast-forward mark,
  `port/port_turbo_icon.h`) where an item's would be, on the top screen's HUD and on the bottom
  screen's equip cell alike.
- Old 3DS: experimental CPU-renderer and audio optimizations plus adaptive
  presentation skipping target 60 Hz engine timing when visual rendering falls
  behind. Input, touch, audio and lifecycle processing continue on skipped
  presentation ticks; visual FPS may be lower.
- Bottom-screen scheduling: touch state is sampled on every engine tick;
  interactive hitboxes are promoted with the physically visible buffer, and
  unchanged static pages avoid redundant paint/upload work.
- Bottom screen: a bar of icon tabs (map, items, quest, save states, achievements, options and,
  in debug builds, the bug icon for DEBUG). OPTIONS holds the display, turbo, theme, tab
  position and UPDATES channel.
- AUTO UPDATE (OPTIONS -> UPDATES, `auto_update=0|1` in `tmc3ds.ini`, on by default), after `../mzm` and
  `../sm-3ds`: the game looks for a newer build when it opens (off: no check until CHECK is pressed) and, if
  one is found, a window over every tab asks LATER / INSTALL; nothing installs by itself, and a failed
  check (no Wi-Fi) shows nothing. INSTALL downloads, installs and closes the game (`updater.c`,
  `Updater_AutoPrompt`).
- WEB GUIDE (OPTIONS -> SYSTEM, `web_guide=0|1` in `tmc3ds.ini`, off by default): a read-only web page on port 8080 with
  Hyrule's map, what is missing on it, the position and the items, for a browser on the same network (`docs/web-guide.md`).
- GBA look (`gba_look_3ds.c`, OPTIONS: GBA GRID and GBA FRAME; `gba_grid=0..3` and `gba_frame=0|1` in
- IMPORT GBA SAVE (`vc_save_import_3ds.c`, `vc_save_screen_3ds.c`, #66): copies a save from a GBA version of the game installed on the
  console, Nintendo's Virtual Console title or an injected ROM, into a slot of this one. Asked once by itself, at the
  first start that finds one (`vc-import.txt` keeps the answer), and again at the start after OPTIONS -> SYSTEM ->
  IMPORT GBA SAVE (`vc_import=0|1` in `tmc3ds.ini`). The questions are asked in the game's own file select, which
  shows the GBA game's three files and then ours, with the same list and the buttons on the bottom screen (touch
  works too). The player picks the save and the slot, an empty one first; a
  used slot asks again, and the save file is copied to `*.pre-vc-import.bak` before anything is written. The GBA
  title is only read: the system decrypts its save data (FSPXI, reached through Luma3DS 10 or newer). The save has to be
  from the same region as the ROM. Debug builds also take `debug/vc-container.bin` as one more title's.
- GBA look (`gba_look_3ds.c`, OPTIONS: GBA GRID and FRAME; `gba_grid=0..3` and `gba_frame=0..2` in
  `tmc3ds.ini`), after `../mzm`: GRID darkens one screen row in every two of the game's pixels (HIGH
  also the columns) at any scale; FRAME (NO / GBA / BLUR) draws the console's body (GBA) or a blur of the picture's own colours (BLUR, an
  ambilight, `TopBlur*` in `platform_gpu_3ds.c`) in the border of the 240x160
  (Pixel Perfect) and 360x240 (Scaled) pictures. FRAME is for VIEW: ORIGINAL only (locked, shown as `---`,
  in WIDE, which fills the border with world); in WIDE the GRID covers the whole 400x240, border included,
  in every other view only the picture. The frame's artwork is `romfs/gba-look-frame.lz4` (mzm's, LZ4 of a 512x256 tiled RGBA8).
- WIDE + AI (`wide_ai`, `wide_ai_asked` in `tmc3ds.ini`), after `../mzm`: the scene extensions made with a
  generative AI (the portal's sides, the title's forest, the file select's cave) are shown only in WIDE + AI,
  the second stop of OPTIONS -> VIEW (WIDE, WIDE + AI, ORIGINAL). The first time WIDE is on, the bottom screen
  asks once whether to show them (YES is WIDE + AI); the answer is kept. Where WIDE + AI has no picture the
  border stays black. The VIEW stops are WIDE, WIDE + AI, ORIGINAL. Extensions made by code from the game's own art,
  with no generative AI (the pause menu's background, the procedural room border), show in plain WIDE as well
  (`ScenePicture.procedural` in `platform_gpu_3ds.c`; made in the game, never shipped): WIDE + AI exists only for players who want nothing from a
  generative AI (owner, 2026-10-25). (WIDE + BLUR, `wide_blur`, a blurred border
  grown from the picture and the rooms around it, was dropped on 2026-10-20: too costly on the Old 3DS while
  scrolling; a file's `wide_blur` is ignored.)
- NEIGHBOURS (`neighbour_rooms=0|1` in `tmc3ds.ini`, OPTIONS, next to FRAME): the rooms drawn beside a room
  smaller than the Full View (`port/port_neighbour_rooms.c`). OFF: only the room (the camera centres it as before
  P4.9); ON (default): the neighbours, with their doors. Only in the WIDE stops (the view that has room beside the
  room); in ORIGINAL it does nothing.
- Show FPS: a compact lower-left top-screen box of four lines, averaged over
  the last second: the game's rate (green from 59, yellow from 50, red below),
  `L` the logic's ms per tick, `G` the GPU's ms per presented frame and `S` the
  rate frames reach the screen.
- Diagnostics (debug builds): the DEBUG tab's SCREEN DUMP writes numbered `debug/tmc-dump-*`
  files (top and bottom screenshots, memories, state, performance data); there is no button
  chord. See `docs/debug-tools.md`.
- System lifecycle: HOME, sleep and application close events are handled by the
  regular 3DS applet loop.
- Boot: the top screen shows the logo (`romfs/splash.rgb565`, 400x240, the
  whole logo inside a margin) and the bottom a gold triforce turning while the
  ROM loads (`Platform3DS_BootAnimStart`/`Stop`); no boot text and no fixed
  delay. A fatal message (no ROM, storage) still uses the text console. Once
  gameplay begins, stdout/stderr logs are detached from the bottom
  framebuffer so they cannot flicker over the map or touch interface.

The CIA metadata uses a stable title ID and requests SD card access for local
ROM and save data.

## Requirements

- devkitPro with devkitARM, libctru, Citro2D and Citro3D
- CMake with the devkitPro Nintendo 3DS toolchain
- `makerom` and `bannertool` for CIA packaging (committed in `tools/bin/` for Linux; on Windows
  `build.sh` uses devkitPro's `bannertool.exe` and the fixed `makerom.exe` from the repository's
  `tools/fetch-makerom.sh`, since devkitPro's drops the minor version, 3DSGuy/Project_CTR#169)

Run `./build_3ds.sh` from the repository root (see the README's Building section), or the
bare build:

```sh
chmod +x platform/3ds/build.sh
TMC3DS_DEBUG_TOOLS=1 platform/3ds/build.sh   # 0 for a production build
```

The CIA (and a `.3dsx` for local use) is written under `build-3ds/game/`. No ROM, extracted
asset package or save data is included.
