#!/usr/bin/env python3
"""Generate the web guide's list of places (docs/web-guide.md): every heart, chest, item on the ground and gift the
game keeps a flag for, with its room, its spot and the flag or the inventory item that says it was taken.

Nothing here needs a ROM. The decompilation's own data (data/map, src/data) is assembled with devkitARM for each
region and read back: room lists, room headers, exits, digging-cave entrances, fusion events. What the game gives
from code or from a script is in GIFTS below.

Usage:  python tools/web-guide/gen_places.py [--check ROM]
        writes platform/3ds/romfs/web/places-usa.json and places-eu.json
        --check compares the room lists with those of a ROM of either region (nothing is copied from it)

Run it again when data/map, src/data/transitions.c or include/flags.h change.
"""
import argparse
import bisect
import collections
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OUT = os.path.join(ROOT, "platform", "3ds", "romfs", "web")
BASE = 0x8000000
AREAS = 0x90
AREA_TABLES = {"USA": 0x0D50FC, "EU": 0x0D4828}  # gAreaTable in the ROM (port/port_rom.c), for --check
# gLocalFlagBanks (src/flags.c), indexed by gAreaMetadata's flag_bank.
BANKS = ["FLAG_BANK_G"] + ["FLAG_BANK_%d" % i for i in range(13)]
BANK_OF_LOCAL = 1  # LOCAL_BANK_0 is entry 1

# Item groups, the filters of the page.
HEART, GEAR, SKILL, KINSTONE, SHELL, RUPEE, DUNGEON = range(7)

