/* co-op, on one console or two: what each player did in a story level, shown when it is won, until both have pressed A.
   The game counts kills as well, but it forgets them when a level goes on from a checkpoint, and it counts every bullet in a head. All of this is
   made from what both consoles have in common, so it is the same on both */
#include <stdio.h>
#include <string.h>
#include "actors.h"
#include "game.h"
#include "profile.h"
#include "../b/pad.h"
#include "text.h"
#include "draw.h"
#include "chrcalls.h"
#include "weapons.h"
#include "online_session.h"

#define A_BUTTON 0x80
#define SOONEST 1.0f                            /* seconds: who was still pressing buttons in the fight has not read it */
#define LONGEST 30.0f                           /* nobody waits forever for a player who has gone to the kitchen */
#define DARK 0.75f
#define PER_KILL 100
#define PER_HEADSHOT 50
#define WHITE  0x7F7F7F7F
#define QUIET  0x5F5F5F7F
#define YELLOW 0x7F6A107F

typedef struct Count { int kills, headshots; } Count;
Count online_scores[2] = { { 0, 0 } };
static Count online_scoresKept[2] = { { 0, 0 } };       /* at the last checkpoint */
static struct { Chr *chr; int tick; } online_scoreHead[2] = { { 0, 0 } };       /* whose head each player has just hit */
int online_scoreReady[2] = { 0, 0 };
static int online_scoreHeld[4] = { 0, 0, 0, 0 };        /* buttons that are down: only a new press counts */
int sub_64D10(void);                            /* a level of the story? */

/* the level is won and the scores are on the screen */
int online_scoreShown(void)
{
    return dword_7DE30C == 8 && (dword_7DE45C & 0x8000) && sub_64D10() && g_numPlayers == 2 && !(g_gameFlags & 0x4800000)
        && !(online_session.state == ONLINE_PLAYING && online_session.lost);
}

/* a stage begins; a checkpoint may bring the numbers back a moment later */
void online_scoreStart(void)
{
    memset(online_scores, 0, sizeof(online_scores));
    memset(online_scoreHead, 0, sizeof(online_scoreHead));
    online_scoreReady[0] = online_scoreReady[1] = 0;
}

void online_scoreKeep(void) { memcpy(online_scoresKept, online_scores, sizeof(online_scores)); }
void online_scoreBack(void) { memcpy(online_scores, online_scoresKept, sizeof(online_scores)); }

/* a shot; part: of the body. The kill, if it is one, comes in the same tick */
void online_scoreHit(Chr *who, Chr *chr, int part)
{
    if (who && who->index >= 0 && who->index < 2 && (part == 3 || part == 4)) {
        online_scoreHead[who->index].chr = chr;
        online_scoreHead[who->index].tick = dword_7DE318;
    }
}

void online_scoreKill(Chr *who, Chr *chr)
{
    int i;

    if (!who || who == chr || dword_7DE30C != 7 || !sub_64D10() || who->index < 0 || who->index > 1 || (chr->index >= 0 && chr->index < g_numPlayers))
        return;
    i = who->index;
    online_scores[i].kills++;
    if (online_scoreHead[i].chr == chr && online_scoreHead[i].tick == dword_7DE318)
        online_scores[i].headshots++;
}

void sub_B91F0(Damage *hit), sub_BB6C0(Damage *hit), sub_25EF80(int checkpoint), sub_653B0(int fromCheckpoint);

/* tests: this player hits the first enemy there is, in the head or the body, as his gun would */
static void shoot(int player, int part)
{
    Vec3 direction;
    Damage hit;
    int i;

    direction.x = direction.y = direction.z = 0.0f;
    for (i = g_numPlayers; i < dword_74C37C; i++) {
        Chr *chr = &g_chrs[i];

        if (!chr->prop || chr->prop->kind != 8 || !(chr->prop->flags & 0x10) || chr->prop->health <= 0.0f || (chr->flags24 & 8) || chr->team == g_chrs[player].team)
            continue;
        sub_B91F0(&hit);
        hit.target = chr->prop;
        hit.weapon = hit.attacker = g_players[player].prop;
        hit.type = 1;
        hit.unk44 = part;
        hit.amount = 1000.0f;
        hit.position = &chr->prop->pos;
        hit.direction = &direction;
        sub_BB6C0(&hit);
        return;
    }
}

