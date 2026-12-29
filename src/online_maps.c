/* maps of the MapMaker, shared over the store: the list, download, upload, votes. Nothing from the network is believed: a map goes through online_map_check before
   the game sees it, and texts lose everything that the game would take for a code. Our own files are read as carefully, anybody can put a map on a hard disk */
#include <stdio.h>
#include <string.h>
#include "editor.h"
#include "menu.h"
#include "pak.h"
#include "profile.h"
#include "storage.h"
#include "online_http.h"
#include "online_map.h"
#include "online_link.h"
#include "online_maps.h"

#define SIZE 0x8000
#define SAVED 0x7FE0                            /* what the game writes of it; a sum stands behind the map */
#define FILE_NAME "T:\\online_maps.bin"
#define MAGIC 0x314D4E4F                        /* "ONM1" */
#define MAP "anicemap.mkr"
#define HARD_DISK 9
#define TRIES 3
#define DISC_TITLE 0x45410066
#define OLD_SAVES "E:\\UDATA\\45410066\\"
#define BASE "/api/tsfp/v1/maps"

typedef struct SaveEntry { char path[0x104], name[0x40]; int date, device; unsigned int size; } SaveEntry;      /* saveData.h of the game */
typedef struct OnlineFind { unsigned long attributes, created[2], accessed[2], written[2], sizeHigh, size, reserved[2]; char name[260], other[14]; } OnlineFind;
typedef struct OnlineName { unsigned short length, room; char *text; } OnlineName;

void  sub_25E40(int device, char *name, void *callback, int arg);
void *__stdcall CreateFileA(char *name, unsigned long access, unsigned long share, void *security, unsigned long how, unsigned long flags, void *other);
int   __stdcall ReadFile(void *file, void *data, unsigned long size, unsigned long *got, void *overlapped);
int   __stdcall WriteFile(void *file, void *data, unsigned long size, unsigned long *written, void *overlapped);
int   __stdcall CloseHandle(void *file);
unsigned long __stdcall online_GetTickCount(void);
void *__stdcall FindFirstFileA(char *name, OnlineFind *find);
int   __stdcall FindNextFileA(void *handle, OnlineFind *find);
extern long (__stdcall *online_kernel_67)(OnlineName *link, OnlineName *device);        /* IoCreateSymbolicLink */
extern long (__stdcall *online_kernel_69)(OnlineName *link);                            /* IoDeleteSymbolicLink */
void online_crypto_blake2b_init(void *ctx, unsigned int size);
void online_crypto_blake2b_update(void *ctx, const void *data, unsigned int size);
void online_crypto_blake2b_final(void *ctx, unsigned char *hash);

OnlineMaps online_maps = { MAPS_START };
struct OnlineMapsFile online_mapsFile = { 0 };
/* the address is for consoles whose DNS server does not answer: one of the two that Cloudflare has for the store, which goes by the Host line */
struct OnlineStore online_mapsStore = { "api.xboxhomebrew.store", 80, { 104, 21, 74, 161 } };
static union { int align; unsigned char map[SIZE]; char text[SIZE + 1]; } online_mapsData;     /* the map or the answer; an answer has room for a zero behind it */
static char online_mapsRequest[1024];
static char online_mapsSent[32];                /* name of the map on its way up */
static unsigned char online_mapsOwner[32];
static int online_mapsLoaded = 0, online_mapsTries = 0;
static unsigned long online_mapsAgain = 0;       /* when to try once more, or 0 */
static OnlineFind online_mapsFind;
static OnlineLink online_mapsLinked;             /* the account of this console, if it has one */

static int number(const unsigned char *p) { return p[0] | p[1] << 8 | p[2] << 16 | p[3] << 24; }

static void put(char *out, const char *text, int room)
{
    while (*text && --room > 0)
        *out++ = *text++;
    *out = 0;
}

/* ---- texts ---- */

/* UTF-8 up to a tab or the end of the line, as the game writes it: Latin-1, and nothing that is a code */
void online_textRead(char *out, int room, const char *text)
{
    while (*text && *text != '\t' && *text != '\n' && *text != '\r' && room > 1) {
        unsigned char c = *text++;

        if (c >= 0xC0) {
            int value = c >= 0xF0 ? 0x10000 : c >= 0xE0 ? 0x1000 : c & 31;

            if (value < 32 && (*text & 0xC0) == 0x80)
                value = value << 6 | *text & 63;
            while ((*text & 0xC0) == 0x80)
                text++;
            c = value >= 0xA0 && value < 0x100 ? value : '?';
        } else if (c < 32 || c > 126)
            c = ' ';
        *out++ = c;
        room--;
    }
    *out = 0;
}