# (group, item, area, room, x, y, how it is known to be taken): ("flag", bank, name) for a save flag,
# ("item", ITEM_...) for the inventory; then the only region that has it. Spots are room pixels, from the entity lists in data/map/entity_headers.s.
GIFTS = [
    (HEART, "ITEM_HEART_PIECE", "HYRULE_TOWN", 0, 856, 888, ("flag", "FLAG_BANK_G", "ANJU_HEART")),
    (HEART, "ITEM_HEART_PIECE", "HYRULE_TOWN", 0, 504, 296, ("flag", "FLAG_BANK_1", "MACHI_07_BELL")),
    # Simon's first simulation; the game sets the raw flag 0xC6 when it is won (src/roomInit.c).
    (HEART, "ITEM_HEART_PIECE", "HOUSE_INTERIORS_3", 4, 176, 64, ("flag", "FLAG_BANK_G", "0xC6")),
    (HEART, "ITEM_HEART_CONTAINER", "TOWN_MINISH_HOLES", 17, 120, 88, ("flag", "FLAG_BANK_2", "KHOUSE23_TALK1ST")),
    (HEART, "ITEM_HEART_CONTAINER", "FORTRESS_OF_WINDS", "ROOM_FORTRESS_OF_WINDS_MAZAAL", 0, 0,
     ("flag", "FLAG_BANK_7", "LV3_16_GETUTSUWA")),
    (GEAR, "ITEM_BOMBS", "MINISH_HOUSE_INTERIORS", "ROOM_MINISH_HOUSE_INTERIORS_MINISH_WOODS_BOMB", 0, 0, ("item",)),
    (GEAR, "ITEM_REMOTE_BOMBS", "MINISH_HOUSE_INTERIORS", "ROOM_MINISH_HOUSE_INTERIORS_MINISH_WOODS_BOMB", 0, 0,
     ("item",)),
    (GEAR, "ITEM_BOOMERANG", "HOUSE_INTERIORS_3", 0, 152, 120, ("item",)),
    (GEAR, "ITEM_MIRROR_SHIELD", "VEIL_FALLS_TOP", 0, 264, 136, ("item",)),
    (GEAR, "ITEM_LIGHT_ARROW", "GREGAL", 0, 160, 88, ("item",)),
    (GEAR, "ITEM_PEGASUS_BOOTS", "HOUSE_INTERIORS_3", 2, 104, 65, ("item",)),
    (GEAR, "ITEM_OCARINA", "FORTRESS_OF_WINDS_TOP", 0, 0, 0, ("item",)),
    (GEAR, "ITEM_BOTTLE1", "CAVES", 20, 104, 56, ("flag", "FLAG_BANK_G", "AKINDO_BOTTLE_SELL")),
    (GEAR, "ITEM_BOTTLE1", "HOUSE_INTERIORS_3", 0, 152, 120, ("item", "ITEM_QST_DOGFOOD")),
    (GEAR, "ITEM_GRIP_RING", "CRENEL_CAVES", 4, 120, 40, ("item",)),
    (GEAR, "ITEM_QST_CARLOV_MEDAL", "HOUSE_INTERIORS_3", 7, 120, 57, ("item",)),
    (GEAR, "ITEM_LARGE_QUIVER", "GREAT_FAIRIES", 0, 120, 72, ("flag", "FLAG_BANK_2", "IZUMI_00_FAIRY")),
    (GEAR, "ITEM_WALLET", "GREAT_FAIRIES", 1, 120, 72, ("flag", "FLAG_BANK_2", "IZUMI_01_FAIRY")),
    (GEAR, "ITEM_BOMBBAG", "GREAT_FAIRIES", 2, 120, 72, ("flag", "FLAG_BANK_2", "IZUMI_02_FAIRY")),
    (GEAR, "ITEM_WALLET", "HOUSE_INTERIORS_3", 0, 152, 120, ("flag", "FLAG_BANK_2", "SHOP00_SAIFU")),
    (GEAR, "ITEM_LARGE_QUIVER", "HOUSE_INTERIORS_3", 0, 152, 120, ("flag", "FLAG_BANK_2", "SHOP00_YAZUTSU")),
    (GEAR, "ITEM_BOMBBAG", "HOUSE_INTERIORS_3", 0, 152, 120, ("flag", "FLAG_BANK_2", "SHOP00_BOMBBAG"), "USA"),
    (GEAR, "ITEM_EARTH_ELEMENT", "DEEPWOOD_SHRINE_BOSS", 0, 136, 104, ("item",)),
    (GEAR, "ITEM_FIRE_ELEMENT", "CAVE_OF_FLAMES_BOSS", 0, 192, 144, ("item",)),
    (GEAR, "ITEM_WATER_ELEMENT", "TEMPLE_OF_DROPLETS", 14, 264, 120, ("item",)),
    (GEAR, "ITEM_WIND_ELEMENT", "PALACE_OF_WINDS", 0, 472, 200, ("item",)),
    # The masters and their dojos (gUnk_08111623 and gUnk_0811162B in src/npc/bladeBrothers.c).
    (SKILL, "ITEM_SKILL_SPIN_ATTACK", "HOUSE_INTERIORS_4", 1, 120, 40, ("item",)),
    (SKILL, "ITEM_SKILL_ROCK_BREAKER", "HOUSE_INTERIORS_4", 1, 120, 40, ("item",)),
    (SKILL, "ITEM_SKILL_DASH_ATTACK", "HOUSE_INTERIORS_4", 1, 120, 40, ("item",)),
    (SKILL, "ITEM_SKILL_DOWN_THRUST", "HOUSE_INTERIORS_4", 1, 120, 40, ("item",)),
    (SKILL, "ITEM_SKILL_ROLL_ATTACK", "DOJOS", 0, 120, 40, ("item",)),
    (SKILL, "ITEM_SKILL_FAST_SPLIT", "DOJOS", 1, 120, 40, ("item",)),
    (SKILL, "ITEM_SKILL_LONG_SPIN", "DOJOS", 2, 120, 40, ("item",)),
    (SKILL, "ITEM_SKILL_FAST_SPIN", "DOJOS", 3, 120, 40, ("item",)),
    (SKILL, "ITEM_SKILL_GREAT_SPIN", "DOJOS", 4, 120, 40, ("item",)),
    (SKILL, "ITEM_SKILL_SWORD_BEAM", "DOJOS", 5, 120, 40, ("item",)),
    (SKILL, "ITEM_SKILL_PERIL_BEAM", "DOJOS", 6, 120, 40, ("item",)),
]
# The dungeons, in the order of gDungeonLayouts (src/common.c) and then the Royal Crypt, which has no map: name of the
# layouts, areas, the global flag of its element (the one that takes the boss off the game's own map), other areas shown
# with it, and who is fought: (name in the page, area, room, flags of that area any of which says it was beaten, boss).
DUNGEONS = [
    ("DeepwoodShrine", ["DEEPWOOD_SHRINE", "DEEPWOOD_SHRINE_BOSS"], "LV1_CLEAR", [], [
        ("madderpillar", "DEEPWOOD_SHRINE", "ROOM_DEEPWOOD_SHRINE_MADDERPILLAR", ["LV1_00_00"], 0),
        ("chuchu", "DEEPWOOD_SHRINE_BOSS", 0, ["LV1_16_UTSUWA"], 1)]),
    ("CaveOfFlames", ["CAVE_OF_FLAMES", "CAVE_OF_FLAMES_BOSS"], "LV2_CLEAR", [], [
        ("spinychu", "CAVE_OF_FLAMES", "ROOM_CAVE_OF_FLAMES_SPINY_CHU", ["LV2_01_01"], 0),
        ("helmasaur", "CAVE_OF_FLAMES", "ROOM_CAVE_OF_FLAMES_HELMASAUR_FIGHT", ["LV2_07_00"], 0),
        ("gleerok", "CAVE_OF_FLAMES_BOSS", 0, ["LV2_20_UTSUWA"], 1)]),
    ("FortressOfWinds", ["FORTRESS_OF_WINDS", "FORTRESS_OF_WINDS_TOP"], "LV3_CLEAR", ["OUTER_FORTRESS_OF_WINDS"], [
        ("darknut", "FORTRESS_OF_WINDS", "ROOM_FORTRESS_OF_WINDS_DARKNUT_ROOM", ["LV3_10_00"], 0),
        ("eyegore", "FORTRESS_OF_WINDS", "ROOM_FORTRESS_OF_WINDS_DOUBLE_EYEGORE", ["LV3_00_00"], 0),
        ("mazaal", "FORTRESS_OF_WINDS", "ROOM_FORTRESS_OF_WINDS_MAZAAL", ["LV3_16_BOSSDIE", "LV3_16_GETUTSUWA"], 1)]),
    ("TempleOfDroplets", ["TEMPLE_OF_DROPLETS"], "LV4_CLEAR", [], [
        ("scissors", "TEMPLE_OF_DROPLETS", "ROOM_TEMPLE_OF_DROPLETS_SCISSORS_MINIBOSS", ["LV4_05_01"], 0),
        ("bluechu", "TEMPLE_OF_DROPLETS", "ROOM_TEMPLE_OF_DROPLETS_BLUE_CHU", ["LV4_10_BOSSDIE"], 0),
        ("madderpillars", "TEMPLE_OF_DROPLETS", "ROOM_TEMPLE_OF_DROPLETS_TWIN_MADDERPILLARS", ["LV4_2c_00"], 0),
        ("octorok", "TEMPLE_OF_DROPLETS", "ROOM_TEMPLE_OF_DROPLETS_BIG_OCTO", [], 1)]),
    ("PalaceOfWinds", ["PALACE_OF_WINDS"], "LV5_CLEAR", [], [
        ("reddarknut", "PALACE_OF_WINDS", "ROOM_PALACE_OF_WINDS_DARKNUT_MINIBOSS", ["LV5_0c_00"], 0),
        ("gyorg", "PALACE_OF_WINDS", "ROOM_PALACE_OF_WINDS_GYORG_TORNADO", ["LV5_BOSSDIE"], 1)]),
    ("DarkHyruleCastle", ["DARK_HYRULE_CASTLE"], "ENDING", [], [
        ("soldiers", "DARK_HYRULE_CASTLE", "ROOM_DARK_HYRULE_CASTLE_2F_BOSS_DOOR", ["LV6_14_00"], 0),
        ("vaati", "DARK_HYRULE_CASTLE", "ROOM_DARK_HYRULE_CASTLE_3F_TRIPLE_DARKNUT", [], 1)]),
    (None, ["ROYAL_CRYPT"], None, [], [
        ("gibdo", "ROYAL_CRYPT", 1, ["LV4_HAKA_01_00"], 0)]),
]
# The other indoor areas by what they are (the names are in the page); an area in no list is a cutscene's or unused.
INTERIORS = {
    "cave": ["LAKE_WOODS_CAVE", "MELARIS_MINE", "CRENEL_CAVES", "CASTOR_CAVES", "CASTOR_DARKNUT", "GORON_CAVE", "CAVES",
             "VEIL_FALLS_CAVES"],
    "dig": ["HYRULE_DIG_CAVES", "DIG_CAVES", "CRENEL_DIG_CAVE", "VEIL_FALLS_DIG_CAVE", "CASTOR_WILDS_DIG_CAVE",
            "HYLIA_DIG_CAVES"],
    "minish": ["MINISH_CRACKS", "TOWN_MINISH_HOLES", "CASTLE_GARDEN_MINISH_HOLES", "MINISH_CAVES",
               "HYRULE_TOWN_MINISH_CAVES", "37"],
    "village": ["MINISH_VILLAGE"],
    "path": ["MINISH_PATHS", "CRENEL_MINISH_PATHS"],
    "house": ["HOUSE_INTERIORS_1", "HOUSE_INTERIORS_2", "HOUSE_INTERIORS_3", "HOUSE_INTERIORS_4"],
    "minishhouse": ["MINISH_HOUSE_INTERIORS"],
    "tree": ["TREE_INTERIORS"], "dojo": ["DOJOS"], "fairy": ["GREAT_FAIRIES"], "beanstalk": ["BEANSTALKS"],
    "statue": ["ARMOS_INTERIORS"], "attic": ["MINISH_RAFTERS"], "tower": ["WIND_TRIBE_TOWER"],
    "grave": ["ROYAL_VALLEY_GRAVES"], "sewer": ["HYRULE_TOWN_UNDERGROUND"], "fountain": ["GARDEN_FOUNTAINS"],
    "castle": ["HYRULE_CASTLE", "HYRULE_CASTLE_CELLAR"],
}
BUTTERFLIES = ["ITEM_ARROW_BUTTERFLY", "ITEM_DIG_BUTTERFLY", "ITEM_SWIM_BUTTERFLY"]  # world event type 3, by index
GROUPS = {
    HEART: ["ITEM_HEART_PIECE", "ITEM_HEART_CONTAINER"],
    KINSTONE: ["ITEM_KINSTONE"],
    SHELL: ["ITEM_SHELLS", "ITEM_SHELLS30"],
    RUPEE: ["ITEM_RUPEE%d" % n for n in (1, 5, 20, 50, 100, 200)],
    DUNGEON: ["ITEM_DUNGEON_MAP", "ITEM_COMPASS", "ITEM_BIG_KEY", "ITEM_SMALL_KEY"],
}


