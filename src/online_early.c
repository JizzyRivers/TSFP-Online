/* only in the early build for a real console: "Online Co-op" in the main menu switches the whole-screen view on and off, and its box shows
   how fast the last level for two was. A second controller that is not there is made up; BLACK held: the first one's buttons go to it */
#include <stdio.h>
#include "actors.h"
#include "game.h"
#include "../b/pad.h"
#include "online.h"

extern struct { int on, local; } online_view;
extern int dword_4E8CEC;
void sub_71730(void *item, int help);
int gameIsPaused(void);

#define BLACK 0x4000
#define COUNTED 4                               /* frames of an update: 1, 2, 3 or more */

typedef struct Speed { int updates, frames, count[COUNTED]; } Speed;
Speed online_speed[2] = { { 0 }, { 0 } };       /* split screen, whole screen */
char online_text[512] = "?";
struct { int buttons, updates; } online_testPad = { 0, 0 };     /* for tools/drive.py */
static int online_padHeld = 0, online_padBefore = 0;
static int online_begun = 0;

int online_ticks(int ticks)
{
    Speed *s = &online_speed[online_view.on != 0];

    if (byte_7DE455 == 10 && g_numPlayers == 2 && dword_79094C <= 100 && !(g_gameFlags & 0x60000000) && dword_7DE318 > 120 && !gameIsPaused()) {
        s->updates++;
        s->frames += ticks;
        s->count[ticks < COUNTED ? ticks : COUNTED - 1]++;
    }
    return ticks;
}

void online_updateEnd(void) {}

void online_padHook(Pad *pad, int index)
{
    int i;

    if (!online_begun) {                        /* on from the start: the first menu wants the second controller */
        online_begun = 1;
        online_view.on = 1;
    }
    if (index == 0 && online_testPad.updates > 0) {
        online_testPad.updates--;
        pad->unk0C |= online_testPad.buttons;
        pad->buttons = pad->unk0C & ~pad->unk08;
        pad->buttonsPressed = pad->unk08 & ~pad->unk0C;
    }
    if (index > 1)
        return;
    if (index == 0) {
        online_padHeld = 0;
        if (pad->unk0C & BLACK) {
            online_padHeld = pad->unk0C & ~BLACK;
            pad->unk0C &= BLACK;
        }
    } else {
        if (pad->present)
            return;
        pad->present = 1;
        for (i = 0; i < 7; i++)
            pad->axis[i] = 128;
        pad->unk08 = online_padBefore;
        pad->unk0C = online_padHeld;
        online_padBefore = pad->unk0C;
    }
    pad->buttons = pad->unk0C & ~pad->unk08;
    pad->buttonsPressed = pad->unk08 & ~pad->unk0C;
}

void online_menuItem(void)
{
    sub_79D60("Online Co-op", ONLINE_ITEM, 0x30000, 0.0f, 0, 0);
    sub_71730(sub_71630(), (int)"Test build: whole screen view on or off");
}

static int line(char *out, char *name, Speed *s)
{
    int tenths, slow;

    if (!s->updates)
        return sprintf(out, "%s: not played yet\n", name);
    tenths = (int)((float)s->updates * dword_4E8CEC * 10.0f / s->frames);
    slow = (int)((float)(s->updates - s->count[1]) * 1000.0f / s->updates);
    return sprintf(out, "%s: %d.%d fps, %d.%d%% slow\n", name, tenths / 10, tenths % 10, slow / 10, slow % 10);
}

void online_menuChosen(Menu *menu)
{
    char *out = online_text;

    online_view.on = !online_view.on;
    out += sprintf(out, "Whole screen view is now %s.\nStart STORY for two players to try it.\n\n", online_view.on ? "ON" : "OFF");
    out += line(out, "Whole screen", &online_speed[1]);
    line(out, "Split screen", &online_speed[0]);
    sub_7A270(menu, online_text, 0);
}
