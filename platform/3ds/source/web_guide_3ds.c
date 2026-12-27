#include "web_guide_3ds.h"

#include "debug_log_3ds.h"
#include "net_3ds.h"
#include "platform_3ds.h"
#include "port_color_grade.h"
#include "port_second_screen_state.h"
#include "port_second_screen_worldmap.h"
#include "port_text_i18n.h"
#include "tmc3ds_build_config.h"
#include "tmc3ds_version.h"
#include "web_guide_rom_3ds.h"

#include <3ds.h>
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

bool Port_Config_GetWebGuide(void); /* port_runtime_config.h: its integer types clash with libctru's */

enum {
    WG_CLIENTS = 6,          /* a page takes one; its other requests come and go, two at a time */
    WG_REQUEST_MAX = 1024,   /* only the first line is used; a longer request is refused */
    WG_OUT_SIZE = 4096,      /* what one client has waiting to be sent */
    WG_IDLE_NAP_MS = 200,    /* nobody connected */
    WG_OPEN_NAP_MS = 50,     /* pages open, nothing to send */
    WG_BUSY_NAP_MS = 10,     /* a file or the map on its way: at most 4 KB per nap */
    WG_POSITION_MS = 250,    /* the shortest time between two positions */
    WG_STATE_MS = 1000,      /* and between two inventories */
    WG_PING_MS = 15000,      /* a comment line, to notice a page that went away */
    WG_REQUEST_TIMEOUT_MS = 5000,
    WG_STALL_TIMEOUT_MS = 20000,
    WG_LISTEN_RETRY_MS = 2000,
    WG_STACK = 16 * 1024,
    WG_ICON_BYTES = WEB_GUIDE_ICON_SIZE * WEB_GUIDE_ICON_SIZE * 2,
    WG_PART_HEAD = 16,       /* before each piece of graphics: dest, unpacked size, stored bytes, packed */
};

typedef enum { WG_FREE, WG_READING, WG_SENDING, WG_EVENTS } WgMode;

typedef struct {
    int fd;
    WgMode mode;
    char in[WG_REQUEST_MAX];
    unsigned inUsed;
    char out[WG_OUT_SIZE];
    unsigned outUsed, outSent;
    FILE* file;              /* WG_SENDING: the page */
    const uint32_t* map;     /* WG_SENDING: the map's pixels still to convert */
    uint32_t mapLeft;
    WebGuidePart parts[WEB_GUIDE_PARTS]; /* WG_SENDING: pieces of the ROM's graphics */
    uint8_t partCount, part;
    uint32_t partSent;       /* of the current one, its head included */
    uint8_t icon, iconEnd;   /* WG_SENDING: the next item's icon */
    uint64_t since;          /* the last progress, osGetTime() */
    uint64_t positionAt, stateAt;
    bool greeted, placed, hasPosition, hasState;
    uint8_t names;           /* the next item name to send */
    char lastPosition[192];
    uint32_t lastState;      /* hash of the inventory message */
} WgClient;

/* Everything the server needs while it runs, in one allocation. */
typedef struct {
    WgClient clients[WG_CLIENTS];
    SecondScreenSnapshot snap;
    char json[3840]; /* the largest message; it must fit a client's buffer with its event line */
} WgData;

static Thread sThread;
static volatile bool sRun, sDone;
static bool sNetHeld, sStuck;
static WgData* sData;
static int sListen = -1;
static volatile uint32_t sIp;
static const char* volatile sReason = "OFF";

/* ---- JSON ---- */

typedef struct {
    char* p;
    unsigned n, cap;
    bool full;
} Json;

static void Put(Json* j, const char* fmt, ...) {
    if (j->full) return;
    va_list args;
    va_start(args, fmt);
    const int w = vsnprintf(j->p + j->n, j->cap - j->n, fmt, args);
    va_end(args);
    if (w < 0 || (unsigned)w >= j->cap - j->n) j->full = true;
    else j->n += (unsigned)w;
}

static void PutString(Json* j, const char* s) {
    Put(j, "\"");
    for (; *s; ++s) {
        const unsigned char c = (unsigned char)*s;
        if (c == '"' || c == '\\') Put(j, "\\%c", c);
        else if (c < 0x20) Put(j, " ");
        else Put(j, "%c", c);
    }
    Put(j, "\"");
}