def tools():
    where = [os.path.join(os.environ.get("DEVKITARM", ""), "bin"), "C:/devkitpro/devkitARM/bin",
             "/opt/devkitpro/devkitARM/bin"]
    for d in where:
        gcc = shutil.which("arm-none-eabi-gcc", path=d)
        if gcc:
            return os.path.join(os.path.dirname(gcc), "arm-none-eabi-")
    sys.exit("devkitARM not found: set DEVKITARM")


def run(args, **kw):
    r = subprocess.run(args, cwd=ROOT, capture_output=True, text=True, **kw)
    if r.returncode:
        sys.exit("%s\n%s" % (" ".join(args), r.stderr[:2000]))
    return r.stdout


def compile_c(tool, region, source, out):
    run([tool + "gcc", "-c", "-mthumb", "-mcpu=arm7tdmi", "-ffreestanding", "-std=gnu17", "-w", "-D" + region, "-DREVISION=0",
         "-DENGLISH", "-DNON_MATCHING", "-Iinclude", "-I.", "-Iport", "-o", out, source])


class Game:
    """One region's data, linked at the address a ROM has, so pointers read like the ROM's."""

    def __init__(self, tool, region, tmp):
        self.gifts = [g[:7] for g in GIFTS if len(g) == 7 or g[7] == region]
        names = sorted({g[6][2] for g in self.gifts if g[6][0] == "flag" and not g[6][2].startswith("0x")} | set(BANKS) |
                       {g[3] for g in GIFTS if isinstance(g[3], str)} | dungeon_names())
        objects = []
        for name in ("entity_headers", "room_headers"):
            text = open(os.path.join(ROOT, "data", "map", name + ".s"), encoding="utf-8").read()
            text = re.sub(r"@.*", "", text)
            text = re.sub(r"^(\w+)::", r".global \1\n\1:", text, flags=re.M)
            # The extracted .bin lists hold enemies, scenery and the simulation's random chests: an end mark instead.
            text = re.sub(r"^\s*\.incbin.*", ".space 32,0xFF", text, flags=re.M)
            text = run([tool + "cpp", "-P", "-x", "assembler-with-cpp", "-I.", "-"], input=text)
            objects.append(os.path.join(tmp, name + region + ".o"))
            run([tool + "as", "-mcpu=arm7tdmi", "-I.", "--defsym", region + "=1", "-o", objects[-1], "-"], input=text)
        values = os.path.join(tmp, "values.c")
        with open(values, "w") as f:
            f.write('#include "global.h"\n#include "flags.h"\n#include "roomid.h"\n')
            f.writelines("const int v_%s = %s;\n" % (n, n) for n in names)
        for source in ("src/data/transitions.c", "src/data/areaMetadata.c", "src/gameData.c",
                       "src/manager/diggingCaveEntranceManager.c", values):
            objects.append(os.path.join(tmp, os.path.basename(source) + region + ".o"))
            compile_c(tool, region, source, objects[-1])
        script = os.path.join(tmp, "l.ld")
        with open(script, "w") as f:
            f.write("SECTIONS { . = 0x8000000; .d : { *(.rodata .rodata.* .data .data.* .text .text.* .bss COMMON) } "
                    "/DISCARD/ : { *(.ARM* .comment) } }")
        elf = os.path.join(tmp, region + ".elf")
        run([tool + "ld", "--unresolved-symbols=ignore-all", "-e", "0", "-T", script, "-o", elf] + objects)
        run([tool + "objcopy", "-O", "binary", elf, elf + ".bin"])
        self.data = open(elf + ".bin", "rb").read()
        self.symbols = {}
        for line in run([tool + "nm", elf]).splitlines():
            p = line.split()
            if len(p) == 3 and p[2][0] != "$" and int(p[0], 16) >= BASE:
                self.symbols[p[2]] = int(p[0], 16) - BASE
        self.starts = sorted(set(self.symbols.values()))
        self.values = {n: self.u32(self.symbols["v_" + n]) for n in names}

    def u16(self, o):
        return struct.unpack_from("<H", self.data, o)[0]

    def u32(self, o):
        return struct.unpack_from("<I", self.data, o)[0]

    def ptr(self, o):
        v = self.u32(o) - BASE
        return v if 0 <= v < len(self.data) else None

    def end(self, o):
        i = bisect.bisect_right(self.starts, o)
        return self.starts[i] if i < len(self.starts) else len(self.data)

    def table(self, o):
        """The pointers from o to the next symbol."""
        return [self.ptr(p) for p in range(o, self.end(o) - 3, 4)]

    def rooms(self):
        for area, rooms in enumerate(self.table(self.symbols["gAreaTable"])[:AREAS]):
            for room, lists in enumerate(self.table(rooms)[:64] if rooms is not None else []):
                if lists is not None:
                    yield area, room, self.table(lists)

    def headers(self):
        result = {}
        for area in range(AREAS):
            h, room = self.ptr(self.symbols["gAreaRoomHeaders"] + 4 * area), 0
            while h is not None and room < 64 and self.u16(h) != 0xFFFF:
                result[area, room] = struct.unpack_from("<4H", self.data, h)
                h, room = h + 10, room + 1
        return result