/* Latin-1 as UTF-8; web: as part of an address, everything but letters and digits as %XX. Returns the end */
char *online_textWrite(char *out, const char *text, int web)
{
    for (; *text; text++) {
        unsigned char bytes[2], c = *text;
        int n = 1, i;

        if (c < 32 || c >= 127 && c < 160)
            c = ' ';
        bytes[0] = c;
        if (c >= 160) {
            bytes[0] = 0xC0 | c >> 6;
            bytes[1] = 0x80 | c & 63;
            n = 2;
        }
        for (i = 0; i < n; i++)
            if (!web || bytes[i] >= '0' && bytes[i] <= '9' || bytes[i] >= 'A' && bytes[i] <= 'Z' || bytes[i] >= 'a' && bytes[i] <= 'z')
                *out++ = bytes[i];
            else
                out += sprintf(out, "%%%02X", bytes[i]);
    }
    *out = 0;
    return out;
}

static char *writeHex(char *out, const unsigned char *data, int size)
{
    while (size--)
        out += sprintf(out, "%02x", *data++);
    return out;
}

/* the n-th column of a line, or an empty text */
static const char *column(const char *line, int n)
{
    for (; n; line++) {
        if (!*line || *line == '\n')
            return "";
        if (*line == '\t')
            n--;
    }
    return line;
}

static int value(const char *text)
{
    int v = 0, digits = 0;

    for (; *text >= '0' && *text <= '9' && digits < 9; digits++)
        v = v * 10 + *text++ - '0';
    return v;
}

/* a code has 6 of these; small letters and dashes are forgiven */
static int readCode(char *out, const char *text)
{
    int n = 0;

    for (; *text && *text != '\t' && *text != '\n' && *text != '\r'; text++) {
        char c = *text >= 'a' && *text <= 'z' ? *text - 32 : *text;

        if (c == '-' || c == ' ')
            continue;
        if (n == 6 || !strchr("23456789ABCDEFGHJKLMNPQRSTUVWXYZ", c))
            return 0;
        out[n++] = c;
    }
    out[n] = 0;
    return n == 6;
}

static int readLine(OnlineMapLine *line, const char *text)
{
    if (!readCode(line->code, column(text, 0)))
        return 0;
    online_textRead(line->name, sizeof(line->name), column(text, 1));
    online_textRead(line->author, sizeof(line->author), column(text, 2));
    if (!line->name[0])
        strcpy(line->name, "No name");
    line->up = value(column(text, 5));
    line->down = value(column(text, 6));
    line->downloads = value(column(text, 7));
    line->member = value(column(text, 9)) & 1;
    line->story = value(column(text, 10));
    line->modes = value(column(text, 11));
    line->tiles = value(column(text, 12));
    return 1;
}

/* ---- the file with the key of this console and what it has sent ---- */

static void loadFile(void)
{
    static struct OnlineMapsFile online_mapsGot;
    unsigned long size = 0;
    void *file;
    int i;

    if (online_mapsLoaded)
        return;
    online_mapsLoaded = 1;
    file = CreateFileA(FILE_NAME, 0x80000000, 1, 0, 3, 0, 0);
    if (file == (void *)-1)
        return;
    if (ReadFile(file, &online_mapsGot, sizeof(online_mapsGot), &size, 0) && size == sizeof(online_mapsGot) && online_mapsGot.magic == MAGIC && online_mapsGot.count >= 0 && online_mapsGot.count <= ONLINE_MINE) {
        online_mapsFile = online_mapsGot;
        for (i = 0; i < online_mapsGot.count; i++) {
            char code[8];

            online_mapsFile.mine[i].name[31] = online_mapsFile.mine[i].code[7] = 0;
            if (!readCode(code, online_mapsFile.mine[i].code))
                online_mapsFile.count = 0;
        }
    }
    CloseHandle(file);
}