static void PutHex(Json* j, const uint8_t* bytes, unsigned n) {
    Put(j, "\"");
    for (unsigned i = 0; i < n; ++i) Put(j, "%02x", bytes[i]);
    Put(j, "\"");
}

/* The game's Language, or 6 for a USA ROM with the Russian fan translation. */
static unsigned GuideLanguage(const SecondScreenSnapshot* s) {
    return Port_Text_GetLanguage() == PORT_TEXT_RU ? 6u : s->language;
}

/* Sent once per page: what does not change while it is open. */
static void BuildMeta(Json* j, const SecondScreenSnapshot* s) {
    Put(j, "{\"version\":\"%s\",\"rom\":\"%s\",\"lang\":%u,\"map\":[240,160]", TMC_PORT_VERSION_LABEL,
        WebGuideRom_Region(), GuideLanguage(s));
    /* COLOURS, so the browser shows the game's palettes like the top screen (port_color_grade.h; without the shadow
     * and midtone lifts): what each of a channel's 32 levels becomes, and the saturation. */
    const PortColourGrade* grade = Port_ColourGrade_Current();
    uint8_t levels[32];
    Port_ColourGrade_ChannelLut(grade, levels);
    Put(j, ",\"levels\":");
    PutHex(j, levels, sizeof(levels));
    Put(j, ",\"saturation\":%d,\"regions\":[", grade->mode == PORT_COLOUR_CUSTOM ? grade->saturation : 0);
    uint32_t seen = 0;
    bool first = true;
    for (int32_t y = 0; y < 160; y += 4) {
        for (int32_t x = 0; x < 240; x += 4) {
            int32_t r, x0, y0, x1, y1;
            if (!Port_SecondScreenWorldMap_GetRegionAt(x, y, &r, &x0, &y0, &x1, &y1)) continue;
            if (r < 0 || r >= SECOND_SCREEN_REGION_COUNT || (seen & (1u << r))) continue;
            seen |= 1u << r;
            Put(j, "%s[%ld,%ld,%ld,%ld,%ld,", first ? "" : ",", (long)r, (long)x0, (long)y0, (long)x1, (long)y1);
            PutString(j, s->regionNames[r]);
            Put(j, "]");
            first = false;
        }
    }
    Put(j, "]}");
}

static void BuildPosition(Json* j, const SecondScreenSnapshot* s) {
    if (!s->inGame) {
        Put(j, "{\"game\":0}");
        return;
    }
    int32_t mx = 0, my = 0;
    /* Outdoors Link's own coordinates; elsewhere the spot the game's pause map keeps for him. */
    const bool outdoors = Port_SecondScreenWorldMap_LocatePlayer(s->area, s->playerX, s->playerY, &mx, &my) != 0;
    if (!outdoors) Port_SecondScreenWorldMap_MapPoint(s->overworldMapX, s->overworldMapY, &mx, &my);
    Put(j, "{\"game\":1,\"area\":%u,\"room\":%u,\"x\":%ld,\"y\":%ld,\"out\":%d,\"mx\":%ld,\"my\":%ld,\"region\":%u}",
        s->area, s->room, (long)s->playerX, (long)s->playerY, outdoors ? 1 : 0, (long)mx, (long)my, s->linkRegion);
}

