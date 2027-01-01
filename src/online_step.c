/* both consoles run the same updates: before each one they exchange what is pressed, and after it a checksum */
#include <string.h>
#include "game.h"
#include "../b/pad.h"
#include "online.h"
#include "online_session.h"
#include "online_state.h"
#include "online_loads.h"

#define DONE 3                                  /* message: I have run all updates of this round and know that you can too */
#define DIFFER 4                                /* message: OnlineDiffer */
#define RECORDS 16000
#define SCRIPT 1                                /* options for tests: a made-up player */
#define LOG    2                                /* keep a record of every update */
#define SHOTS  4                                /* deadly shots, a checkpoint and a restart from it: online_score.c */

extern Pad g_pads[4];
extern int dword_7497AC, dword_7B4FAC;
extern void *(__stdcall *online_kernel_165)(unsigned long);             /* MmAllocateContiguousMemory */
extern long  (__stdcall *online_kernel_181)(unsigned long *);           /* MmQueryStatistics */
unsigned long __stdcall online_GetTickCount(void);
void __stdcall Sleep(unsigned long time);
void sub_67450(int places);
extern int g_memLevelFree, online_memoryFree;
void randSeed(unsigned int seed), sub_65470(void);
void online_cleanStack(void);
void online_soundReset(int on), online_soundTick(int ticks);
void online_scorePad(Pad *pad, int index), online_scoreTest(int round, int update), online_bladePad(Pad *pad);

/* for tools/drive.py: the first 44 bytes are laid out as in online_replay.c */
struct {
    int options, seed, started, count;          /* 0x00 */
    Record *log;                                /* 0x10 */
    int command, unused;                        /* 0x14 1: host, 2: join with online_session.typed, as if chosen in the menu; 3: a level on one console is won */
    int freePages, updates, slow, length;       /* 0x1C */
    int finish;                                 /* 0x2C tests: the level is won after so many updates of it */
} online_replay = { 0, 1, 0, 0, 0, 0, 0, 0x7FFFFFFF, 0, 0, 0, 0 };
struct { int buttons, updates; } online_testPad[2] = { { 0, 0 }, { 0, 0 } };
static int online_testSecond = 0;               /* the second controller was used: it stays there */

#ifdef HUNT                                     /* online_hunt.c */
int  online_huntStart(int seed);
void online_huntInput(unsigned char *inputs, int size), online_huntKeep(int update), online_huntCaught(void);
#endif

static np_lockstep online_lock = { 0 };
static int online_on = 0;                       /* a level runs in step */
static int online_due = 0, online_stepped = 0;  /* the clock has ticked, so the next input is due; an update ran since its last check */
static int online_ahead = 0;                    /* the other console needs nothing more of this round */
static int online_clock = 0;
static int online_leaving = 0;
static int online_strength = 0;
static int online_padBefore[2] = { 0, 0 };
static int online_nextTicks = 1;                /* length of the next update: the longest that one of the two consoles needs */
static int online_behind = 0;                   /* ticks that went by here and were not played yet */
static int online_asked = 0;                    /* additional ticks in inputs of this console whose updates are still to come */
int online_lengths[4] = { 0 };                  /* updates by their length */
static Record online_recent[64] = { { 0 } };     /* the last records, by the number of the update */
static unsigned int online_recentWords[64][ONLINE_WORDS] = { { 0 } };
static Pad online_now[2] = { { 0 } }, online_raw[4] = { { 0 } };

/* tests: what was seen of every prop after each of the last 64 updates */
unsigned int *online_seenLog = 0;
#define SEEN 640

static void keepSeen(int update)
{
    unsigned int *out = online_seenLog + (update & 63) * SEEN * 4;
    int i;

    memset(out, 0, SEEN * 16);
    for (i = 0; i < SEEN && i < dword_7B4FAC; i++, out += 4) {
        if (g_props[i].flags & 0x80000000)
            continue;
        out[0] = g_props[i].modelNum | g_props[i].kind << 16;
        out[1] = g_props[i].unk00C;
        out[2] = g_props[i].room;
        out[3] = g_props[i].flags;
    }
}

