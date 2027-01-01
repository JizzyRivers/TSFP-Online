/* "build 14 is out": a blade slides in from the right, once, in the menus. The game cannot get it by itself: the store's list is no proof, and with somebody's patches in it the xbe has to be made anew from the
   player's own one. Nomad (it was called Proteus) does all that already, so the console restarts into it, with a note of what to do and what to start after it */
#include <stdio.h>
#include <string.h>
#include "game.h"
#include "sound.h"
#include "text.h"
#include "draw.h"
#include "../b/pad.h"
#include "online_latest.h"
#include "online_maps.h"
#include "online_friends.h"
#include "online_update.h"

#define WHERE "E:\\XboxHomebrew\\proteus.txt"    /* Proteus writes there where it is */

typedef struct KernelName { unsigned short length, room; char *text; } KernelName;
typedef struct ObjectAttributes { void *root; KernelName *name; unsigned long flags; } ObjectAttributes;
typedef struct LaunchPage { unsigned long type, title; char path[520]; unsigned long flags; char gap[492]; char data[3072]; } LaunchPage;
typedef char online_launchPageFits[sizeof(LaunchPage) == 4096 ? 1 : -1];
/* the note: also in main.c of Proteus */
typedef struct UpdateNote { char magic[8], path[256], play[48]; } UpdateNote;

extern void (__stdcall *online_kernel_49)(int how);                                      /* HalReturnToFirmware */
extern LaunchPage **online_kernel_164;                                                  /* LaunchDataPage */
extern void *(__stdcall *online_kernel_165)(unsigned long);                             /* MmAllocateContiguousMemory */
extern void (__stdcall *online_kernel_178)(void *, unsigned long, unsigned char);       /* MmPersistContiguousMemory */
extern long (__stdcall *online_kernel_187)(void *handle);                               /* NtClose */
extern long (__stdcall *online_kernel_202)(void **handle, unsigned long access, ObjectAttributes *what, unsigned long *status, unsigned long share, unsigned long options);  /* NtOpenFile */
extern KernelName *online_kernel_326;                                                   /* XeImageFileName */
extern void *g_net;
extern Pad g_pads[4];
unsigned long __stdcall online_GetTickCount(void);
int  online_mapsText(char *file, char *text, int room);

char online_updateNew[16] = "";
int online_updateAsked = 0;              /* 1 it is asking, 2 it has an answer or gave up */
static unsigned long online_updateSince = 0;
static char online_updateWhere[256] = "";

/* ---- is there one? ---- */

void online_updateFrame(void)
{
    char text[48];
    int state;

    if (online_updateAsked == 2)
        return;
    if (dword_79094C != 101 || g_net || online_session.state != ONLINE_OFF) {
        online_updateStop();
        online_updateSince = 0;
        return;
    }
    if (!online_updateAsked) {                  /* the menus come first */
        if (!online_updateSince)
            online_updateSince = online_GetTickCount();
        if (online_GetTickCount() - online_updateSince < 3000)
            return;
        online_latestStart(online_mapsStore.name, online_mapsStore.port, online_mapsStore.address);
        online_updateAsked = 1;
    }
    state = online_latestPoll();
    if (state == LATEST_BUSY)
        return;
    online_updateAsked = 2;
    if (state == LATEST_DONE && online_latestFind(ONLINE_GAME, ONLINE_BUILD, online_updateNew)) {
        if (online_updateReady())
            online_updateOpen();
        else {                                  /* nothing to press, so no blade */
            sprintf(text, "Build %s is out", online_updateNew);
            online_friendsSay(text, "It comes with Nomad, on xboxhomebrew.store", 0);
        }
    }
}

void online_updateStop(void)
{
    if (online_updateAsked != 1)
        return;
    online_latestStop();
    online_updateAsked = 0;                     /* again when the menus are back */
}

/* ---- where is Proteus? ---- */

static int isFile(char *path)
{
    KernelName name;
    ObjectAttributes what;
    unsigned long status[2];
    void *handle;

    name.length = strlen(path);
    name.room = name.length + 1;
    name.text = path;
    what.root = 0;
    what.name = &name;
    what.flags = 0x40;                          /* in any case */
    if (online_kernel_202(&handle, 0x80100000, &what, status, 1, 0x60) < 0)
        return 0;
    online_kernel_187(handle);
    return 1;
}