static void BuildState(Json* j, const SecondScreenSnapshot* s) {
    if (!s->inGame) {
        Put(j, "{\"game\":0}");
        return;
    }
    Put(j, "{\"game\":1,\"lang\":%u,\"area\":%u,\"areaName\":", GuideLanguage(s), s->area);
    PutString(j, s->areaName);
    Put(j, ",\"dungeon\":%d,\"hasMap\":%u,\"revealed\":%lu", (s->areaFlags & SECOND_SCREEN_AR_IS_DUNGEON) != 0,
        s->hasWorldMap, (unsigned long)Port_SecondScreenWorldMap_RevealedMask(s->windcrests));
    Put(j, ",\"health\":%u,\"maxHealth\":%u,\"pieces\":%u,\"rupees\":%u,\"rupeesMax\":%u", s->health, s->maxHealth,
        s->heartPieces, s->rupees, s->walletMax);
    Put(j, ",\"bombs\":[%u,%u],\"arrows\":[%u,%u],\"shells\":%u,\"fused\":%u,\"figurines\":%u", s->bombCount,
        s->bombMax, s->arrowCount, s->arrowMax, s->shells, s->kinstoneFused, s->figurineCount);
    Put(j, ",\"equipped\":[%u,%u],\"bottles\":[%u,%u,%u,%u]", s->equippedA, s->equippedB, s->bottleContents[0],
        s->bottleContents[1], s->bottleContents[2], s->bottleContents[3]);
    Put(j, ",\"inventory\":");
    PutHex(j, s->inventory, sizeof(s->inventory));
    Put(j, ",\"flags\":"); /* the save's flags: which chests and items are already taken */
    PutHex(j, s->saveFlags, sizeof(s->saveFlags));
    /* Which of /marks show: the story's, the crests seen, the fusions made and those with nothing left to get. */
    Put(j, ",\"hints\":%u,\"crests\":%lu,\"fusions\":", s->mapHints, (unsigned long)(s->windcrests >> 24));
    PutHex(j, s->fusedKinstones, sizeof(s->fusedKinstones));
    Put(j, ",\"fusionsDone\":");
    PutHex(j, s->fusionUnmarked, sizeof(s->fusionUnmarked));
    /* The rooms of this area Link has been in: number and rectangle, in area pixels. */
    Put(j, ",\"rooms\":[");
    bool first = true;
    for (unsigned i = 0; i < SECOND_SCREEN_MAX_ROOMS; ++i) {
        const SecondScreenRoom* r = &s->rooms[i];
        if (!((s->visitedMask >> i) & 1u) || r->w == 0 || r->h == 0) continue;
        Put(j, "%s[%u,%u,%u,%u,%u]", first ? "" : ",", i, r->x, r->y, r->w, r->h);
        first = false;
    }
    Put(j, "]}");
}

/* The items' names, WG_NAMES at a time so a message fits its buffer in any alphabet. */
enum { WG_NAMES = 16 };
static bool BuildNames(Json* j, unsigned from) {
    char name[SECOND_SCREEN_ITEM_NAME_LEN];
    Put(j, "{\"from\":%u,\"names\":[", from);
    for (unsigned i = from; i < from + WG_NAMES && i < SECOND_SCREEN_ITEM_NAMES; ++i) {
        if (!Port_SecondScreenState_ItemName(i, name)) return false;
        if (i != from) Put(j, ",");
        PutString(j, name);
    }
    Put(j, "]}");
    return !j->full;
}

/* The names the game shows on entering a place, by the location number of the lists of places. */
static bool BuildPlaceNames(Json* j) {
    char name[SECOND_SCREEN_ITEM_NAME_LEN];
    Put(j, "{\"names\":[");
    for (unsigned i = 0; i < SECOND_SCREEN_PLACE_NAMES; ++i) {
        if (!Port_SecondScreenState_PlaceName(i, name)) return false;
        if (i) Put(j, ",");
        PutString(j, name);
    }
    Put(j, "]}");
    return !j->full;
}

static uint32_t Hash(const char* p, unsigned n) {
    uint32_t h = 2166136261u;
    while (n--) h = (h ^ (uint8_t)*p++) * 16777619u;
    return h;
}

/* ---- clients ---- */

static void CloseClient(WgClient* c) {
    if (c->file) fclose(c->file);
    if (c->fd >= 0) {
        shutdown(c->fd, SHUT_RDWR);
        close(c->fd);
    }
    memset(c, 0, sizeof(*c));
    c->fd = -1;
}

/* What still fits in the client's buffer, once what was sent is dropped. */
static unsigned Room(WgClient* c) {
    if (c->outSent) {
        memmove(c->out, c->out + c->outSent, c->outUsed - c->outSent);
        c->outUsed -= c->outSent;
        c->outSent = 0;
    }
    return WG_OUT_SIZE - c->outUsed;
}