static void saveFile(void)
{
    unsigned long written;
    void *file = CreateFileA(FILE_NAME, 0x40000000, 0, 0, 2, 0x80, 0);

    if (file == (void *)-1)
        return;
    WriteFile(file, &online_mapsFile, sizeof(online_mapsFile), &written, 0);
    CloseHandle(file);
}

/* a key of this console for one map: the store sees another one each time */
static void makeKey(unsigned char *out, const char *what, const void *data, int size)
{
    double ctx[32];                             /* crypto_blake2b_ctx is 216 bytes */
    unsigned char hash[64];

    online_crypto_blake2b_init(ctx, 64);
    online_crypto_blake2b_update(ctx, online_mapsFile.secret, 32);
    online_crypto_blake2b_update(ctx, what, strlen(what));
    online_crypto_blake2b_update(ctx, data, size);
    online_crypto_blake2b_final(ctx, hash);
    memcpy(out, hash, 32);
}

/* ---- the maps on the hard disk ---- */

/* "MapMaker: name" or "Carte: name" */
static char *afterTitle(char *title)
{
    if (!strncmp(title, "MapMaker: ", 10))
        return title + 10;
    if (!strncmp(title, "Carte: ", 7))
        return title + 7;
    return 0;
}

static void found(int unused, SaveEntry *entry)
{
    OnlineSave *save = &online_maps.save[online_maps.saves];
    char *name = afterTitle(entry->name);

    if (!name || online_maps.saves >= ONLINE_SAVES || strlen(entry->path) >= sizeof(save->folder))
        return;
    put(save->name, name, sizeof(save->name));
    strcpy(save->folder, entry->path);
    save->date = entry->date;
    save->old = 0;
    online_maps.saves++;
}

static void openOld(int open)
{
    static OnlineName online_mapsLink = { 6, 7, "\\??\\E:" }, online_mapsDevice = { 35, 36, "\\Device\\Harddisk0\\Partition1\\" };

    online_mapsLink.length = strlen(online_mapsLink.text);
    online_mapsLink.room = online_mapsLink.length + 1;
    online_mapsDevice.length = strlen(online_mapsDevice.text);
    online_mapsDevice.room = online_mapsDevice.length + 1;
    if (open)
        online_kernel_67(&online_mapsLink, &online_mapsDevice);
    else
        online_kernel_69(&online_mapsLink);
}

/* a small file of the drive that the game does not know, as a text: at most room letters and the 0. How many came */
int online_mapsText(char *name, char *text, int room)
{
    unsigned long size = 0;
    void *file;

    openOld(1);
    file = CreateFileA(name, 0x80000000, 1, 0, 3, 0, 0);
    if (file != (void *)-1) {
        if (!ReadFile(file, text, room, &size, 0))
            size = 0;
        CloseHandle(file);
    }
    openOld(0);
    text[size] = 0;
    return size;
}

/* the file of the account, or an empty text */
void online_mapsLinkText(char *text) { online_mapsText(ONLINE_LINK_FILE, text, ONLINE_LINK_SIZE); }

/* the account: read each time, it can be linked or unlinked in between. Without the file everything works as before */
static void loadLink(void)
{
    char text[ONLINE_LINK_SIZE + 1];

    online_mapsLinkText(text);
    online_linkRead(&online_mapsLinked, text);
    online_textRead(online_maps.account, sizeof(online_maps.account), online_mapsLinked.user);
    memset(text, 0, sizeof(text));
}