def dungeon_layouts():
    """gDungeonLayouts: {dungeon: [(floor, [(area, ROOM_..., hidden, bank 0x300)])]}."""
    text = open(os.path.join(ROOT, "src", "common.c"), encoding="utf-8").read()
    result = collections.defaultdict(list)
    for name, floor, body in re.findall(r"DungeonLayout gDungeonLayouts_(\w+?)_(B?\dF?)\[\] = \{(.*?)\n\};", text, re.S):
        rows = re.findall(r"\{\s*AREA_(\w+),\s*(ROOM_\w+),\s*(\d),\s*(\d),", body)
        result[name].append((floor, [(a, r, int(kind) & 1, int(bank)) for a, r, kind, bank in rows]))
    return result


def dungeon_names():
    """The rooms and flags of DUNGEONS and gDungeonLayouts, for the compiler to resolve."""
    names = {row[1] for floors in dungeon_layouts().values() for _, rows in floors for row in rows}
    for _, _, clear, _, fights in DUNGEONS:
        names |= {clear} if clear else set()
        for _, _, room, flags, _ in fights:
            names |= set(flags) | ({room} if isinstance(room, str) else set())
    return names


def enum(path, hint):
    text = re.sub(r"/\*.*?\*/|//[^\n]*", "", open(os.path.join(ROOT, path), encoding="utf-8").read(), flags=re.S)
    for body in re.findall(r"enum\s*\w*\s*\{(.*?)\}", text, re.S):
        if hint not in body:
            continue
        result, value = {}, 0
        for word in body.split(","):
            word = re.sub(r"#.*", "", word).strip()
            if not word:
                continue
            if "=" in word:
                word, number = (w.strip() for w in word.split("="))
                value = int(number, 0)
            result[word] = value
            value += 1
        return result
    sys.exit("no enum with %s in %s" % (hint, path))


