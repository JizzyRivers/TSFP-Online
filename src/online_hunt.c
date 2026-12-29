/* only in the build "hunt": two games differed, which prop was it? Keeps a number for every prop after each of the last updates, what all props were like when the
   difference was found, and everything that was pressed since the level began. tools/hunt.py reads it from both consoles; with online_huntPlay the same level can be played again */
#include <string.h>
#include "actors.h"
#include "game.h"
#include "level.h"
#include "online_state.h"

#define PROPS 640
#define KEPT 32
#define UPDATES 9000
#define INPUT 11

extern int dword_7B4FAC;

struct { int seed, updates, caught, props, last; } online_hunt = { 0 };       /* caught: the update after which the difference was found; last: the newest one in the ring */
int online_huntPlay = 0;                        /* set by the test before the level: what was written into online_huntInputs is pressed, for so many updates */
int online_huntSeed = 0;                        /* goes with it */
unsigned int online_huntRing[KEPT][PROPS] = { { 0 } };
struct { unsigned int id; int name, model, kind; float pos[3]; int roomNum, room, flags018, flags, seen; float health; int unk01C; } online_huntProps[PROPS] = { { 0 } };
unsigned char online_huntInputs[UPDATES][2][INPUT] = { { { 0 } } };

int online_huntScene = 0;                       /* set by the test: the first scene inside the level begins after so many updates */
int online_huntWhich = 0;                       /* which of the scenes of the level */
int online_huntHold = 0;                        /* set by the test: every piece from the disc comes so many milliseconds later */
int online_huntSeen[4] = { 0 };                 /* the scene: its number, the update in which it was asked for, in which it began and was over */
unsigned long __stdcall online_GetTickCount(void);
extern Action *dword_78CD90;
int  sub_66560(void), igcsGetId(int igcs), sub_61E90(int id, int now), sub_61CB0(int id);
void sub_23E930(int igcs), sub_2378D0(int name);
extern int dword_75CCA8;

/* is the next piece from the disc held back? */
int online_discHeld(void)
{
    static unsigned long online_held = 0;

    if (!online_huntHold)
        return 0;
    if (!online_held)
        online_held = online_GetTickCount();
    if ((int)(online_GetTickCount() - online_held) < online_huntHold)
        return 1;
    online_held = 0;
    return 0;
}

/* in the part of an update that runs the level's script */
void online_huntSceneTick(void)
{
    int i, which = online_huntWhich, update = online_hunt.updates;

    if (online_huntScene && update >= online_huntScene && !online_huntSeen[2])        /* as sub_237E70 does it with an action of this kind */
        for (i = 0; i < dword_75CCA8; i++)
            if (dword_78CD90[i].def->kind == 24 && which-- == 0) {
                int n = dword_78CD90[i].def->unk18, id = igcsGetId(n);

                if (sub_66560() != id) {
                    if (!sub_61E90(id, 0))      /* another one is on its way: later */
                        break;
                    sub_23E930(n);
                    online_huntSeen[0] = n;
                    online_huntSeen[1] = update;
                } else if (!sub_61CB0(id)) {
                    int name = dword_78CD90[i].def->name;       /* others may have the same */

                    dword_78CD90[i].def->name = 'HUNT';
                    sub_2378D0('HUNT');
                    dword_78CD90[i].def->name = name;
                    sub_2378D0('SFX1');         /* its sound, by which it goes on */
                }
                break;
            }
    if (online_huntSeen[1] && dword_70E164 && !online_huntSeen[2])
        online_huntSeen[2] = update;
    if (online_huntSeen[2] && !dword_70E164 && !online_huntSeen[3])
        online_huntSeen[3] = update;
}

int online_huntStart(int seed)
{
    if (online_huntPlay && online_huntSeed)
        seed = online_huntSeed;
    memset(&online_hunt, 0, sizeof(online_hunt));
    online_hunt.seed = seed;
    return seed;
}

/* what both press in the next update */
void online_huntInput(unsigned char *inputs, int size)
{
    int i, n = online_hunt.updates;

    if (n >= UPDATES)
        return;
    for (i = 0; i < 2; i++)
        if (n < online_huntPlay)
            memcpy(inputs + i * size, online_huntInputs[n][i], INPUT);
        else
            memcpy(online_huntInputs[n][i], inputs + i * size, INPUT);
    online_hunt.updates++;
}

/* an update is over */
void online_huntKeep(int update)
{
    unsigned int *out = online_huntRing[update & (KEPT - 1)], h;
    int i;

    if (online_hunt.caught)
        return;
    memset(out, 0, sizeof(online_huntRing[0]));
    online_hunt.last = update;
    for (i = 0; i < PROPS && i < dword_7B4FAC; i++) {
        Prop *p = &g_props[i];

        if (p->flags & 0x80000000)
            continue;
        h = online_mix(online_mix(online_mix(p->id, *(unsigned int *)&p->pos.x), *(unsigned int *)&p->pos.y), *(unsigned int *)&p->pos.z);
        h = online_mix(online_mix(online_mix(h, p->roomNum), p->flags018), *(unsigned int *)&p->health);
        out[i] = online_mix(online_mix(online_mix(h, p->unk00C), p->room), p->flags);
    }
}

void online_huntCaught(void)
{
    int i;

    if (online_hunt.caught)
        return;
    online_hunt.caught = online_hunt.last;
    online_hunt.props = dword_7B4FAC;
    memset(online_huntProps, 0, sizeof(online_huntProps));
    for (i = 0; i < PROPS && i < dword_7B4FAC; i++) {
        Prop *p = &g_props[i];

        online_huntProps[i].id = p->id;
        online_huntProps[i].name = p->name;
        online_huntProps[i].model = p->modelNum;
        online_huntProps[i].kind = p->kind;
        memcpy(online_huntProps[i].pos, &p->pos, 12);
        online_huntProps[i].roomNum = p->roomNum;
        online_huntProps[i].room = p->room;
        online_huntProps[i].flags018 = p->flags018;
        online_huntProps[i].flags = p->flags;
        online_huntProps[i].seen = p->unk00C;
        online_huntProps[i].health = p->health;
        online_huntProps[i].unk01C = p->unk01C;
    }
}