static bool Queue(WgClient* c, const char* p, unsigned n) {
    if (Room(c) < n) return false;
    memcpy(c->out + c->outUsed, p, n);
    c->outUsed += n;
    return true;
}

static bool QueueEvent(WgClient* c, const char* name, const char* json, unsigned n) {
    char head[40];
    const unsigned h = (unsigned)snprintf(head, sizeof(head), "event: %s\ndata: ", name);
    if (Room(c) < h + n + 2) return false;
    Queue(c, head, h);
    Queue(c, json, n);
    Queue(c, "\n\n", 2);
    return true;
}

/* One non-blocking send. False when the connection is gone. */
static bool Flush(WgClient* c, uint64_t now) {
    if (c->outSent >= c->outUsed) return true;
    const ssize_t w = send(c->fd, c->out + c->outSent, c->outUsed - c->outSent, 0);
    if (w > 0) {
        c->outSent += (unsigned)w;
        c->since = now;
        return true;
    }
    if (w < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) return now - c->since < WG_STALL_TIMEOUT_MS;
    return false;
}

static void AnswerCached(WgClient* c, const char* status, const char* type, const char* cache, long length,
                         const char* body) {
    char head[256];
    int n = snprintf(head, sizeof(head),
                     "HTTP/1.1 %s\r\nContent-Type: %s\r\nCache-Control: %s\r\n"
                     "X-Content-Type-Options: nosniff\r\nConnection: close\r\n",
                     status, type, cache);
    if (length >= 0) n += snprintf(head + n, sizeof(head) - (unsigned)n, "Content-Length: %ld\r\n", length);
    n += snprintf(head + n, sizeof(head) - (unsigned)n, "\r\n");
    c->outUsed = c->outSent = 0;
    Queue(c, head, (unsigned)n);
    if (body) Queue(c, body, (unsigned)strlen(body));
    c->mode = WG_SENDING;
}

static void Answer(WgClient* c, const char* status, const char* type, long length, const char* body) {
    AnswerCached(c, status, type, "no-store", length, body);
}

static void AnswerText(WgClient* c, const char* status, const char* text) {
    Answer(c, status, "text/plain; charset=utf-8", (long)strlen(text), text);
}

static void AnswerFile(WgClient* c, const char* name, const char* type) {
    char path[48];
    snprintf(path, sizeof(path), "romfs:/web/%s", name);
    c->file = fopen(path, "rb");
    if (!c->file) {
        AnswerText(c, "500 Internal Server Error", "The file is missing.\n");
        return;
    }
    fseek(c->file, 0, SEEK_END);
    const long size = ftell(c->file);
    fseek(c->file, 0, SEEK_SET);
    Answer(c, "200 OK", type, size, NULL);
}

/* What comes from the ROM never changes: the page asks with the build and the ROM in the address (?v=), so the
 * browser may keep the answer. */
static const char kKeep[] = "private, max-age=2592000, immutable";

/* /gfx/room/<area>/<room>, /gfx/tiles/<area>/<tile set>, /gfx/meta/<area>, /gfx/zones/<area>, /gfx/common, /gfx/tree.
 * False: no such graphics. */
static bool AnswerGraphics(WgClient* c, const char* path) {
    unsigned area = 0, index = 0;
    WebGuideGfx what;
    if (sscanf(path, "/gfx/room/%u/%u", &area, &index) == 2) what = WEB_GUIDE_ROOM_MAP;
    else if (sscanf(path, "/gfx/tiles/%u/%u", &area, &index) == 2) what = WEB_GUIDE_TILE_SET;
    else if (sscanf(path, "/gfx/meta/%u", &area) == 1) what = WEB_GUIDE_METATILES;
    else if (sscanf(path, "/gfx/zones/%u", &area) == 1) what = WEB_GUIDE_ZONES;
    else if (!strcmp(path, "/gfx/common")) what = WEB_GUIDE_COMMON;
    else if (!strcmp(path, "/gfx/tree")) what = WEB_GUIDE_TREE;
    else return false;
    const unsigned count = WebGuideRom_Parts(what, area, index, c->parts);
    if (count == 0) return false;
    long bytes = 0;
    for (unsigned i = 0; i < count; ++i) bytes += (long)(WG_PART_HEAD + c->parts[i].stored);
    AnswerCached(c, "200 OK", "application/octet-stream", kKeep, bytes, NULL);
    c->partCount = (uint8_t)count;
    c->part = 0;
    c->partSent = 0;
    return true;
}