/* the saves of the game from the disc: another title than this build has on a console, so the game itself does not look there. Only read */
static void findOld(void)
{
    unsigned char *certificate = (unsigned char *)number((unsigned char *)0x10118);
    void *handle;

    if (number(certificate + 8) == DISC_TITLE)
        return;
    openOld(1);
    handle = FindFirstFileA(OLD_SAVES "*", &online_mapsFind);
    if (handle != (void *)-1) {
        do {
            OnlineSave *save = &online_maps.save[online_maps.saves];
            unsigned short meta[128];
            char path[80], title[64], *name;
            unsigned long size = 0;
            void *file;
            int i, n = 0;

            if (!(online_mapsFind.attributes & 16) || strlen(online_mapsFind.name) != 12)
                continue;
            sprintf(path, "%s%s\\SaveMeta.xbx", OLD_SAVES, online_mapsFind.name);
            file = CreateFileA(path, 0x80000000, 1, 0, 3, 0, 0);
            if (file == (void *)-1)
                continue;
            ReadFile(file, meta, sizeof(meta), &size, 0);
            CloseHandle(file);
            size /= 2;                          /* a mark, "Name=", the name, the end of the line */
            if (size < 7 || meta[0] != 0xFEFF || meta[1] != 'N' || meta[2] != 'a' || meta[3] != 'm' || meta[4] != 'e' || meta[5] != '=')
                continue;
            for (i = 6; i < (int)size && meta[i] >= 32 && n < 63; i++)
                title[n++] = meta[i] < 127 || meta[i] >= 160 && meta[i] < 256 ? (char)meta[i] : '?';
            title[n] = 0;
            name = afterTitle(title);
            if (!name)
                continue;
            put(save->name, name, sizeof(save->name));
            sprintf(save->folder, "%s%s\\", OLD_SAVES, online_mapsFind.name);
            save->date = 0;
            save->old = 1;
            online_maps.saves++;
        } while (online_maps.saves < ONLINE_SAVES && FindNextFileA(handle, &online_mapsFind));
        CloseHandle(handle);
    }
    openOld(0);
}

void online_mapsSaves(void)
{
    online_maps.saves = 0;
    sub_25E40(HARD_DISK, MAP, found, 0);
    if (online_maps.saves < ONLINE_SAVES)
        findOld();
}

/* a saved map in online_mapsData, only its own bytes and zeros behind them. 0, or why not */
static const char *loadSave(OnlineSave *save)
{
    unsigned char *map = online_mapsData.map;
    int size, good;

    memset(map, 0, SIZE);
    if (save->old) {
        char path[64];
        unsigned long got = 0;
        void *file;

        openOld(1);
        sprintf(path, "%s%s", save->folder, MAP);
        file = CreateFileA(path, 0x80000000, 1, 0, 3, 0, 0);
        good = file != (void *)-1 && ReadFile(file, map, SAVED, &got, 0) && got == SAVED;
        if (file != (void *)-1)
            CloseHandle(file);
        openOld(0);
    } else
        good = sub_25280(HARD_DISK, save->folder, MAP, map, SAVED, 2) == 1;
    if (!good)
        return "it cannot be read";
    size = number(map + 16 + 0x248);
    if (number(map) != 0xC77667 || size < 1004 || size > SAVED - 4 || (int)crc32(map, size) != number(map + size))
        return "it is damaged";
    map[16 + 8] = 0;                            /* made for Xbox Live, with a signature of its servers */
    memset(map + size, 0, SIZE - size);
    return online_map_check(map, SIZE);
}

/* the map in online_mapsData becomes a save of the MapMaker. 0, or why not */
static const char *keep(void)
{
    static union { int align; unsigned char map[SIZE]; } online_mapsOther;
    unsigned char *map = online_mapsData.map;
    char name[32], base[32], title[48];
    int size = number(map + 16 + 0x248), i, n, own = 0, result;

    if (size > SAVED - 4)
        return "The map is too large to be saved.";
    map[16 + 8] = 0;
    put(base, (char *)map + 16 + 0x62, sizeof(base));
    for (i = 0; base[i]; i++)
        if (base[i] == '\n' || (base[i] & 0x80) && (unsigned char)base[i] < 0xA0)
            base[i] = ' ';
    for (i = 0; base[i] == ' '; i++)
        ;
    if (!base[i])
        sprintf(base, "Map %s", online_maps.one.code);
    online_mapsSaves();
    for (i = 0; i < online_maps.saves; i++)
        own += !online_maps.save[i].old;
    for (n = 1;; n++) {
        strcpy(name, base);
        if (n > 1) {
            name[27] = 0;
            sprintf(name + strlen(name), " %d", n);
        }
        for (i = 0; i < online_maps.saves && (online_maps.save[i].old || strcmp(online_maps.save[i].name, name)); i++)
            ;
        if (i == online_maps.saves)
            break;
        memset(online_mapsOther.map, 0, SIZE);
        if (sub_25280(HARD_DISK, online_maps.save[i].folder, MAP, online_mapsOther.map, SAVED, 2) == 1 && !memcmp(online_mapsOther.map, map, size)) {
            sprintf(online_maps.text, "You already have this map. It is\n\n%s\n\nin the list of the MapMaker.", name);
            return 0;
        }
        if (n >= 50)
            break;
    }
    if (own >= 50 || n >= 50)
        return "There are 50 saved maps, more do not fit in the list of the MapMaker. Delete one there first.";
    i = crc32(map, size);
    memcpy(map + size, &i, 4);
    sprintf(title, g_language != 1 ? "MapMaker: %s" : "Carte: %s", name);
    result = sub_263E0(HARD_DISK, MAP, title, map, SAVED, 1 | 2);
    memset(map + size, 0, 4);
    if (result != 1)
        return result == 2 ? "There is not enough space on the hard disk." : "The map could not be saved.";
    sprintf(online_maps.text, "Saved as\n\n%s\n\nin the list of the MapMaker.", name);
    return 0;
}