def room_items(data, lists):
    """(item, value, x, y, raw flag) of a room's chests, items on the ground and heart containers."""
    for i, q in enumerate(lists):
        if q is None or 4 <= i <= 7:  # functions
            continue
        if i == 3:
            while data[q]:
                kind, flag, item, value, pos, y = struct.unpack_from("<4B2H", data, q)
                if kind == 2:
                    yield item, value, (pos & 63) * 16 + 8, (pos >> 6) * 16 + 8, flag
                elif kind == 3:
                    yield item, value, pos, y, flag
                q += 8
            continue
        for _ in range(200):
            if q + 16 > len(data) or not 1 <= data[q] & 15 <= 9:
                break
            kind, _, ident, item, value, _, _, _, x, y, low, high = struct.unpack_from("<8B4H", data, q)
            if kind & 15 == 6 and ident == 0 and x and high & 0xC000 == 0:
                yield item, value, x, y, high
            elif kind & 15 == 6 and ident == HEART_CONTAINER_OBJECT:
                yield ITEMS["ITEM_HEART_CONTAINER"], 0, x, y, low
            q += 16


def fusion_chests():
    """gUnk_080FEAC8: the item of each fusion event's chest, a TileEntity per event."""
    text = open(os.path.join(ROOT, "port", "data_const_stubs.c"), encoding="utf-8").read()
    body = re.search(r"gUnk_080FEAC8\[\d+\][^{]*\{(.*?)\}", text, re.S)[1]
    raw = bytes(int(v, 16) for v in re.findall(r"0x[0-9A-F]+", body))
    return [struct.unpack_from("<4B", raw, i) for i in range(0, len(raw), 8)]


def on_the_map(area, rects):
    """The areas drawn on the world map: their room origins are world pixels."""
    return area in OVERWORLD and (area, 0) in rects


def entrances(game, rects):
    """World spot of the outdoor entrance that leads to each room, by the fewest doors."""
    links, back = collections.defaultdict(list), {}
    world = {}
    for area, lists in enumerate(game.table(game.symbols["gExitLists"])[:AREAS]):
        for room, q in enumerate(game.table(lists)[:64] if lists is not None else []):
            while q is not None and game.u16(q) != 0xFFFF:
                _, sx, sy, ex, ey, _, to_area, to_room = struct.unpack_from("<5H3B", game.data, q)
                links[area, room].append((to_area, to_room, sx, sy, ex, ey))
                q += 20
    # Digging caves are entered through their own table.
    for area, q in enumerate(game.table(game.symbols["diggingCaveEntrances"])[:AREAS]):
        while q is not None and game.u16(q) != 0xFFFF:
            pos, room, _, to_area, to_room, to = struct.unpack_from("<H4BH", game.data, q)
            links[area, room].append((to_area, to_room, (pos & 63) * 16 + 8, (pos >> 6) * 16 + 8, (to & 63) * 16 + 8,
                                      (to >> 6) * 16 + 8))
            q += 8

    def spot(area, room, x, y):
        r = rects[area, room]
        return [r[0] + min(x, r[2]), r[1] + min(y, r[3])]

    queue = collections.deque()
    for (area, room), exits in sorted(links.items()):
        for to_area, to_room, sx, sy, ex, ey in exits:
            if on_the_map(area, rects) and not on_the_map(to_area, rects) and (area, room) in rects:
                if (to_area, to_room) not in world:
                    world[to_area, to_room] = spot(area, room, sx, sy)
                    queue.append((to_area, to_room))
            elif on_the_map(to_area, rects) and not on_the_map(area, rects) and (to_area, to_room) in rects:
                back.setdefault((area, room), spot(to_area, to_room, ex, ey))
    # Only left on foot, entered some other way (a Minish portal): the way out counts.
    for key, at in back.items():
        if key not in world:
            world[key] = at
            queue.append(key)
    global LINKED
    LINKED = collections.defaultdict(set)
    neighbours = LINKED
    for key, exits in links.items():
        for to_area, to_room, *_ in exits:
            neighbours[key].add((to_area, to_room))
            neighbours[to_area, to_room].add(key)
    # Rooms of one area side by side are walked through without an exit.
    by_area = collections.defaultdict(list)
    for area, room in rects:
        by_area[area].append(room)
    for area, rooms in by_area.items():
        for a in rooms:
            for b in rooms:
                p, q = rects[area, a], rects[area, b]
                if a != b and p[0] <= q[0] + q[2] and q[0] <= p[0] + p[2] and p[1] <= q[1] + q[3] and q[1] <= p[1] + p[3]:
                    neighbours[area, a].add((area, b))
    while queue:
        key = queue.popleft()
        for to in sorted(neighbours[key]):
            if to not in world and not on_the_map(to[0], rects):
                world[to] = world[key]
                queue.append(to)
    found = set(world)
    # What is left of a dungeon (reached by a script or a fall) shares its entrance.
    for area, room in rects:
        if (area, room) not in world and not on_the_map(area, rects):
            same = [world[area, r] for r in by_area[area] if (area, r) in world]
            if same:
                world[area, room] = same[0]
    for area, door in SCRIPTED_DOORS.items():
        for room in by_area[area]:
            world.setdefault((area, room), door if isinstance(door, list) else world[door])
    return world, found