/* /marks: [kind, index, icon, x, y] of each. */
static void AnswerMarks(WgClient* c) {
    static WebGuideMark marks[WEB_GUIDE_MARKS_MAX];
    static char text[WG_OUT_SIZE - 512]; /* it goes out in one piece, after the head */
    Json j = { text, 0, sizeof(text), false };
    const unsigned count = WebGuideRom_Marks(marks);
    Put(&j, "[");
    for (unsigned i = 0; i < count; ++i) {
        const WebGuideMark* m = &marks[i];
        Put(&j, "%s[%u,%u,%u,%u,%u]", i ? "," : "", m->kind, m->index,
            m->sprite ? WEB_GUIDE_MARKS + m->sprite - WEB_GUIDE_MARK_FIRST : 0u, m->x, m->y);
    }
    Put(&j, "]");
    if (count == 0 || j.full) AnswerText(c, "500 Internal Server Error", "No marks.\n");
    else AnswerCached(c, "200 OK", "application/json", kKeep, (long)j.n, text);
}

static void Route(WgClient* c) {
    char path[64];
    if (strncmp(c->in, "GET ", 4) != 0) {
        AnswerText(c, "405 Method Not Allowed", "Read only.\n");
        return;
    }
    const unsigned n = (unsigned)strcspn(c->in + 4, " ?\r\n");
    snprintf(path, sizeof(path), "%.*s", n < sizeof(path) ? (int)n : (int)sizeof(path) - 1, c->in + 4);
    if (!strcmp(path, "/")) {
        AnswerFile(c, "index.html", "text/html; charset=utf-8");
    } else if (!strcmp(path, "/places")) {
        char name[24];
        snprintf(name, sizeof(name), "places-%s.json", WebGuideRom_Region());
        AnswerFile(c, name, "application/json");
    } else if (!strcmp(path, "/marks")) {
        AnswerMarks(c);
    } else if (!strcmp(path, "/icons")) {
        AnswerCached(c, "200 OK", "application/octet-stream", kKeep, (long)WEB_GUIDE_ICONS * WG_ICON_BYTES, NULL);
        c->icon = 0;
        c->iconEnd = WEB_GUIDE_ICONS;
    } else if (!strncmp(path, "/gfx/", 5) && AnswerGraphics(c, path)) {
    } else if (!strcmp(path, "/map")) {
        /* 240x160 RGB565, little endian. Only the picture the bottom screen's painter already made:
         * building it here would race with that thread. */
        int32_t w = 0, h = 0;
        const uint32_t* image = Port_SecondScreenWorldMap_PeekImage(&w, &h);
        if (!image) {
            AnswerText(c, "503 Service Unavailable", "The map is not ready yet.\n");
            return;
        }
        Answer(c, "200 OK", "application/octet-stream", (long)(w * h * 2), NULL);
        c->map = image;
        c->mapLeft = (uint32_t)(w * h);
    } else if (!strcmp(path, "/events")) {
        Answer(c, "200 OK", "text/event-stream", -1, "retry: 2000\n\n");
        c->mode = WG_EVENTS;
    } else {
        AnswerText(c, "404 Not Found", "Not found.\n");
    }
}

/* As much of the graphics as fits: each piece's head, then its bytes straight from the ROM. */
static void RefillParts(WgClient* c) {
    while (c->part < c->partCount && c->outUsed < WG_OUT_SIZE) {
        const WebGuidePart* part = &c->parts[c->part];
        const uint32_t head[WG_PART_HEAD / 4] = { part->dest, part->size, part->stored, part->packed };
        const bool inHead = c->partSent < WG_PART_HEAD;
        const uint8_t* from = inHead ? (const uint8_t*)head + c->partSent : part->data + (c->partSent - WG_PART_HEAD);
        uint32_t n = (inHead ? WG_PART_HEAD : WG_PART_HEAD + part->stored) - c->partSent;
        if (n > WG_OUT_SIZE - c->outUsed) n = WG_OUT_SIZE - c->outUsed;
        memcpy(c->out + c->outUsed, from, n);
        c->outUsed += n;
        c->partSent += n;
        if (c->partSent == WG_PART_HEAD + part->stored) {
            c->part++;
            c->partSent = 0;
        }
    }
}

