/* while BACK is held in a level or a scene: who is playing, as whom, and how far away. It only draws, on this console, so the game stays the same */
#include <stdio.h>
#include "game.h"
#include "text.h"
#include "draw.h"
#include "online_session.h"

#define WHITE  0x7F7F7F7F
#define QUIET  0x5F5F5F7F
#define GREEN  0x307F307F
#define YELLOW 0x7F6A107F
#define RED    0x7F20207F
unsigned long __stdcall online_GetTickCount(void);
extern void (*online_viewAfter)(void);          /* online_view.c: the picture is complete */

static int online_listOn = 0, online_listPing = 0;
static unsigned long online_listTime = 0;       /* when the ping was asked for: it stays for half a second, so that it can be read */

static void line(float x, float y, char *text, int colour) { sub_42130(x, y, text, colour, 0x0000005F); }

static void draw(void)
{
    char name[2][32], ping[2][32], *character[2];
    float width[3], w, x, y, gap, high;
    int i, style, filter, blend, align, colour;
    unsigned long now = online_GetTickCount();

    if (!online_listOn || online_session.state != ONLINE_PLAYING || online_session.lost || dword_79094C > 100)
        return;
    if (now - online_listTime > 500) {
        online_listTime = now;
        online_listPing = online_ping();
    }
    style = textSetFont(22);
    filter = sub_19D70(1);
    blend = sub_19650(0);
    align = dword_7E7260;
    dword_7E7260 = 0;
    width[0] = width[1] = width[2] = 0.0f;
    for (i = 0; i < 2; i++) {
        sprintf(name[i], "%d.  %s", i + 1, online_nameOf(i));
        character[i] = online_characterOf(i);
        if (i == online_session.slot)
            sprintf(ping[i], "you");
        else
            sprintf(ping[i], "%d ms, %s", online_listPing, online_isDirect() ? "direct" : "relay");
        w = textWidth(name[i]);
        width[0] = w > width[0] ? w : width[0];
        w = textWidth(character[i]);
        width[1] = w > width[1] ? w : width[1];
        w = textWidth(ping[i]);
        width[2] = w > width[2] ? w : width[2];
    }
    gap = dword_4E8CF0 * 0.03f;
    high = flt_7E7264;
    w = width[0] + width[1] + width[2] + gap * 4.0f;
    x = (dword_4E8CF0 - w) * 0.5f;
    y = dword_4E8CF4 * 0.08f;
    sub_1EFB0((int)x, (int)y, (int)(x + w), (int)(y + high * 3.0f), 70);
    x += gap;
    y += high * 0.5f;
    for (i = 0; i < 2; i++) {
        colour = i == online_session.slot ? QUIET : online_listPing < 80 ? GREEN : online_listPing < 150 ? YELLOW : RED;
        line(x, y, name[i], WHITE);
        line(x + width[0] + gap, y, character[i], QUIET);
        line(x + width[0] + width[1] + gap * 2.0f, y, ping[i], colour);
        y += high;
    }
    dword_7E7260 = align;
    sub_19650(blend);
    sub_19D70(filter);
    textSetFont(style);
}

int online_listShown(void) { return online_listOn && online_session.state == ONLINE_PLAYING && dword_79094C <= 100; }

void online_listHeld(int held)
{
    online_listOn = held != 0;
    online_viewAfter = draw;
}
