/* checksums of the state of a level: online_state.h */
#include "actors.h"
#include "game.h"
#include "../b/pad.h"
#include "online_state.h"

extern Pad g_pads[4];
extern int dword_7497C8, dword_6D60F0, dword_7DE30C, dword_7087A8;
extern unsigned int dword_7497CC;
extern unsigned __int64 qword_4E7950;
extern int dword_7B4FAC;                        /* entries of g_props in use or used once */

unsigned int online_mix(unsigned int h, unsigned int v)
{
    h ^= v;
    h *= 0x01000193;
    return h ^ (h >> 15);
}

static unsigned int mixAll(unsigned int h, void *p, int size)
{
    unsigned int *w = p;
    int i;

    for (i = 0; i < size / 4; i++)
        h = online_mix(h, w[i]);
    return h;
}

void online_stateRecord(Record *r, int update)
{
    unsigned int h, health, seen, chrs;
    int i, j;

    r->update = update;
    r->ticks = dword_4E7944;
    r->gameTick = dword_7DE318;
    r->clock = dword_7497A8;
    r->sync = (unsigned int)qword_4E7950 ^ (unsigned int)(qword_4E7950 >> 32);
    r->syncCalls = dword_7497C8;
    r->local = dword_7497CC;
    h = 1;
    for (i = 0; i < 2; i++)
        h = mixAll(h, &g_pads[i].unk08, 44);
    r->pads = h;
    h = 1;
    for (i = 0; i < g_numPlayers; i++) {
        Player *p = &g_players[i];

        h = mixAll(h, &p->unk070, 0x58);
        if (p->prop)
            h = mixAll(mixAll(h, &p->prop->pos, 16), &p->prop->health, 4);
    }
    r->players = h;
    h = health = seen = chrs = 1;
    for (i = 0; i < dword_7B4FAC; i++) {
        Prop *p = &g_props[i];

        if (p->flags & 0x80000000)
            continue;
        h = mixAll(mixAll(online_mix(h, p->id), &p->pos, 16), &p->velocity, 12);
        health = mixAll(online_mix(online_mix(health, p->roomNum), p->flags018), &p->health, 4);
        seen = online_mix(online_mix(online_mix(seen, p->unk00C), p->room), p->flags);
        if (p->kind == 8 && p->chr) {
            chrs = online_mix(online_mix(mixAll(chrs, &p->chr->unkB3C, 4), p->chr->node), p->chr->state);
            chrs = mixAll(chrs, &p->chr->armour, 4);
        }
    }
    r->props = h;
    r->health = health;
    r->seen = seen;
    r->chrs = chrs;
    h = 1;
    for (j = 0; j < g_numViews; j++) {
        h = mixAll(h, &g_views[j].camera, sizeof(g_views[j].camera));
        h = mixAll(h, g_views[j].roomVisible, sizeof(g_views[j].roomVisible));
    }
    r->views = h;
    r->mode = dword_7DE30C | dword_6D60F0 << 8 | g_numViews << 16;
    r->streaming = dword_7087A8;
}

unsigned int online_stateSum(Record *r) { return mixAll(1, r, sizeof(Record)); }

/* a number that depends on these alone */
static unsigned int scripted(int seed, int part, int player, int what)
{
    unsigned int h = online_mix(online_mix(online_mix(online_mix(0x811C9DC5, seed), part), player), what);

    return online_mix(h, h >> 7) >> 8;
}

static const int online_buttons[12] = { 0x800, 0x800, 0x800, 0x400, 0x80, 0x20, 0x10, 0x40, 0x4000, 0x8000, 4, 1 };

/* what a made-up player presses in update n; after `length` updates nothing, 0 = no end */
void online_scriptPad(Pad *pad, int player, int n, int length, int seed)
{
    int part = n / 40, i;

    pad->unk0C = 0;
    if (!length || n < length) {
        for (i = 0; i < 12; i++)                /* each in one part of six, for half of it */
            if (scripted(seed, part, player, i) % 6 == 0 && n % 40 < 20)
                pad->unk0C |= online_buttons[i];
        pad->axis[1] = 1 + scripted(seed, part, player, 20) % 255;
        pad->axis[2] = scripted(seed, part / 3, player, 21) % 4 ? 255 : 1;
        pad->axis[3] = scripted(seed, part, player, 22) % 3 ? 128 : 1 + scripted(seed, part, player, 23) % 255;
        pad->axis[4] = scripted(seed, part, player, 24) % 4 ? 128 : 64 + scripted(seed, part, player, 25) % 128;
        pad->axis[5] = pad->unk0C & 0x400 ? 255 : 128;
        pad->axis[6] = pad->unk0C & 0x800 ? 255 : 128;
    } else
        for (i = 1; i < 7; i++)
            pad->axis[i] = 128;
}
