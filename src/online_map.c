/* Checks a downloaded map before the game sees it: the loader of the MapMaker trusts every count and index in the file.
   Plain C without the game's headers, so that it is tested on a PC as well. The rules are explained in maps/validate.js. */
#include "online_map.h"

typedef unsigned char U8;
typedef struct Rule { int tag, order, size, most; } Rule;

static const Rule online_rules[13] = {
    { 0xC77668, 0, 988, 1 },  { 0xC77672, 1, 256, 1 },  { 0xC77673, 2, 0, 1 },     { 0xC77674, 3, 0, 1 },   { 0xC77675, 4, 0, 1 },
    { 0xC77669, 5, 0, 1 },    { 0xC7766B, 6, 32, 50 },  { 0xC7766C, 7, 0, 50 },    { 0xC7766D, 8, 192, 130 },
    { 0xC7766E, 9, 544, 30 }, { 0xC7766F, 10, 144, 100 }, { 0xC77670, 11, 8, 1 },  { 0xC77671, 12, 16, 1 }
};
enum { HEADER, COLOURS, TEXTS, LIGHTS, PLACES, TILES, ENTRY, OBJECT, ACTION, OBJECTIVE, GROUP, USERS, SCORE };

/* width, depth, height, bytes in the file, and what one adds to the three limits of a map */
static const U8 online_shapes[45][7] = {
    { 2, 1, 1, 56, 2, 2, 2 }, { 1, 1, 1, 56, 1, 1, 1 }, { 2, 1, 2, 56, 2, 0, 1 }, { 2, 2, 1, 72, 4, 4, 9 },
    { 2, 3, 1, 64, 4, 4, 9 }, { 2, 2, 1, 120, 4, 0, 6 }, { 1, 1, 1, 72, 1, 1, 1 }, { 3, 3, 2, 136, 9, 9, 25 },
    { 1, 1, 1, 72, 1, 1, 1 }, { 1, 1, 1, 56, 1, 1, 1 }, { 3, 1, 1, 104, 3, 3, 5 }, { 3, 3, 2, 136, 9, 9, 0 },
    { 3, 3, 1, 136, 9, 9, 24 }, { 3, 3, 2, 168, 14, 14, 46 }, { 1, 1, 1, 64, 1, 1, 1 }, { 1, 1, 2, 56, 2, 0, 0 },
    { 3, 3, 1, 136, 9, 9, 29 }, { 1, 1, 1, 72, 1, 1, 1 }, { 3, 1, 1, 72, 3, 3, 5 }, { 3, 1, 2, 80, 7, 0, 7 },
    { 3, 3, 2, 152, 13, 12, 34 }, { 3, 3, 2, 144, 10, 8, 26 }, { 3, 3, 2, 144, 9, 7, 19 }, { 3, 3, 2, 152, 12, 12, 34 },
    { 3, 3, 2, 152, 12, 12, 40 }, { 3, 3, 2, 136, 9, 9, 21 }, { 3, 3, 2, 144, 9, 7, 19 }, { 3, 3, 2, 56, 3, 3, 5 },
    { 2, 2, 2, 72, 9, 5, 16 }, { 3, 3, 2, 144, 9, 7, 19 }, { 1, 1, 1, 40, 0, 0, 0 }, { 3, 3, 2, 152, 12, 12, 33 },
    { 3, 3, 2, 152, 13, 12, 33 }, { 3, 3, 2, 152, 14, 11, 29 }, { 2, 2, 1, 72, 4, 4, 10 }, { 1, 1, 1, 72, 1, 1, 1 },
    { 1, 1, 1, 72, 1, 1, 1 }, { 1, 1, 1, 56, 1, 1, 1 }, { 1, 1, 1, 64, 1, 1, 1 }, { 3, 3, 2, 152, 14, 11, 37 },
    { 1, 1, 1, 72, 1, 1, 1 }, { 3, 3, 2, 248, 14, 14, 46 }, { 3, 3, 2, 200, 12, 12, 40 }, { 2, 2, 1, 120, 4, 0, 6 },
    { 2, 2, 2, 72, 9, 5, 16 }
};
static const U8 online_category[80] = {
    0, 0, 0, 0, 0, 1, 1, 2, 2, 3, 14, 15, 16, 17, 18, 4, 5, 8, 8, 8, 8, 8, 8, 9, 9, 9,
    9, 9, 9, 10, 11, 12, 13, 22, 23, 19, 19, 20, 20, 21, 21, 21, 21, 35, 33, 33, 33, 33, 33, 33, 29, 29,
    29, 27, 27, 28, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 31, 25, 6, 32, 34, 34, 36, 26, 26, 26, 26, 31,
    31, 31
};
static const U8 online_most[37] = {
    32, 32, 16, 1, 1, 1, 4, 1, 32, 32, 2, 2, 2, 2, 2, 2, 2, 2, 2, 16, 16, 12, 1, 16, 50, 20,
    20, 8, 8, 8, 10, 32, 20, 66, 66, 4, 4
};