static void keepWords(unsigned int *w)
{
    int i;

    for (i = 0; i < 2; i++, w += ONLINE_PLAYER + ONLINE_VIEW) {
        memcpy(w, (char *)&g_players[i] + 0x70, ONLINE_PLAYER * 4);
        if (g_players[i].view)
            memcpy(w + ONLINE_PLAYER, (char *)g_players[i].view + 0x27C, ONLINE_VIEW * 4);
    }
}

/* the games differ since this update: tells the other console what it was like here */
static void differs(int update)
{
    Record *mine = &online_recent[update & 63];

    if (online_differ[0].type)
        return;
#ifdef HUNT
    online_huntCaught();
#endif
    online_session.differs = update;
    if (mine->update == update) {
        online_differ[0].type = DIFFER;
        online_differ[0].record = *mine;
        memcpy(online_differ[0].words, online_recentWords[update & 63], sizeof(online_differ[0].words));
        online_np_send(&online_netplayState, online_session.peer, 1, &online_differ[0], sizeof(OnlineDiffer));
    }
    online_reportDiffer();
    online_sessionEnd(online_differText);
}

int online_stepMessage(np_event *event)
{
    unsigned int round;

    if (event->data[0] == DIFFER && event->size == sizeof(OnlineDiffer)) {
        memcpy(&online_differ[1], event->data, sizeof(OnlineDiffer));
        differs(online_differ[1].record.update);
        online_reportDiffer();
        return 1;
    }

    if (event->data[0] == DONE && event->size == 5) {
        memcpy(&round, event->data + 1, 4);
        if (round == online_lock.round)
            online_ahead = 1;
        return 1;
    }
    if (online_on && !event->reliable && event->size > 5 && event->data[0] == 0xFF) {
        memcpy(&round, event->data + 1, 4);
        if (round == online_lock.round + 1)
            online_ahead = 1;
    }
    return online_np_lockstep_receive(&online_lock, event);
}

static void send(void)
{
    online_hold();
    if (online_session.state == ONLINE_PLAYING && !online_session.lost)
        online_np_lockstep_send(&online_lock);
    online_release();
}

/* a round is over here; the other console may still need our last input */
void online_stepFinish(void)
{
    unsigned long start = online_GetTickCount(), sent = 0, now;
    unsigned char done[5];

    if (!online_on)
        return;
    while (!online_session.lost && !online_ahead && online_lock.taken < online_lock.tick && (now = online_GetTickCount()) - start < 10000) {
        online_sessionPoll();
        if (now - sent > 15) {
            send();
            sent = now;
        }
        Sleep(1);
    }
    online_hold();
    if (!online_session.lost) {
        done[0] = DONE;
        memcpy(done + 1, &online_lock.round, 4);
        online_np_send(&online_netplayState, online_session.peer, 1, done, 5);
    }
    online_on = 0;
    online_release();
    online_soundReset(0);
    online_loadReset(0);
}

void online_stepLevel(int level)
{
    int seed;

    online_hold();
    online_session.round++;
    online_session.delay = online_np_lockstep_delay(online_np_rtt(&online_netplayState, online_session.peer), 1000 / dword_4E8CEC);
    online_np_lockstep_start(&online_lock, &online_netplayState, online_session.peer, 11, online_session.delay, online_session.round);
    online_ahead = 0;
    online_due = 0;
    online_stepped = 0;
    online_leaving = 0;
    online_nextTicks = 1;
    online_behind = 0;
    online_asked = 0;
    memset(online_lengths, 0, sizeof(online_lengths));
    online_on = 1;
    online_release();
    memset(online_differ, 0, sizeof(online_differ));
    memset(online_recent, 0, sizeof(online_recent));
    memset(online_padBefore, 0, sizeof(online_padBefore));
    online_clock = 100000;
    online_soundReset(1);
    online_loadReset(1);
    seed = online_mix(online_session.start.seed, online_session.round);
#ifdef HUNT
    seed = online_huntStart(seed);
#endif
    byte_7DE49A = (seed & 0xFF) % 3;            /* drawn at random just before */
    randSeed(seed);
    if ((online_replay.options & LOG) && !online_replay.log)
        online_replay.log = online_kernel_165(RECORDS * sizeof(Record));
    if ((online_replay.options & LOG) && !online_seenLog)
        online_seenLog = online_kernel_165(64 * SEEN * 16);
}

