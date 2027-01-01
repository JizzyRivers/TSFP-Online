/* each console shows only its own player, on the whole screen.
   Drawing changes the game: it marks which props were seen, places their animations, and so on, and the next update reads that. So every console
   goes through the drawing of both views, in the same order, as in the split screen; but nothing of the other player's gets onto the screen,
   because the rectangle in which is drawn shrinks to one pixel. Both views have the size of the whole screen everywhere, and while the picture is
   drawn the game believes that there is one player on this console */
#include "actors.h"
#include "game.h"
#include "draw.h"
#include "../a/prims.h"

void sub_1A010(int left, int top, int right, int bottom);
int sub_1CDAE0(void);

struct {
    int on;                                     /* 0x00 */
    int local;                                  /* 0x04 the player of this console, 0 or 1 */
    int drawing;                                /* 0x08 the picture is being drawn */
    int player;                                 /* 0x0C the one whose view is drawn */
    int shown;                                  /* 0x10 the one whose view is seen */
    int hidden;                                 /* 0x14 what is drawn now must not be seen */
    int texture;                                /* 0x18 it goes into a texture: that is allowed */
} online_view = { 0, 0, 0, 0, 0, 0, 0 };

void (*online_viewAfter)(void) = 0;             /* draws over the complete picture; it must not change anything of the game */

/* a story level for two? */
int online_viewWhole(void)
{
    return online_view.on && byte_7DE455 == 10 && g_numPlayers == 2 && dword_79094C <= 100;
}

static void hide(int hidden)
{
    online_view.hidden = hidden;
    unk_55FA00.unkDC = -1;                      /* so that the rectangle is set even when it is the same */
    sub_1A010(0, 0, dword_4E8CF0, dword_4E8CF4);
}

static void setPlayer(int player)
{
    online_view.player = player;
    dword_7B0C7C = &g_players[player];
    dword_7B0CC0 = dword_7B0C7C->view;
}

/* all is moved; the picture is next */
void online_viewBegin(void)
{
    PlayerView *mine, *other;

    if (!online_viewWhole() || (g_gameFlags & 0x20000000) || !g_players)
        return;
    online_view.shown = online_view.local;
    mine = g_players[online_view.local].view;
    other = g_players[1 - online_view.local].view;
    if (other && (other->flags & 1) && !(mine && (mine->flags & 1)))
        online_view.shown = 1 - online_view.local;      /* the game shows both players the same: a flight through the level, a scene */
    online_view.drawing = 1;
    setPlayer(online_view.shown);
}

/* how often is something drawn that each player has? */
int online_viewPasses(void) { return online_view.drawing ? 2 : sub_1CDAE0(); }

void online_viewPass(int player)
{
    if (!online_view.drawing)
        return;
    setPlayer(player);
    hide(player != online_view.shown);
}

void online_viewPassesOver(void)
{
    if (!online_view.drawing)
        return;
    setPlayer(online_view.shown);
    hide(0);
}

void online_scoreDraw(void), online_friendsFrame(void), online_updateFrame(void), online_bladeDraw(void);

void online_viewEnd(void)
{
    online_scoreDraw();
    if (online_viewAfter)
        online_viewAfter();
    online_updateFrame();
    online_friendsFrame();
    online_bladeDraw();
    if (!online_view.drawing)
        return;
    online_view.drawing = 0;
    setPlayer(0);
}

/* how many players has this console, and which; else: what the game says */
int online_viewCount(int count) { return online_view.drawing ? 1 : count; }
int online_viewPlayer(int local, int player) { return online_view.drawing ? online_view.player : player; }

/* where is drawn from now on: a texture, or -1 and below the screen; only -2 is a texture as well */
void online_viewTarget(int target)
{
    online_view.texture = target >= 0 || target == -2;
    if (online_view.hidden)
        unk_55FA00.unkDC = -1;
}

int online_viewHidden(void) { return online_view.hidden && !online_view.texture; }

/* the rectangle in which is drawn: left, top, right, bottom */
void online_viewClip(int *rect)
{
    if (online_viewHidden()) {
        rect[0] = 0;
        rect[1] = 0;
        rect[2] = 1;
        rect[3] = 1;
    }
}