/* links between the path nodes that a shape brings. ONLINE_BELOW: a way down, nothing comes unless it is open. ONLINE_STAIRS: 1, 4 or 5 nodes */
static const U8 online_shapeLinks[45] = {
    1, 0, 1, 6, 5, 8, 0, 16, 0, 0, 2, 19, 19, 32, 0, 1, 20, 0, 2, 7, 22, 18, 13, 22, 28, 12, 13, 2, 10, 12, 0, 21,
    21, 19, 6, 0, 0, 0, 0, 26, 0, 32, 28, 8, 10
};
#define ONLINE_BELOW(type) ((type) == 6 || (type) == 13 || (type) == 16 || (type) == 17 || (type) == 24 || (type) >= 39 && (type) <= 42)
#define ONLINE_STAIRS(type) ((type) == 5 || (type) == 43)
#define ONLINE_OPEN 0x9000000
#define ONLINE_WAY(v) ((v) >= 1001 && (v) <= 1000 + nodes)      /* a path node that there is */
#define ONLINE_SPOT(v) ((v) >= 9001 && (v) <= 9000 + spots)     /* a node for items */
static unsigned int online_pairs[200 * 16];                     /* the ways between tiles, once each: node << 16 | node */

static int s32(const U8 *p) { return (int)(p[0] | p[1] << 8 | p[2] << 16 | (unsigned int)p[3] << 24); }
static int u16(const U8 *p) { return p[0] | p[1] << 8; }
static int s16(const U8 *p) { int v = u16(p); return v > 0x7FFF ? v - 0x10000 : v; }
static int s8(const U8 *p) { return *p > 0x7F ? *p - 0x100 : *p; }
static int in(int v, int lo, int hi) { return v >= lo && v <= hi; }
/* a text that ends inside its field, without control characters: the game takes 11 as the start of a size and copies its digits without a limit */
static int ends(const U8 *p, int n)
{
    for (; n; n--, p++) {
        if (!*p)
            return 1;
        if (*p < 32 && *p != '\n' || *p == 127)
            return 0;
    }
    return 0;
}
/* the value of a slider, which stops one step late: -1.02 to 1.02. By its bits, without the FPU: larger numbers and NaN have larger ones */
static int slider(const U8 *p) { return (s32(p) & 0x7FFFFFFF) <= 0x3F828F5C; }

#define NEED(good, reason) do { if (!(good)) return reason; } while (0)