def pack(rooms, rects):
    """Rooms side by side keep their places, separate groups go in rows: [(area, room, x, y)]."""
    def touch(p, q, gap=0):
        return p[0] <= q[0] + q[2] - gap and q[0] <= p[0] + p[2] - gap and p[1] <= q[1] + q[3] - gap and q[1] <= p[1] + p[3] - gap

    groups = []
    for key in rooms:
        near = [g for g in groups if any(touch(rects[key], rects[k]) for k in g) and
                not any(touch(rects[key], rects[k], 1) for k in g)]
        # Joining two groups must not lay one over the other.
        whole = [k for g in near for k in g]
        if any(touch(rects[a], rects[b], 1) for i, a in enumerate(whole) for b in whole[:i]):
            near, whole = near[:1], list(near[0])
        groups = [g for g in groups if g not in near] + [whole + [key]]
    out, x, y, tall = [], 0, 0, 0
    for g in sorted(groups, key=rooms_first(rooms)):
        x0, y0 = min(rects[k][0] for k in g), min(rects[k][1] for k in g)
        w, h = max(rects[k][0] + rects[k][2] for k in g) - x0, max(rects[k][1] + rects[k][3] for k in g) - y0
        if x and x + w > 1400:
            x, y, tall = 0, y + tall + 32, 0
        out += [(*k, x + rects[k][0] - x0, y + rects[k][1] - y0) for k in g]
        x, tall = x + w + 32, max(tall, h)
    return out


def rooms_first(rooms):
    return lambda group: min(rooms.index(k) for k in group)


def insides(game, rects, world, reached, found):
    """The dungeons floor by floor and the other interiors, as the page shows them from within."""
    meta = game.symbols["gAreaMetadata"]
    banks = [game.values[b] for b in BANKS]
    wanted = collections.Counter((p[3], p[4]) for p in found)
    lists = {(area, room): v for area, room, v in game.rooms()}
    layouts = dungeon_layouts()
    bank_of = lambda area: banks[game.data[meta + 4 * area + 2]]

    def drawn(area, room, x, y, bank=None):
        """[area, room, x, y in the picture, w, h, origin x, y, flag set by the first visit]"""
        q, visit = (lists.get((area, room)) or [None] * 4 + [None])[3:4] or [None], 0
        q = q[0]
        while q is not None and game.data[q]:
            if game.data[q] == 1:
                visit = (0x300 if bank else bank_of(area)) + game.data[q + 1]
                break
            q += 8
        ox, oy, w, h = rects[area, room]
        return [area, room, x, y, w, h, ox, oy, visit]

    dungeons, taken = [], set()
    for name, areas, clear, also, fights in DUNGEONS:
        ids = [AREA_IDS["AREA_" + a] for a in areas]
        floors = []
        for floor, rows in layouts[name] if name else []:
            keys = [(AREA_IDS["AREA_" + a], game.values[r], bank) for a, r, hidden, bank in rows if not hidden or
                    wanted[AREA_IDS["AREA_" + a], game.values[r]]]
            keys = [k for k in keys if k[:2] not in UNUSED]
            at = {k: (rects[k[:2]][0], rects[k[:2]][1] % 0x800, *rects[k[:2]][2:]) for k in keys}
            for i, a in enumerate(keys):
                for b in keys[:i]:
                    p, q = at[a], at[b]
                    # Before Mazaal's room and the one beside it share 48 pixels.
                    if overlap(p, q) and p[0] + 48 < q[0] + q[2] and q[0] + 48 < p[0] + p[2]:
                        print("  rooms on top of each other:", name, floor, a, b)
            x0, y0 = min(v[0] for v in at.values()), min(v[1] for v in at.values())
            floors.append([floor, [drawn(k[0], k[1], at[k][0] - x0, at[k][1] - y0, k[2]) for k in keys]])
            taken |= {k[:2] for k in keys}
        rest = [k for k in sorted(rects) if k[0] in ids and k not in taken and k not in UNUSED and rects[k][2] and
                (wanted[k] or not name)]
        for label, keys in [("out", [k for k in sorted(rects) if k[0] in {AREA_IDS["AREA_" + a] for a in also}]),
                            ("more" if name else "all", rest)]:
            if keys:
                floors.append([label, [drawn(*k) for k in pack(keys, rects)]])
                taken |= set(keys)
        # The boss counts as beaten with the dungeon's element too: the game's own map does the same.
        bosses = [[key, AREA_IDS["AREA_" + area], game.values[room] if isinstance(room, str) else room,
                   [bank_of(AREA_IDS["AREA_" + area]) + game.values[f] for f in flags] +
                   ([game.values[clear]] if boss else []), boss] for key, area, room, flags, boss in fights]
        dungeons.append({"name": game.data[meta + 4 * ids[0] + 1], "areas": ids, "door": world[ids[0], floors[0][1][0][1]],
                         "clear": game.values[clear] if clear else 0, "floors": floors, "bosses": bosses})
    interiors = []
    for kind, areas in INTERIORS.items():
        for area in (AREA_IDS["AREA_" + a] for a in areas):
            left = [k for k in sorted(rects) if k[0] == area and k not in taken and k not in UNUSED and rects[k][2] and
                    not on_the_map_room(k, rects) and (wanted[k] or k in reached and any(LINKED[k]))]
            # Rooms the game never opens lie over the ones it uses (the beanstalks' other tops).
            left = [k for k in left if wanted[k] or not any(wanted[o] and overlap(rects[k], rects[o]) for o in left)]
            while left:
                group = [left.pop(0)]
                for key in group:  # grows while it is read
                    for to in [k for k in left if k in LINKED[key]]:
                        left.remove(to)
                        group.append(to)
                door = next((world[k] for k in group if k in world), None)
                if door:
                    interiors.append([kind, area, *door, [drawn(*k) for k in pack(sorted(group), rects)]])
    return dungeons, interiors


