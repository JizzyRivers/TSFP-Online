/* "build 13 is out". Asked once, in the menus. The game cannot get it by itself: the store's list is no proof, and with somebody's patches in it the xbe has to be made anew from the
   player's own one. Proteus does all that already, so the console restarts into it, with a note of what to do and what to start after it */
#include <stdio.h>
#include <string.h>
#include "game.h"
#include "sound.h"
#include "frontvars.h"
#include "menucalls.h"
#include "online_latest.h"
#include "online_maps.h"
#include "online_friends.h"
#include "online_update.h"

#define ROOT dword_7613E4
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
unsigned long __stdcall online_GetTickCount(void);
void sub_71730(void *item, int help);
int  online_mapsText(char *file, char *text, int room);

static void fillUpdate(Menu *menu);
MenuDef online_updatePage[1] = { { fillUpdate, 0, 0, 0 } };
char online_updateNew[16] = "";
int online_updateAsked = 0;              /* 1 it is asking, 2 it has an answer or gave up */
static unsigned long online_updateSince = 0;
static char online_updateTitle[48] = "", online_updateWhere[256] = "";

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
        sprintf(text, "Build %s is out", online_updateNew);
        online_friendsSay(text, "Go to Story, Update", 0);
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

/* ---- the page ---- */

static void click(void)
{
    SoundRequest request;

    sub_45390(&request);
    request.id = 3358;
    sub_45820(&request);
}

static void now(Menu *menu) { click(); toProteus(); }
static void later(Menu *menu) { click(); sub_7A7A0(menu); }
static int back(Menu *menu) { sub_7A7A0(menu); return 0; }

static void fillUpdate(Menu *menu)
{
    int ready = online_updateReady();

    sprintf(online_updateTitle, "Build %s is out", online_updateNew);
    sub_75B70(0xA000, online_updateTitle, 65.0f, 0, back);
    menu->unk218 = 9;
    sub_71B10(1, 2.0f, 1, 1);
    sub_71C50(0x32200);
    if (ready) {
        sub_79D60("Get it now", 0, 0, 0.0f, now, 0);
        sub_71730(sub_71630(), (int)"Proteus gets it, puts it in and starts the game again. It takes a minute or two");
        sub_79D60("Later", 1, 0, 0.0f, later, 0);
        sub_71730(sub_71630(), (int)"To play online, both consoles need the same build");
    } else {
        sub_79D60("OK", 1, 0, 0.0f, later, 0);
        sub_71730(sub_71630(), (int)"It comes with Proteus, which is not on this console: get it on xboxhomebrew.store");
    }
    sub_771D0(dword_7BB1E8);
    sub_75E70();
}

void online_updateOpen(void) { click(); sub_79B70(ROOT, online_updatePage); }
void online_updateLabel(char *out) { sprintf(out, "Update to build %s", online_updateNew); }