const char *online_map_check(const U8 *map, int size)
{
    int first[13], count[13], bytes[13];        /* chunks of a kind lie one behind the other: where the first one starts */
    int kinds[3], cost[3], counts[37];
    const U8 *h, *p, *end;
    int at, last, i, k, n, tiles, things, cast, v, messages, texts, lights, places, nodes, spots, links, pairs, clocks, counters;

    if (size == 0x8000) {
        size = s32(map + 16 + 0x248);
        NEED(size >= 1004 && size <= 0x7FE0, "size");
        for (i = size; i < 0x8000; i++)
            NEED(!map[i], "padding");
    }
    NEED(size >= 1004 && size <= 0x7FE0, "size");
    NEED(s32(map) == 0xC77667 && s32(map + 4) == 301, "not a map");
    for (i = 0; i < 13; i++)
        first[i] = count[i] = bytes[i] = 0;
    for (at = 8, last = -1;;) {
        int tag, length;

        NEED(at + 8 <= size, "chunks");
        tag = s32(map + at);
        length = s32(map + at + 4);
        if (tag == 0xC7766A) {
            NEED(length == at && at + 8 == size, "end");
            break;
        }
        for (i = 0; i < 13 && online_rules[i].tag != tag; i++)
            ;
        NEED(i < 13, "unknown chunk");
        NEED(online_rules[i].order >= last, "chunk order");
        last = online_rules[i].order;
        NEED(length > 0 && length <= size - at - 8, "chunk size");
        NEED(!online_rules[i].size || length == online_rules[i].size, "chunk size");
        NEED(count[i] < online_rules[i].most, "too many chunks");
        if (!count[i]++) {
            first[i] = at + 8;
            bytes[i] = length;
        }
        at += 8 + length;
    }
    NEED(count[HEADER] == 1 && count[COLOURS] == 1 && count[TILES] == 1 && count[USERS] == 1 && count[SCORE] == 1, "missing chunk");

    h = map + first[HEADER];
    tiles = s32(h + 4);
    NEED(in(tiles, 1, 200), "tile count");
    NEED(in(u16(h + 0x0A), 1, 5), "tile set");
    NEED(in(s16(h + 0x0E), -1, 57), "music");
    v = s16(h + 0x10);
    NEED(v == -1 || v == 0 || in(v, 58, 67), "sky");
    NEED(h[0x12] <= 3, "weather");
    cast = s16(h + 0x14);
    NEED(in(cast, 2, 11) || cast == 17, "character set");
    NEED(h[0x16] == 10, "character count");
    for (i = 0; i < 10; i++)
        NEED(in(s16(h + 0x18 + i * 4), -1, 176), "character");
    v = s16(h + 0x40);
    NEED(in(v, 1, 9) || v == 15, "weapon set");
    NEED(h[0x42] == 6, "weapon count");
    for (i = 0; i < 6; i++)
        NEED(in(s16(h + 0x44 + i * 2), 0, 69), "weapon");
    NEED(ends(h + 0x62, 32), "name");
    NEED(ends(h + 0x82, 224) && ends(h + 0x162, 224), "text");
    NEED(h[0x242] == 0, "layout");
    NEED(in(s32(h + 0x244), 0, 0x3FFFF), "flags");
    NEED(s32(h + 0x248) == size, "size");

    for (i = 0; i < 37; i++)
        counts[i] = 0;
    cost[0] = cost[1] = cost[2] = 0;
    nodes = spots = links = pairs = 0;
    things = count[ENTRY];
    p = map + first[TILES];
    end = p + bytes[TILES];
    for (i = 0; i < tiles; i++) {
        const U8 *shape;
        int wide, deep, side, form, open, own;

        NEED(end - p >= 40, "tiles");
        NEED(in(s32(p), 0, 44), "tile type");
        form = s32(p);
        shape = online_shapes[form];
        open = s32(p + 8) & ONLINE_OPEN;
        NEED(p[7] <= 3, "tile rotation");
        wide = shape[p[7] & 1];
        deep = shape[!(p[7] & 1)];
        side = shape[0] > shape[1] ? shape[0] : shape[1];
        NEED(in(s8(p + 4), 0, 40 - wide) && in(s8(p + 5), 0, 40 - deep) && in(s8(p + 6), -2, 4 - shape[2]), "tile place");
        NEED(slider(p + 0x14) && slider(p + 0x18) && p[0x22] <= 3, "light");
        NEED(p[0x23] < 2 && s16(p + 0x24) == shape[3], "tile");
        for (k = 0; k < 3; k++)
            cost[k] += shape[4 + k];
        if (ONLINE_STAIRS(form)) {
            nodes += open == ONLINE_OPEN ? 5 : open ? 4 : 1;
            links += online_shapeLinks[form];
        } else if (open || !ONLINE_BELOW(form)) {
            nodes += shape[4];
            spots += shape[5];
            links += online_shapeLinks[form];
        }
        NEED(u16(p + 0x20) <= 32 && 40 + u16(p + 0x20) * 8 <= shape[3], "tile links");
        n = u16(p + 0x1E);
        own = 0;
        NEED(end - p >= shape[3], "tiles");
        p += shape[3];
        for (; n; n--) {
            int type, many;

            NEED(end - p >= 28, "items");
            type = s16(p + 0x0E);
            many = p[0x14];
            NEED(in(type, 0, 79), "item type");
            NEED(in(many, 1, 64) && (own += many) <= 32, "item nodes");
            NEED(p[0x15] < side && p[0x16] < side && p[0x17] < shape[2], "item place");
            NEED(u16(p + 0x10) < 8, "item direction");
            NEED(in(s16(p + 0x12), -1, count[GROUP] - 1), "item group");
            if (in(type, 50, 55)) {
                NEED(slider(p) && (type < 53 || slider(p + 4)), "item");
                NEED(in(type >= 53 ? s16(p + 8) : s32(p + 4), 0, 69), "item weapon");
            } else if (in(type, 5, 8)) {
                NEED(in(s32(p), -1, 8), "item number");
            }
            k = online_category[type];
            NEED(++counts[k] <= online_most[k], "too many of an item");
            if (type > 9)
                things++;
            NEED(end - p >= 24 + many * 4, "items");
            p += 24 + many * 4;
        }
    }
    NEED(p == end, "tiles");
    NEED(things <= 50, "too many items");
    NEED(cost[0] <= 2400 && cost[1] <= 1024 && cost[2] <= 4400, "too much map");

    /* the numbers of nodes, now that it is known how many there are: the game uses them unchecked */
    NEED(nodes <= 2400, "too much map");
    for (i = 0, p = map + first[TILES]; i < tiles; i++) {
        n = u16(p + 0x1E);
        for (p += online_shapes[s32(p)][3]; n; n--) {
            v = s32(p + 0x18);
            NEED(ONLINE_SPOT(v) || ONLINE_WAY(v) && !in(s16(p + 0x0E), 50, 55), "item node");
            p += 24 + p[0x14] * 4;
        }
    }
    for (i = 0, p = map + first[TILES]; i < tiles; i++) {
        for (k = 0; k < u16(p + 0x20); k++) {
            int a = u16(p + 40 + k * 8), b = u16(p + 42 + k * 8), j;
            unsigned int back = (unsigned int)b << 16 | a;

            NEED(ONLINE_WAY(a) && ONLINE_WAY(b), "tile link");
            for (j = 0; j < pairs && online_pairs[j] != back; j++)
                ;
            if (j < pairs)                      /* the same way from its other end */
                continue;
            NEED(pairs < tiles * 16, "too many links");
            online_pairs[pairs++] = (unsigned int)a << 16 | b;
        }
        n = u16(p + 0x1E);
        for (p += online_shapes[s32(p)][3]; n; n--)
            p += 24 + p[0x14] * 4;
    }
    NEED(links + pairs + 5 <= 4400, "too many links");          /* 5: between pairs of teleporters */

    for (i = 0, p = map + first[ENTRY]; i < count[ENTRY]; i++, p += 40)
        NEED(in(s8(p), 0, 39) && in(s8(p + 1), -2, 3) && in(s8(p + 2), 0, 39) && p[3] <= 14 && p[4] <= 2
             && in(s16(p + 8), -1, count[GROUP] - 1), "door");
    for (i = 0, p = map + first[OBJECT]; i < count[OBJECT]; i++) {
        int length = s32(p - 4), look;

        NEED(length >= 68, "character");
        NEED(ends(p, 32), "character name");
        NEED(p[0x20] < 6 && s16(p + 0x22) == i, "character");
        look = u16(p + 0x24);
        NEED(look <= 9 && (cast != 17 || s16(h + 0x18 + look * 4) >= 0), "character look");
        NEED(in(s16(p + 0x26), -1, 5), "character weapon");
        NEED(in(s16(p + 0x2A), -1, 79), "character item");
        n = u16(p + 0x2C);
        NEED(n <= 8, "character places");
        NEED(length >= 68 + n * 4 && length <= 112, "character");
        NEED(p[0x30] < 8 && in(s32(p + 0x34), 0, 7) && u16(p + 0x42) < 50, "character");
        for (k = 0; k < n; k++) {
            NEED(p[0x46 + k * 4] < tiles, "character place");
            v = u16(p + 0x44 + k * 4);
            NEED(ONLINE_WAY(v) || ONLINE_SPOT(v), "character node");
        }
        p += length + 8;
    }

    kinds[0] = kinds[1] = kinds[2] = 0;
    messages = 0;
    for (i = 0, p = map + first[ACTION]; i < count[ACTION]; i++, p += 200) {
        int kind = s32(p), type = s32(p + 4);

        NEED(in(kind, 0, 2), "action");
        NEED(in(type, 0, 15), "action type");
        NEED(++kinds[kind] <= (kind ? 50 : 30), "too many actions");
        if (kind == 2 && type == 7)
            NEED(++messages <= 45, "too many messages");
        NEED(in(s32(p + 8), 0, 25), "action verb");
        NEED(in(s16(p + 0x0E), kind && type == 2 ? 0 : -1, count[OBJECT] - 1), "action target");
        NEED(in(s16(p + 0x0C), kind && type != 2 && type != 8 ? 0 : -1, count[GROUP] - 1), "action group");
        v = s32(p + 0x10);
        NEED(!kind || type != 1 || v <= 8000 || ONLINE_SPOT(v), "action node");
        if (kind && in(type, 3, 5))             /* areas, clocks, counters: the game makes room for as many as there are groups */
            NEED(s32(map + first[GROUP] + s16(p + 0x0C) * 152 + 0x80) == type, "action group");
        v = s32(p + 0xAC);
        NEED(v == -1 || in(v, 1, 8), "action section");
        NEED(ends(p + 0x20, 64) && ends(p + 0x60, 64), "action text");
        NEED(in(s32(p + 0xA4), -1, count[OBJECTIVE] - 1), "action objective");
    }
    for (i = 0, p = map + first[OBJECTIVE]; i < count[OBJECTIVE]; i++, p += 552) {
        NEED(in(s32(p), -1, count[ACTION] - 1), "objective");
        NEED(p[4] <= 1, "objective type");
        n = s32(p + 0x50);
        NEED(in(n, 0, 10), "conditions");
        NEED(in(s32(p + 0x88), 0, 50), "results");
        for (k = 0; k < n; k++)
            NEED(in(s32(p + 0x54 + k * 4), 0, count[ACTION] - 1) && p[0x7C + k] <= 3, "condition");
        for (k = 0, n = s32(p + 0x88); k < n; k++)
            NEED(in(s32(p + 0x8C + k * 4), 0, count[ACTION] - 1), "result");
    }
    texts = lights = places = clocks = counters = 0;
    for (i = 0, p = map + first[GROUP]; i < count[GROUP]; i++, p += 152) {
        int kind = s32(p + 0x80), index = s16(p + 0x74), entries = p[0x76];

        NEED(ends(p, 32), "group name");
        NEED(in(kind, 0, 15), "group kind");
        NEED(in(s32(p + 0x84), -1, 79), "group item");
        if (s32(p + 0x88) == 1)                 /* on the screen */
            NEED((kind != 4 || ++clocks <= 8) && (kind != 5 || ++counters <= 8), "too many clocks");
        if (kind == 15)
            NEED(in(s32(p + 0x7C), 0, count[ACTION] - 1), "group action");
        if (kind == 7 || kind == 9 || kind == 14) {
            NEED(entries <= 3, "group");
            NEED(index >= 0 && !(index & 63) && index + entries * 64 <= 19200, "group text");
            texts += entries;
        } else if (kind == 10) {
            NEED(in(index, 0, 99), "group light");
            NEED(entries <= 1, "group");
            lights += entries;
            n = s32(p + 0x70);
            NEED(in(n, 0, 10), "group tiles");
            for (k = 0; k < n; k++)
                NEED(in(s32(p + 0x24 + k * 8), 1, tiles), "group tile");
        } else if (kind == 3) {
            n = s32(p + 0x20);
            NEED(in(n, 0, 9), "group tiles");
            NEED(in(index, 0, 500 - 9), "group place");
            places += n;
            for (k = 0; k < n; k++)
                NEED(in(s32(p + 0x24 + k * 8), 0, tiles - 1), "group tile");
        }
    }
    NEED(texts <= 300 && bytes[TEXTS] == texts * 64, "texts");
    NEED(bytes[LIGHTS] == ((lights * 20 + 15) & ~15), "lights");
    NEED(places <= 375 && bytes[PLACES] == places * 8, "places");
    for (i = 0; i < texts; i++)
        NEED(ends(map + first[TEXTS] + i * 64, 64), "texts");
    return 0;
}