def overlap(p, q):
    return p[0] < q[0] + q[2] and q[0] < p[0] + p[2] and p[1] < q[1] + q[3] and q[1] < p[1] + p[3]


def on_the_map_room(key, rects):
    return on_the_map(key[0], rects) and key[1] == 0


def hiding_trees(game, banks, meta):
    """[area, room, x, y, flag set once it is gone] of the trees over a Minish hole, objects the room's map lacks."""
    for area, room, lists in game.rooms():
        for i, q in enumerate(lists):
            if q is None or 3 <= i <= 7:  # chests and functions
                continue
            while q + 16 <= len(game.data) and 1 <= game.data[q] & 15 <= 9:
                kind, _, ident, _, _, _, _, _, x, y, _, flag = struct.unpack_from("<8B4H", game.data, q)
                if kind & 15 == 6 and ident == TREE_OBJECT:
                    yield [area, room, x, y, banks[game.data[meta + 4 * area + 2]] + flag]
                q += 16


def places(game):
    rects = game.headers()
    world, reached = entrances(game, rects)
    banks = [game.values[b] for b in BANKS]
    meta = game.symbols["gAreaMetadata"]
    group = {ITEMS[n]: g for g, names in GROUPS.items() for n in names}
    found, seen = [], set()

    def add(kind, item, value, area, room, x, y, flag, owned=0, fusion=0):
        key = flag if flag else (item, owned, area, room)
        if key in seen or (area, room) not in rects:
            return
        seen.add(key)
        found.append([kind, item, value, area, room, x, y, flag, owned, fusion])

    for area, room, lists in game.rooms():
        if (area, room) in UNUSED:
            continue
        for item, value, x, y, flag in room_items(game.data, lists):
            if flag and item != ITEMS["ITEM_NONE"]:
                add(group.get(item, GEAR), item, value, area, room, x, y, banks[game.data[meta + 4 * area + 2]] + flag)
    chests = fusion_chests()
    events = game.symbols["gWorldEvents"]
    for i in range((game.end(events) - events) // 20):
        kind, index, area, room, _, _, x, y, _, _, _, bank, flag = struct.unpack_from("<4B6H2BH", game.data,
                                                                                    events + 20 * i)
        if kind == 2:
            _, _, item, value = chests[i]
            add(group.get(item, GEAR), item, value, area, room, x, y, banks[bank] + flag, fusion=1)
        elif kind == 3:
            add(GEAR, ITEMS[BUTTERFLIES[index]], 0, area, room, x, y, 0, ITEMS[BUTTERFLIES[index]], 1)
    for kind, item, area, room, x, y, how in game.gifts:
        area = GREGAL if area == "GREGAL" else (AREA_IDS["AREA_" + area], room)
        area, room = area[0], area[1] if not isinstance(area[1], str) else game.values[area[1]]
        if not x:
            x, y = (v // 2 for v in rects[area, room][2:])
        flag = owned = 0
        if how[0] == "item":
            owned = ITEMS[how[1] if len(how) > 1 else item]
        else:
            flag = game.values[how[1]] + (int(how[2], 0) if how[2].startswith("0x") else game.values[how[2]])
        add(kind, ITEMS[item], 0, area, room, x, y, flag, owned)
    rooms = {}
    for p in found:
        key = "%d-%d" % (p[3], p[4])
        if key not in rooms:
            x, y, w, h = rects[p[3], p[4]]
            rooms[key] = [x, y, w, h] if on_the_map(p[3], rects) else [x, y, w, h] + world.get((p[3], p[4]), [])
    outdoors = [[a, r, *rects[a, r]] for a, r in sorted(rects) if on_the_map(a, rects) and (a, r) not in HIDDEN]
    found.sort()
    # A shell buried below the end of its room (Veil Falls, area 25) cannot be dug out.
    found = [p for p in found if (p[3], p[4]) not in rects or p[6] <= max(rects[p[3], p[4]][3], 1)]
    dungeons, interiors = insides(game, rects, world, reached, found)
    inside = {(r[0], r[1]) for d in dungeons for _, rs in d["floors"] for r in rs} | \
             {(r[0], r[1]) for i in interiors for r in i[4]} | {(a, r) for a, r, *_ in outdoors}
    lost = sorted({(p[3], p[4]) for p in found} - inside)
    if lost:
        print("  places in rooms the page shows nowhere:", lost)
    # The name the game shows on entering each area, as a number (enterRoomTextboxManager.c).
    names = [game.data[meta + 4 * area + 1] for area in range(max(a for a, _ in rects) + 1)]
    return {"names": names, "world": outdoors, "rooms": rooms, "places": found, "dungeons": dungeons,
            "interiors": interiors, "trees": list(hiding_trees(game, banks, meta))}


def check(path, tool, tmp):
    """The same reading of a ROM's own room lists must give the same chests and items."""
    rom = open(path, "rb").read()
    region = {b"BZME": "USA", b"BZMP": "EU"}[rom[0xAC:0xB0]]
    game = Game(tool, region, tmp)
    bad = total = 0
    for area, room, lists in game.rooms():
        mine = sorted(room_items(game.data, lists[:4]))
        at = struct.unpack_from("<I", rom, AREA_TABLES[region] + 4 * area)[0] - BASE
        at = struct.unpack_from("<I", rom, at + 4 * room)[0] - BASE
        theirs = [v - BASE if BASE <= v < BASE + len(rom) else None for v in struct.unpack_from("<4I", rom, at)]
        theirs = sorted(room_items(rom, theirs[:len(lists)]))
        total += len(theirs)
        if mine != theirs:
            bad += 1
            print("differs: area %d room %d\n  %s\n  %s" % (area, room, mine, theirs))
    print("%s: %d chests and items in the ROM's room lists, %d rooms differ" % (region, total, bad))
    return bad == 0


ITEMS = enum("include/item_ids.h", "ITEM_HEART_PIECE")
AREA_IDS = enum("include/area.h", "AREA_MINISH_WOODS")
OBJECTS = enum("include/object.h", "OBJECT_ON_PILLAR")
HEART_CONTAINER_OBJECT = OBJECTS["HEART_CONTAINER"]
TREE_OBJECT = OBJECTS["TREE_HIDING_PORTAL"]
OVERWORLD = {AREA_IDS["AREA_" + n] for n in ("MINISH_WOODS", "HYRULE_TOWN", "HYRULE_FIELD", "CASTOR_WILDS", "RUINS",
             "MT_CRENEL", "CASTLE_GARDEN", "CLOUD_TOPS", "ROYAL_VALLEY", "VEIL_FALLS", "LAKE_HYLIA", "VEIL_FALLS_TOP")}
GREGAL = (AREA_IDS["AREA_WIND_TRIBE_TOWER"], 1)
# Outdoor rooms drawn over another one or away from the map: the festival town, the cloud floors, the forest maze.
HIDDEN = {(AREA_IDS["AREA_HYRULE_TOWN"], 1), (AREA_IDS["AREA_CLOUD_TOPS"], 0), (AREA_IDS["AREA_CLOUD_TOPS"], 2),
          (AREA_IDS["AREA_ROYAL_VALLEY"], 1)}
# Dungeons entered by a script, not an exit (src/data/screenTransitions.c): the spot on the map, or the room whose
# entrance they share.
SCRIPTED_DOORS = {
    AREA_IDS["AREA_CAVE_OF_FLAMES_BOSS"]: (AREA_IDS["AREA_CAVE_OF_FLAMES"], 3),
    AREA_IDS["AREA_TEMPLE_OF_DROPLETS"]: [3512, 1592],
    AREA_IDS["AREA_PALACE_OF_WINDS"]: (AREA_IDS["AREA_WIND_TRIBE_TOWER_ROOF"], 0),
}
# Left in the game's data but unreachable; the second has no map in the ROM.
UNUSED = {(AREA_IDS["AREA_TREE_INTERIORS"], 31), (AREA_IDS["AREA_FORTRESS_OF_WINDS"], 5)}

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--check", metavar="ROM")
    options = parser.parse_args()
    tool = tools()
    with tempfile.TemporaryDirectory() as tmp:
        if options.check:
            sys.exit(0 if check(options.check, tool, tmp) else 1)
        for region in ("USA", "EU"):
            result = places(Game(tool, region, tmp))
            path = os.path.join(OUT, "places-%s.json" % region.lower())
            with open(path, "w", newline="\n") as f:
                f.write("{" + ",\n".join('"%s":%s' % (k, json.dumps(v, separators=(",", ":")).replace("],[", "],\n["))
                                         for k, v in result.items()) + "}\n")
            count = collections.Counter(p[0] for p in result["places"])
            hearts = collections.Counter(p[1] for p in result["places"] if p[0] == HEART)
            lost = [k for k, v in result["rooms"].items() if len(v) == 4 and int(k.split("-")[0]) not in OVERWORLD]
            print(region, dict(sorted(count.items())), "heart pieces %d, containers %d," %
                  (hearts[ITEMS["ITEM_HEART_PIECE"]], hearts[ITEMS["ITEM_HEART_CONTAINER"]]),
                  os.path.getsize(path), "bytes; no way in found for", lost)