int online_updateReady(void)
{
    static char *online_updateFolders[4] = { "Apps\\", "Applications\\", "Homebrew\\", "" };
    static int online_updateDrives[3] = { 1, 6, 7 };
    char text[300], *end;
    int i, j;

    online_updateWhere[0] = 0;
    if (online_mapsText(WHERE, text, sizeof(text) - 1)) {
        for (end = text; *end && *end != '\r' && *end != '\n'; end++)
            ;
        *end = 0;
        if (end - text < sizeof(online_updateWhere) && !strncmp(text, "\\Device\\Harddisk0\\", 18) && isFile(text))
            strcpy(online_updateWhere, text);
    }
    for (i = 0; i < 12 && !online_updateWhere[0]; i++) {        /* one that is older than that file, where people put it */
        j = i % 4;
        sprintf(text, "\\Device\\Harddisk0\\Partition%d\\%sProteus\\default.xbe", online_updateDrives[i / 4], online_updateFolders[j]);
        if (isFile(text))
            strcpy(online_updateWhere, text);
    }
    return online_updateWhere[0] != 0;
}

/* does not come back when it worked */
static void toProteus(void)
{
    LaunchPage *page = *online_kernel_164;
    UpdateNote *note;
    char *slash;
    int n;

    if (!online_updateReady() || !page && !(page = online_kernel_165(4096)))
        return;
    online_updateStop();
    online_friendsStop();
    *online_kernel_164 = page;
    online_kernel_178(page, 4096, 1);
    memset(page, 0, sizeof(*page));
    page->title = *(unsigned int *)(*(unsigned int *)0x10118 + 8);
    strcpy(page->path, online_updateWhere);
    slash = strrchr(page->path, '\\');
    *slash = ';';                               /* folder;file */
    note = (UpdateNote *)page->data;
    memcpy(note->magic, "PRUPDATE", 8);
    n = online_kernel_326->length < 255 ? online_kernel_326->length : 255;
    memcpy(note->path, online_kernel_326->text, n);
    strcpy(note->play, ONLINE_GAME);
    online_kernel_49(2);                        /* a quick restart */
}

/* ---- the blade. Its places are for a picture of 640 x 480 ---- */

enum { AWAY, SHOWN, LEAVING };
#define BLADE_X 314                             /* where its edge is furthest to the left */
#define BEND 26                                 /* and how far it goes back at the top and the bottom */
#define SPINE 20
#define COMES 320                               /* milliseconds */
#define GOES 200
#define THUMB 500                               /* it can come up right under somebody's thumb: the buttons count a moment later */
#define TEXT_X 384
#define TEXT_W 200
#define WHITE 0x7F7F7F00                        /* red, green, blue, each up to 7F; then how much of it */
#define SOFT  0x64727F00
#define BLUE  0x365C7F00
#define BUTTON_A     0x80
#define BUTTON_B     0x20
#define BUTTON_START 0x200
#define BUTTON_UP    0x4
#define BUTTON_DOWN  0x8

static int online_blade = AWAY, online_bladeLater = 0, online_bladeQuiet = 0, online_bladeHeld[4] = { 0, 0, 0, 0 }, online_bladeOut = 0;
static unsigned long online_bladeSince = 0;

static void click(void)
{
    SoundRequest request;

    sub_45390(&request);
    request.id = 3358;
    sub_45820(&request);
}

static void move(int to)
{
    online_blade = to;
    online_bladeSince = online_GetTickCount();
}

void online_updateOpen(void)
{
    if (!online_updateNew[0] || online_blade == SHOWN)
        return;
    online_bladeLater = 0;
    online_updateReady();
    click();
    move(SHOWN);
}

static void press(int buttons)
{
    int ready = online_updateWhere[0] != 0;

    if (online_GetTickCount() - online_bladeSince < THUMB)
        return;
    if ((buttons & BUTTON_B) || ((buttons & (BUTTON_A | BUTTON_START)) && (online_bladeLater || !ready))) {
        click();
        move(LEAVING);
    } else if (buttons & (BUTTON_A | BUTTON_START)) {
        click();
        toProteus();
    } else if ((buttons & (BUTTON_UP | BUTTON_DOWN)) && ready)
        online_bladeLater = (buttons & BUTTON_DOWN) != 0;
}

/* while it is there the menus see controllers that nobody touches, and then until every button is up */
void online_bladePad(Pad *pad)
{
    int i = pad - g_pads, now = pad->unk0C, before;

    if (online_blade == SHOWN) {
        online_bladeQuiet = 15;
        if (pad->present && pad->axis[2] > 200)
            now |= BUTTON_UP;
        else if (pad->present && pad->axis[2] < 56)
            now |= BUTTON_DOWN;
        before = online_bladeHeld[i];
        online_bladeHeld[i] = now;
        if (now & ~before)
            press(now & ~before);
    } else {
        online_bladeHeld[i] = -1;               /* what is down when it opens was not for it */
        if (!(online_bladeQuiet & 1 << i))
            return;
        if (!now)
            online_bladeQuiet &= ~(1 << i);
    }
    pad->unk0C = pad->buttons = pad->buttonsPressed = 0;
    for (i = 0; i < 7; i++)
        pad->axis[i] = 128;
}