/* Tops up a response's buffer from its source. True while there is more. */
static bool Refill(WgClient* c) {
    const unsigned room = Room(c);
    if (c->file) {
        const size_t r = fread(c->out + c->outUsed, 1, room, c->file);
        c->outUsed += (unsigned)r;
        if (r < room) {
            fclose(c->file);
            c->file = NULL;
        }
    } else if (c->map) {
        uint32_t n = room / 2;
        if (n > c->mapLeft) n = c->mapLeft;
        for (uint32_t i = 0; i < n; ++i) {
            const uint32_t p = *c->map++; /* RGBA8888, red in the low byte */
            const unsigned v = ((p & 0xF8u) << 8) | ((p >> 5) & 0x7E0u) | ((p >> 19) & 0x1Fu);
            c->out[c->outUsed++] = (char)v;
            c->out[c->outUsed++] = (char)(v >> 8);
        }
        c->mapLeft -= n;
        if (c->mapLeft == 0) c->map = NULL;
    } else if (c->part < c->partCount) {
        RefillParts(c);
    } else {
        for (; c->icon < c->iconEnd && WG_OUT_SIZE - c->outUsed >= WG_ICON_BYTES; c->outUsed += WG_ICON_BYTES) {
            uint16_t icon[WEB_GUIDE_ICON_SIZE * WEB_GUIDE_ICON_SIZE];
            WebGuideRom_Icon(c->icon++, icon);
            memcpy(c->out + c->outUsed, icon, WG_ICON_BYTES);
        }
    }
    return c->outSent < c->outUsed || c->file || c->map || c->part < c->partCount || c->icon < c->iconEnd;
}

static void Events(WgClient* c, uint64_t now) {
    WgData* d = sData;
    if (!c->greeted) {
        Json j = { d->json, 0, sizeof(d->json), false };
        BuildMeta(&j, &d->snap);
        if (!j.full && d->snap.regionNames[0][0]) c->greeted = QueueEvent(c, "meta", j.p, j.n);
    }
    /* The names can wait for a game (their language is the save's), and for the buffer to empty. */
    if (c->names < SECOND_SCREEN_ITEM_NAMES && c->outSent >= c->outUsed) {
        Json j = { d->json, 0, sizeof(d->json), false };
        if (BuildNames(&j, c->names) && QueueEvent(c, "names", j.p, j.n)) c->names += WG_NAMES;
    } else if (!c->placed && c->outSent >= c->outUsed) {
        Json j = { d->json, 0, sizeof(d->json), false };
        if (BuildPlaceNames(&j)) c->placed = QueueEvent(c, "places", j.p, j.n);
    }
    if (!c->hasState || now - c->stateAt >= WG_STATE_MS) {
        Json j = { d->json, 0, sizeof(d->json), false };
        BuildState(&j, &d->snap);
        const uint32_t h = Hash(j.p, j.n);
        if (!j.full && (!c->hasState || h != c->lastState) && QueueEvent(c, "state", j.p, j.n)) {
            c->hasState = true;
            c->lastState = h;
        }
        c->stateAt = now;
    }
    if (!c->hasPosition || now - c->positionAt >= WG_POSITION_MS) {
        char text[sizeof(c->lastPosition)];
        Json j = { text, 0, sizeof(text), false };
        BuildPosition(&j, &d->snap);
        if (!j.full && (!c->hasPosition || strcmp(text, c->lastPosition) != 0) &&
            QueueEvent(c, "position", j.p, j.n)) {
            c->hasPosition = true;
            strcpy(c->lastPosition, text);
        }
        c->positionAt = now;
    }
    if (c->outSent >= c->outUsed && now - c->since >= WG_PING_MS) Queue(c, ":\n\n", 3);
}