/* A console that cannot draw 60 pictures a second plays longer updates instead, as the game always did, so that the game keeps its speed. Both
   consoles must play the same ones: each says with its input how long an update it needs, and the longer one counts for the update after that */
int online_ticks(int ticks)
{
    if (!online_on)
        return ticks;
    if (ticks > 1)
        online_replay.slow++;
    online_behind += ticks - online_nextTicks;
    if (online_behind > 4)
        online_behind = 4;
    if (online_behind < -4)
        online_behind = -4;
    return online_nextTicks;
}

/* the clock has counted the frame of an update that is over */
void online_updateEnd(void)
{
    unsigned long statistics[9];
    Record record;

    online_sceneTick();
    if (online_replay.command == 3) {
        online_replay.command = 0;
        dword_7DE45C |= 0x8000;
        sub_67450(0);
    }
    if (!online_on)
        return;
    online_cleanStack();
    online_clock += dword_4E7940;
    online_soundTick(dword_4E7944);
    dword_7497A8 = online_clock;
    dword_7497AC = online_clock;
    online_due = 1;
    if (online_session.lost && !online_leaving) {
        online_leaving = 1;
        online_loadReset(0);
        sub_65470();                            /* as from the pause menu */
    }
    if (!online_stepped)
        return;
    online_stepped = 0;
    if (online_replay.finish && (int)online_lock.tick == online_replay.finish) {        /* as action 88 of a level's script */
        dword_7DE45C |= 0x8000;
        sub_67450(0);
    }
    if (online_replay.options & SHOTS)
        online_scoreTest(online_session.round, online_lock.tick);
    online_stateRecord(&record, online_lock.tick);
    online_recent[record.update & 63] = record;
    keepWords(online_recentWords[record.update & 63]);
    if (online_seenLog)
        keepSeen(record.update);
#ifdef HUNT
    online_huntKeep(record.update);
#endif
    if (online_replay.log && online_replay.count < RECORDS)
        online_replay.log[online_replay.count++] = record;
    if (online_replay.updates++ % 64 == 0) {
        statistics[0] = sizeof(statistics);
        online_kernel_181(statistics);
        online_memoryFree = g_memLevelFree;
        if ((int)statistics[2] < online_replay.freePages)
            online_replay.freePages = statistics[2];
    }
    online_hold();
    online_np_lockstep_check(&online_lock, online_stateSum(&record));
    if (online_lock.desynced && !online_session.lost) {
        differs(online_lock.desync_tick + 1);
    }
    online_release();
}

static void pack(unsigned char *input, Pad *pad)
{
    int i;

    input[0] = pad->unk0C;
    input[1] = pad->unk0C >> 8;
    for (i = 0; i < 7; i++)
        input[2 + i] = pad->axis[i] ^ 0x80;     /* so that nothing pressed is all zeros */
}

static void unpack(Pad *pad, unsigned char *input)
{
    int i;

    pad->unk0C = input[0] | input[1] << 8;
    for (i = 0; i < 7; i++)
        pad->axis[i] = input[2 + i] ^ 0x80;
}