void online_mapsPlay(void)
{
    if (online_map_check(online_mapsData.map, SIZE))        /* it was checked: this only makes sure that it is still the map */
        return;
    memcpy(g_mapData, online_mapsData.map, SIZE);
    dword_78407C = 0;
    dword_762CBC = 0;
    dword_784020 = number(online_mapsData.map + 16 + 8) >> 16;
    online_mapsClose();
}

/* ---- the store ---- */

static void say(const char *text, int back)
{
    put(online_maps.text, text, sizeof(online_maps.text));
    online_maps.page = MAPS_TEXT;
    online_maps.back = back;
    online_maps.job = JOB_NONE;
}

void online_mapsStart(void)
{
    loadFile();
    loadLink();
    online_maps.page = MAPS_START;
    online_maps.job = JOB_NONE;
}

void online_mapsClose(void)
{
    online_httpClose();
    online_maps.job = JOB_NONE;
}

void online_mapsStop(void)
{
    online_httpStop();
    online_maps.job = JOB_NONE;
    online_maps.page = online_maps.back;
}

void online_mapsJob(int job, int back)
{
    online_httpStop();
    online_maps.job = job;
    online_maps.sent = 0;
    online_mapsTries = 0;
    online_mapsAgain = 0;
    online_maps.back = back;
    online_maps.page = MAPS_WAIT;
}

void online_mapsSend(int save)
{
    const char *why = loadSave(&online_maps.save[save]);

    if (why) {
        sprintf(online_maps.text, "This map cannot be shared:\n\n%s", why);
        online_maps.page = MAPS_TEXT;
        online_maps.back = MAPS_SAVES;
        return;
    }
    strcpy(online_mapsSent, online_maps.save[save].name);
    online_mapsJob(JOB_SEND, MAPS_SAVES);
}