/* to the first checkpoint, where three enemies are; a kill in the head, one in the body, the next checkpoint, and one kill that the restart takes back */
void online_scoreTest(int round, int update)
{
    if (round == 1 && update == 100)
        sub_25EF80(0);
    else if (round == 1 && update == 160)
        sub_653B0(1);
    else if (round == 2) {
        switch (update) {
        case 300: shoot(0, 3); break;
        case 330: shoot(1, 1); break;
        case 345: sub_25EF80(1); break;
        case 360: shoot(0, 1); break;
        case 600: sub_653B0(1); break;
        }
    }
}

static int points(int player) { return online_scores[player].kills * PER_KILL + online_scores[player].headshots * PER_HEADSHOT; }

/* how long the end of a won level lasts. The picture gets darker by the share of it that is over */
float online_scoreTime(float seconds)
{
    float now = dword_7DE300, most;

    if (!online_scoreShown())
        return seconds;
    if (now > LONGEST || (now > SOONEST && online_scoreReady[0] && online_scoreReady[1]))
        return now * 0.99f;
    most = now / DARK;
    return most > seconds / DARK ? most : seconds / DARK;
}

/* a controller was read: here it only goes on, the players stand still */
void online_scorePad(Pad *pad, int index)
{
    int i, pressed = pad->unk0C & ~online_scoreHeld[index];

    online_scoreHeld[index] = pad->unk0C;
    if (!online_scoreShown())
        return;
    for (i = 0; i < 2; i++)
        if (padGetMapping(i) == index && (pressed & A_BUTTON) && dword_7DE300 > SOONEST)
            online_scoreReady[i] = 1;
    for (i = 0; i < 7; i++)
        pad->axis[i] = 128;
    pad->unk0C = pad->unk08 = pad->buttons = pad->buttonsPressed = 0;
}

static char *online_scoreHeads[3] = { "Kills", "Headshots", "Score" };

static char *nameOf(int player)
{
    if (online_session.state == ONLINE_PLAYING)
        return online_nameOf(player);
    if (g_playerSlots[player].info && g_playerSlots[player].info->name[0])
        return g_playerSlots[player].info->name;
    return player ? "Player 2" : "Player 1";
}

static void left(float x, float y, char *text, int colour) { sub_42130(x, y, text, colour, 0x0000005F); }
static void right(float x, float y, char *text, int colour) { left(x - textWidth(text), y, text, colour); }

/* over the complete picture */
void online_scoreDraw(void)
{
    char text[40];
    float x[4], y, high, width, edge;
    int i, j, style, filter, blend, align, colour, value[3];

    if (!online_scoreShown())
        return;
    style = textSetFont(22);
    filter = sub_19D70(1);
    blend = sub_19650(0);
    align = dword_7E7260;
    dword_7E7260 = 0;
    high = flt_7E7264;
    width = dword_4E8CF0 * 0.8f;
    edge = (dword_4E8CF0 - width) * 0.5f;
    x[0] = edge + width * 0.04f;
    x[1] = edge + width * 0.53f;
    x[2] = edge + width * 0.78f;
    x[3] = edge + width * 0.96f;
    y = (dword_4E8CF4 - high * 9.0f) * 0.5f;
    sub_1EFB0((int)edge, (int)y, (int)(edge + width), (int)(y + high * 9.0f), 90);
    y += high * 0.5f;
    left(x[0], y, "Level complete", YELLOW);
    for (j = 0; j < 3; j++)
        right(x[j + 1], y, online_scoreHeads[j], QUIET);
    y += high * 1.5f;
    for (i = 0; i < 2; i++) {
        colour = points(i) > points(1 - i) ? YELLOW : WHITE;
        value[0] = online_scores[i].kills;
        value[1] = online_scores[i].headshots;
        value[2] = points(i);
        sprintf(text, "%d.  %.31s", i + 1, nameOf(i));
        left(x[0], y, text, colour);
        for (j = 0; j < 3; j++) {
            sprintf(text, "%d", value[j]);
            right(x[j + 1], y, text, colour);
        }
        left(x[0], y + high, sub_3D7B0(dword_53A3C8[byte_7DE414[i]].name), QUIET);
        if (online_scoreReady[i])
            right(x[3], y + high, "ready", QUIET);
        y += high * 2.5f;
    }
    left(x[0], y, "Press A to go on", QUIET);
    dword_7E7260 = align;
    sub_19650(blend);
    sub_19D70(filter);
    textSetFont(style);
}