/* One step of one client. True when it has data on its way (the thread naps less). */
static bool Serve(WgClient* c, uint64_t now) {
    struct pollfd p = { .fd = c->fd, .events = POLLIN, .revents = 0 };
    if (poll(&p, 1, 0) < 0 || (p.revents & (POLLHUP | POLLERR | POLLNVAL))) {
        CloseClient(c);
        return false;
    }
    if (p.revents & POLLIN) {
        char drop[128];
        const bool reading = c->mode == WG_READING;
        char* to = reading ? c->in + c->inUsed : drop;
        const ssize_t r = recv(c->fd, to, reading ? sizeof(c->in) - 1 - c->inUsed : sizeof(drop), 0);
        if (r == 0 || (r < 0 && errno != EAGAIN && errno != EWOULDBLOCK)) {
            CloseClient(c);
            return false;
        }
        if (reading && r > 0) {
            c->inUsed += (unsigned)r;
            c->in[c->inUsed] = 0;
            if (strstr(c->in, "\r\n\r\n")) Route(c);
            else if (c->inUsed >= sizeof(c->in) - 1) AnswerText(c, "431 Request Header Fields Too Large", "");
        }
    }
    if (c->mode == WG_READING) {
        if (now - c->since > WG_REQUEST_TIMEOUT_MS) CloseClient(c);
        return false;
    }
    if (c->mode == WG_EVENTS) Events(c, now);
    const bool more = c->mode == WG_SENDING ? Refill(c) : c->outSent < c->outUsed;
    if (!Flush(c, now) || (c->mode == WG_SENDING && !more)) {
        CloseClient(c);
        return false;
    }
    return more;
}

/* ---- the server ---- */

static void CloseListener(void) {
    if (sListen >= 0) close(sListen);
    sListen = -1;
}