/* the request of the job. The network runs by now, and only then there are random numbers for the key */
static int ask(void)
{
    static char *online_mapsSort[3] = { "new", "top", "name" };
    static char online_mapsBody[4];
    char *out = online_mapsRequest;
    const void *data = online_mapsBody;
    int size = 0, post = online_maps.job >= JOB_SEND, i;
    unsigned char key[32];

    if (post && online_mapsFile.magic != MAGIC) {
        if (!online_httpRandom(online_mapsFile.secret, 32))
            return 0;
        online_mapsFile.magic = MAGIC;
        saveFile();
    }
    out += sprintf(out, "%s %s", post ? "POST" : "GET", BASE);
    switch (online_maps.job) {
    case JOB_LIST:
        out += sprintf(out, "?sort=%s&page=%d&q=", online_mapsSort[online_maps.sort], online_maps.number);
        out = online_textWrite(out, online_maps.query, 1);
        break;
    case JOB_INFO:
        out += sprintf(out, "/%s/info", online_maps.code);
        break;
    case JOB_GET:
        out += sprintf(out, "/%s", online_maps.code);
        break;
    case JOB_VOTE:
        out += sprintf(out, "/%s/vote", online_maps.code);
        break;
    case JOB_REPORT:
        out += sprintf(out, "/%s/report", online_maps.code);
        break;
    case JOB_DELETE:
        out += sprintf(out, "/%s/delete", online_maps.code);
        break;
    }
    out += sprintf(out, " HTTP/1.0\r\nHost: %s\r\nUser-Agent: TSFP-Online\r\nConnection: close\r\n", online_mapsStore.name);
    switch (online_maps.job) {
    case JOB_SEND:
        data = online_mapsData.map;
        size = SIZE;
        makeKey(online_mapsOwner, "owner", data, size);
        out += sprintf(out, "Content-Type: application/octet-stream\r\nX-Tsfp-Owner: ");
        out = writeHex(out, online_mapsOwner, 32);
        out += sprintf(out, "\r\nX-Tsfp-Author: ");
        out = online_textWrite(out, g_playerSlots[0].info && g_playerSlots[0].info->name[0] ? g_playerSlots[0].info->name : "Player", 0);
        out += sprintf(out, "\r\n");
        if (online_mapsLinked.id[0]) {
            char sign[65];

            online_linkSign(&online_mapsLinked, "tsfp upload", data, size, sign);
            out += sprintf(out, "X-Tsfp-Key: %s\r\nX-Tsfp-Sign: %s\r\n", online_mapsLinked.id, sign);
        }
        break;
    case JOB_VOTE:
        strcpy(online_mapsBody, online_maps.vote > 0 ? "+1" : "-1");
        size = 2;
        makeKey(key, "voter", online_maps.code, 6);
        out += sprintf(out, "Content-Type: text/plain\r\nX-Tsfp-Voter: ");
        out = writeHex(out, key, 32);
        out += sprintf(out, "\r\n");
        break;
    case JOB_DELETE:
        for (i = 0; i < online_mapsFile.count && strcmp(online_mapsFile.mine[i].code, online_maps.code); i++)
            ;
        if (i == online_mapsFile.count)
            return 0;
        out += sprintf(out, "X-Tsfp-Owner: ");
        out = writeHex(out, online_mapsFile.mine[i].owner, 32);
        out += sprintf(out, "\r\n");
        break;
    }
    if (post)
        out += sprintf(out, "Content-Length: %d\r\n", size);
    sprintf(out, "\r\n");
    online_httpStart(online_mapsRequest, data, size, online_mapsData.map, SIZE);
    return 1;
}

static void remember(const char *code)
{
    OnlineMine *mine;
    int i;

    for (i = 0; i < online_mapsFile.count; i++)
        if (!strcmp(online_mapsFile.mine[i].code, code))
            break;
    if (i == ONLINE_MINE) {                     /* the oldest makes room */
        memmove(online_mapsFile.mine, online_mapsFile.mine + 1, (ONLINE_MINE - 1) * sizeof(OnlineMine));
        i--;
    }
    if (i >= online_mapsFile.count)
        online_mapsFile.count = i + 1;
    mine = &online_mapsFile.mine[i];
    strcpy(mine->code, code);
    strcpy(mine->name, online_mapsSent);
    memcpy(mine->owner, online_mapsOwner, 32);
    saveFile();
}

static void forget(const char *code)
{
    int i;

    for (i = 0; i < online_mapsFile.count; i++)
        if (!strcmp(online_mapsFile.mine[i].code, code)) {
            memmove(online_mapsFile.mine + i, online_mapsFile.mine + i + 1, (online_mapsFile.count - i - 1) * sizeof(OnlineMine));
            online_mapsFile.count--;
            saveFile();
            return;
        }
}

/* the store said no: "error", a word, a text for people */
static void refused(void)
{
    char word[16], text[200];

    online_textRead(word, sizeof(word), column(online_mapsData.text, 1));
    online_textRead(text, sizeof(text), column(online_mapsData.text, 2));
    if (memcmp(online_mapsData.text, "error\t", 6))
        sprintf(online_maps.text, "The map store does not answer as it should (%d). Try again later.", online_http.status);
    else if (!strcmp(word, "invalid"))
        sprintf(online_maps.text, "The store did not take this map:\n\n%s", text);
    else if (!strcmp(word, "code")) {
        if (online_maps.job == JOB_DELETE)
            forget(online_maps.code);
        sprintf(online_maps.text, "There is no map with the code %s.", online_maps.code);
    } else if (!strcmp(word, "account"))
        strcpy(online_maps.text, "This Xbox is no longer linked to its account on xboxhomebrew.store. Link it again in Proteus.");
    else if (!strcmp(word, "slow"))
        strcpy(online_maps.text, "That was too often. Try again later.");
    else
        strcpy(online_maps.text, text[0] ? text : "The store refused that.");
    online_maps.page = MAPS_TEXT;
    online_maps.job = JOB_NONE;
}