/* the input of both players for the next update: waits for the other console */
static void exchange(Pad *mine)
{
    unsigned char inputs[2][NP_LOCKSTEP_INPUT], input[NP_LOCKSTEP_INPUT];
    unsigned long start, sent, now;
    int i, ready, waited = 0;

    memset(input, 0, sizeof(input));
    pack(input, mine);
    i = online_behind - online_asked;
    input[9] = 1 + (i < 0 ? 0 : i > 2 ? 2 : i);
    online_asked += input[9] - 1;
    input[10] = online_loadSay();
    online_sessionPoll();
    online_np_lockstep_input(&online_lock, input);
    send();
    start = sent = online_GetTickCount();
    while (!(ready = online_np_lockstep_step(&online_lock, inputs)) && !online_session.lost) {
        waited = 1;
        Sleep(1);
        online_sessionPoll();
        now = online_GetTickCount();
        if (now - sent > 15) {
            send();
            sent = now;
        }
    }
    if (waited) {
        online_session.waits++;
        now = online_GetTickCount() - start;
        if ((int)now > online_session.longest)
            online_session.longest = now;
    }
    if (!ready) {                               /* the other one is gone: until the level is left */
        memset(inputs, 0, sizeof(inputs));
        memcpy(inputs[online_session.slot], input, sizeof(input));
    }
    if (ready && inputs[online_session.slot][9])        /* 0: the updates before the first input */
        online_asked -= inputs[online_session.slot][9] - 1;
#ifdef HUNT
    if (ready)
        online_huntInput(inputs[0], sizeof(inputs[0]));
#endif
    online_nextTicks = 1;
    for (i = 0; i < 2; i++) {
        unpack(&online_now[i], inputs[i]);
        online_loadHear(i, inputs[i][10]);
        if (inputs[i][9] > online_nextTicks)
            online_nextTicks = inputs[i][9] > 3 ? 3 : inputs[i][9];
    }
    online_lengths[online_nextTicks]++;
    online_stepped = ready;
}

/* a controller is about to be read, which also sets its rumble: that of this console's player */
void online_padStart(Pad *pad, int index)
{
    online_strength = pad->unk34;
    if (online_on)
        pad->unk34 = index == online_session.localPad ? g_pads[online_session.slot].unk34 : 0;
}

/* a controller was read. In a level the first two are the two players, wherever they are */
void online_padRead(Pad *pad, int index)
{
    int i;

    if (index == 1 && (online_testSecond || online_testPad[1].updates > 0) && !pad->present) {
        online_testSecond = 1;
        pad->present = 1;
        for (i = 0; i < 7; i++)
            pad->axis[i] = 128;
    }
    if (index < 2 && online_testPad[index].updates > 0) {
        online_testPad[index].updates--;
        pad->unk0C |= online_testPad[index].buttons;
        pad->buttons = pad->unk0C & ~pad->unk08;
        pad->buttonsPressed = pad->unk08 & ~pad->unk0C;
    }
    if (index == (online_on ? online_session.localPad : padGetMapping(0)))
        online_listHeld(pad->unk0C & 0x100);    /* BACK: the game has no use for it */
    if (index == 0 && !online_on)
        online_sessionPoll();
    if (!online_on) {
        online_bladePad(pad);
        online_scorePad(pad, index);
        return;
    }
    pad->unk34 = online_strength;
    online_raw[index] = *pad;
    if (index == 0 && online_due) {
        Pad mine = online_raw[online_session.localPad & 3];

        if (!mine.present)
            for (i = 0; i < 7; i++)
                mine.axis[i] = 128;
        if ((online_replay.options & SCRIPT) && (!online_replay.length || (int)online_lock.tick < online_replay.length))
            online_scriptPad(&mine, online_session.slot, online_lock.tick, online_replay.length, online_replay.seed);
        online_due = 0;
        exchange(&mine);
        online_cleanStack();
    }
    for (i = 0; i < 7; i++)
        pad->axis[i] = index < 2 ? online_now[index].axis[i] : 128;
    pad->present = index < 2;
    pad->unk08 = index < 2 ? online_padBefore[index] : 0;
    pad->unk0C = index < 2 ? online_now[index].unk0C : 0;
    if (index < 2)
        online_padBefore[index] = pad->unk0C;
    pad->buttons = pad->unk0C & ~pad->unk08;
    pad->buttonsPressed = pad->unk08 & ~pad->unk0C;
    online_scorePad(pad, index);
}

/* the picture of the loading screen, 60 times a second in a thread of its own */
void online_loadTick(void)
{
    online_sessionPoll();
}