static bool OpenListener(void) {
    sIp = 0;
    if (!Net3DS_WifiConnected()) {
        sReason = "NO WI-FI";
        return false;
    }
    sListen = socket(AF_INET, SOCK_STREAM, IPPROTO_IP);
    if (sListen >= 0) {
        int yes = 1;
        setsockopt(sListen, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
        struct sockaddr_in a = { 0 };
        a.sin_family = AF_INET;
        a.sin_port = htons(WEB_GUIDE_PORT);
        a.sin_addr.s_addr = INADDR_ANY;
        if (bind(sListen, (struct sockaddr*)&a, sizeof(a)) == 0 && listen(sListen, WG_CLIENTS) == 0 &&
            fcntl(sListen, F_SETFL, fcntl(sListen, F_GETFL, 0) | O_NONBLOCK) == 0) {
            sIp = (uint32_t)gethostid();
            return true;
        }
        CloseListener();
    }
    sReason = "PORT BUSY";
    return false;
}

/* False when the listening socket no longer works (Wi-Fi lost, the console slept). */
static bool Accept(uint64_t now) {
    struct pollfd p = { .fd = sListen, .events = POLLIN, .revents = 0 };
    if (poll(&p, 1, 0) < 0 || (p.revents & (POLLERR | POLLHUP | POLLNVAL))) return false;
    if (!(p.revents & POLLIN)) return true;
    struct sockaddr_in peer;
    socklen_t len = sizeof(peer);
    const int fd = accept(sListen, (struct sockaddr*)&peer, &len);
    if (fd < 0) return errno == EAGAIN || errno == EWOULDBLOCK;
    for (int i = 0; i < WG_CLIENTS; ++i) {
        WgClient* c = &sData->clients[i];
        if (c->mode != WG_FREE) continue;
        if (fcntl(fd, F_SETFL, fcntl(fd, F_GETFL, 0) | O_NONBLOCK) != 0) break;
        const int sendBuffer = 32 * 1024; /* the system's own is small: each 4 KB waited for the browser's answer */
        setsockopt(fd, SOL_SOCKET, SO_SNDBUF, &sendBuffer, sizeof(sendBuffer));
        c->fd = fd;
        c->mode = WG_READING;
        c->since = now;
        return true;
    }
    close(fd); /* full: the browser tries again */
    return true;
}

static void WebGuideMain(void* argument) {
    (void)argument;
    uint64_t checkedAt = 0;
    while (sRun) {
        const uint64_t now = osGetTime();
        if (now - checkedAt >= WG_LISTEN_RETRY_MS) {
            /* After a sleep or a change of network the old socket answers nobody. */
            checkedAt = now;
            if (sListen >= 0 && (!Net3DS_WifiConnected() || (uint32_t)gethostid() != sIp)) {
                for (int i = 0; i < WG_CLIENTS; ++i) CloseClient(&sData->clients[i]);
                CloseListener();
            }
            if (sListen < 0) OpenListener();
        }
        int nap = WG_IDLE_NAP_MS;
        if (sListen >= 0 && !Accept(now)) {
            CloseListener();
            sIp = 0;
        }
        bool open = false, busy = false, events = false;
        for (int i = 0; i < WG_CLIENTS; ++i) events |= sData->clients[i].mode == WG_EVENTS;
        if (events) Port_SecondScreenState_Read(&sData->snap);
        for (int i = 0; i < WG_CLIENTS; ++i) {
            WgClient* c = &sData->clients[i];
            if (c->mode == WG_FREE) continue;
            if (c->mode == WG_READING) Port_SecondScreenState_Read(&sData->snap); /* it may become a page now */
            open = true;
            busy |= Serve(c, now);
        }
        if (open) nap = busy ? WG_BUSY_NAP_MS : WG_OPEN_NAP_MS;
        svcSleepThread((s64)nap * 1000000);
    }
    for (int i = 0; i < WG_CLIENTS; ++i) CloseClient(&sData->clients[i]);
    CloseListener();
    sIp = 0;
    sDone = true;
}

static bool Start(void) {
    if (!Net3DS_Acquire()) {
        sReason = "NO NETWORK";
        return false;
    }
    sNetHeld = true;
    sData = calloc(1, sizeof(*sData));
    if (sData) {
        for (int i = 0; i < WG_CLIENTS; ++i) sData->clients[i].fd = -1;
        s32 priority = 0x30;
        svcGetThreadPriority(&priority, CUR_THREAD_HANDLE);
        priority = priority + 5 <= 0x3F ? priority + 5 : 0x3F; /* below the FTP server's too */
        sReason = "STARTING";
        sDone = false;
        sRun = true;
        sThread = threadCreate(WebGuideMain, NULL, WG_STACK, priority, Platform3DS_CanUseCore1() ? 1 : 0, false);
    }
    if (!sThread) {
        sRun = false;
        free(sData);
        sData = NULL;
        Net3DS_Release();
        sNetHeld = false;
        sReason = "NO MEMORY";
        return false;
    }
    DebugLog_Printf("web guide: on");
    return true;
}

/* Frees a thread that has ended. */
static void Reap(void) {
    threadJoin(sThread, U64_MAX);
    threadFree(sThread);
    sThread = NULL;
    free(sData);
    sData = NULL;
    if (sNetHeld) Net3DS_Release();
    sNetHeld = false;
    sReason = "OFF";
    DebugLog_Printf("web guide: off");
}

void WebGuide_Tick(void) {
    static unsigned retry = 120;
    if (sStuck) return;
    const bool want = Port_Config_GetWebGuide();
    if (sThread) {
        if (!want) sRun = false;
        if (sDone) Reap();
        retry = 120;
    } else if (!want) {
        sReason = "OFF";
        retry = 120;
    } else if (++retry >= 120) {
        retry = 0;
        Start();
    }
}

void WebGuide_Shutdown(void) {
    if (!sThread) return;
    sRun = false;
    for (int i = 0; i < 50 && !sDone; ++i) svcSleepThread(20000000);
    /* A thread that does not end is left alone: freeing the network under it froze the game once
     * (ftp_server_3ds.c). */
    if (sDone) Reap();
    else sStuck = true;
}

bool WebGuide_Address(char* out, unsigned cap) {
    const uint32_t ip = sIp;
    if (!ip) {
        snprintf(out, cap, "%s", sReason);
        return false;
    }
    snprintf(out, cap, "%lu.%lu.%lu.%lu:%d", (unsigned long)(ip & 0xFF), (unsigned long)((ip >> 8) & 0xFF),
             (unsigned long)((ip >> 16) & 0xFF), (unsigned long)(ip >> 24), WEB_GUIDE_PORT);
    return true;
}