static void finished(void)
{
    char *text = online_mapsData.text;
    const char *line, *why;
    char code[8];
    int job = online_maps.job;

    if (online_http.status != 200 && online_http.status != 201) {
        text[online_http.length] = 0;
        refused();
        return;
    }
    online_maps.job = JOB_NONE;
    if (job != JOB_GET)
        text[online_http.length] = 0;
    switch (job) {
    case JOB_LIST:
        online_maps.count = 0;
        online_maps.total = online_http.total;
        for (line = text; *line && online_maps.count < ONLINE_MAP_LINES;) {
            if (*line != '#')
                online_maps.count += readLine(&online_maps.line[online_maps.count], line);
            line = strchr(line, '\n');
            if (!line++)
                break;
        }
        online_maps.chosen = 0;
        online_maps.page = MAPS_LIST;
        break;
    case JOB_INFO:
        for (line = text; *line == '#' && (line = strchr(line, '\n')) != 0;)
            line++;
        if (!line || !readLine(&online_maps.one, line)) {
            say("The map store does not answer as it should. Try again later.", online_maps.back);
            break;
        }
        online_textRead(online_maps.about, sizeof(online_maps.about), column(line, 13));
        online_maps.page = MAPS_ONE;
        break;
    case JOB_GET:
        why = online_http.length != SIZE ? "it is not complete" : online_map_check(online_mapsData.map, SIZE);
        if (why) {
            sprintf(online_maps.text, "This map is not safe to load:\n\n%s", why);
            online_maps.page = MAPS_TEXT;
            break;
        }
        why = keep();
        if (why)
            say(why, MAPS_ONE);
        else {
            online_maps.page = MAPS_GOT;
            online_maps.one.downloads++;
        }
        break;
    case JOB_SEND:
        if (!readCode(code, text)) {
            say("The map store does not answer as it should. Try again later.", MAPS_SAVES);
            break;
        }
        strcpy(online_maps.code, code);
        if (online_http.status == 201) {
            remember(code);
            sprintf(online_maps.text, "%s is online. Its code is\n\n%s\n\nEverybody can load it with that code now. It is in the public list as soon as somebody has looked at it.", online_mapsSent, code);
        } else
            sprintf(online_maps.text, "This map is online already. Its code is\n\n%s", code);
        online_maps.page = MAPS_TEXT;
        online_maps.back = MAPS_START;
        break;
    case JOB_VOTE:
        online_maps.one.up = value(text);
        online_maps.one.down = value(column(text, 1));
        say("Thank you. Your vote counts.", MAPS_ONE);
        break;
    case JOB_REPORT:
        say("Thank you. Somebody will look at this map.", MAPS_ONE);
        break;
    case JOB_DELETE:
        forget(online_maps.code);
        say("The map is no longer online. The one on your hard disk stays.", MAPS_MINE);
        break;
    }
}

void online_mapsPoll(void)
{
    int result;

    if (online_maps.job == JOB_NONE)
        return;
    if (!online_maps.sent) {
        static char *online_mapsWhy[6] = { "", "", "No network cable is connected.", "The console got no address from the router.", "The map store was not found.", "The network could not be started." };
        int net = online_httpNet(online_mapsStore.name, online_mapsStore.port, online_mapsStore.address);

        if (net > 1)
            say(online_mapsWhy[net], online_maps.back);
        else if (net == 1) {
            if (ask())
                online_maps.sent = 1;
            else
                say("That did not work.", online_maps.back);
        }
        return;
    }
    if (online_mapsAgain) {
        if ((long)(online_GetTickCount() - online_mapsAgain) < 0)
            return;
        online_mapsAgain = 0;
        if (!ask())
            say("That did not work.", online_maps.back);
        return;
    }
    result = online_httpPoll();
    if (result == HTTP_BUSY)
        return;
    if (result == HTTP_DONE && (online_http.status < 502 || online_http.status > 504))
        finished();
    else if (++online_mapsTries < TRIES)        /* it may only have started again. All that we ask for can be asked twice */
        online_mapsAgain = online_GetTickCount() + 3000 | 1;
    else
        say("The map store cannot be reached. Try again later.", online_maps.back);
}