/* how far back the edge is in this line: most at the top and the bottom */
static int bend(int y)
{
    int d = y - 240;

    return BEND * d * d / (240 * 240);
}

static int across(int x) { return (int)(x * dword_4E8CF0 / 640); }
static int down(int y) { return (int)(y * dword_4E8CF4 / 480); }
static void box(int x, int y, int w, int h, unsigned int colour) { sub_1EFB0(across(x + online_bladeOut), down(y), across(x + w + online_bladeOut), down(y + h), colour); }

static void say(int y, char *text, unsigned int colour) { sub_42130((float)across(TEXT_X + online_bladeOut), (float)down(y), text, colour | 0x7F, 0x0000005F); }

/* in as many lines as it takes */
static void lines(int y, char *text, unsigned int colour)
{
    char line[80];
    int n, k;

    for (; *text; text += n + (text[n] == ' ')) {
        for (n = k = 0; ; k++)
            if (!text[k] || text[k] == ' ') {
                memcpy(line, text, k);
                line[k] = 0;
                if (n && textWidth(line) > across(TEXT_W))
                    break;
                n = k;
                if (!text[k])
                    break;
            }
        memcpy(line, text, n);
        line[n] = 0;
        say(y, line, colour);
        y += 22;
    }
}

void online_bladeDraw(void)
{
    char text[48];
    int i, n, x, y, passed = (int)(online_GetTickCount() - online_bladeSince), gone, style, filter, blend, align;       /* gone: 0 all there, 1000 away */

    if (online_blade == AWAY)
        return;
    if (dword_79094C != 101 || g_net || (online_blade == LEAVING && passed >= GOES)) {
        online_blade = AWAY;
        return;
    }
    if (online_blade == SHOWN)
        gone = passed < COMES ? 1000 - 1000 * passed / COMES : 0;
    else
        gone = 1000 * passed / GOES;
    gone = gone * gone / 1000;                  /* fast at first, then it settles */
    online_bladeOut = 0;
    style = textSetFont(22);
    filter = sub_19D70(1);
    blend = sub_19650(0);
    align = dword_7E7260;
    dword_7E7260 = 0;
    box(0, 0, 640, 480, 0x38 * (1000 - gone) / 1000);
    online_bladeOut = (640 - BLADE_X) * gone / 1000;
    for (y = 0; y < 480; y += n) {
        for (n = 1; y + n < 480 && bend(y + n) == bend(y) && n < 40; n++)
            ;
        x = BLADE_X + bend(y);
        i = 20 - (y < 240 ? 240 - y : y - 240) / 12;            /* brighter in the middle */
        box(x - 6, y, 6, n, 0x28);
        box(x, y, 2, n, SOFT | 0x7F);
        box(x + 2, y, SPINE, n, (12 + i / 2) << 24 | (42 + i) << 16 | (75 + i * 2) << 8 | 0x7F);
        box(x + 2 + SPINE, y, 1, n, BLUE | 0x7F);
        box(x + 3 + SPINE, y, 640 - x - 3 - SPINE, n, 3 << 24 | (7 + i / 4) << 16 | (15 + i / 2) << 8 | 0x7F);
    }
    x = BLADE_X + 5;                            /* an arrow down, on the spine */
    for (i = 0; i < 7; i++)
        box(x + 1 + i, 240 + i, 14 - 2 * i, 1, WHITE | 0x7F);
    box(x + 6, 230, 4, 10, WHITE | 0x7F);
    say(98, "TIMESPLITTERS DX", BLUE);
    sprintf(text, "Build %s is out", online_updateNew);
    say(124, text, WHITE);
    box(TEXT_X, 152, TEXT_W, 1, BLUE | 0x7F);
    say(162, "You have build " ONLINE_BUILD ".", SOFT);
    if (online_updateWhere[0]) {
        lines(188, "Nomad gets it, then the game starts again. Your saves stay.", SOFT);
        for (i = 0; i < 2; i++) {
            y = 290 + i * 36;
            if (i == online_bladeLater) {
                box(TEXT_X - 8, y, TEXT_W + 8, 30, 0x0E355C7F);
                box(TEXT_X - 8, y, 3, 30, SOFT | 0x7F);
            }
            say(y + 6, i ? "Later" : "Update now", i == online_bladeLater ? WHITE : SOFT);
        }
        say(410, "A  Select     B  Later", SOFT);
    } else {
        lines(190, "The new one comes with Nomad, which is not on this Xbox. Get it on xboxhomebrew.store", SOFT);
        say(410, "B  Close", SOFT);
    }
    dword_7E7260 = align;
    sub_19650(blend);
    sub_19D70(filter);
    textSetFont(style);
}

void online_updateLabel(char *out) { sprintf(out, "Update to build %s", online_updateNew); }
