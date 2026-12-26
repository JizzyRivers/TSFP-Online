/* only in test builds: is the game the same twice? From the start of a story level for two players both controllers follow a script that depends
   on nothing but the number of the update, and after each update checksums of the state go to a log, which tools/replay.py reads and compares */
#include "actors.h"
#include "game.h"
#include "../b/pad.h"
#include "online.h"
#include "online_state.h"

extern int dword_7497AC;
void randSeed(unsigned int seed);
void sub_25EF80(int checkpoint), sub_653B0(int fromCheckpoint);
void online_soundReset(int on), online_soundTick(int ticks);

extern void *(__stdcall *online_kernel_165)(unsigned long);             /* MmAllocateContiguousMemory */
extern long  (__stdcall *online_kernel_181)(unsigned long *);           /* MmQueryStatistics */

#define ONE_TICK 1                              /* one tick for each update */
#define CLOCK    2                              /* the count of frames advances with the updates */
#define SEED     4                              /* the random generators start anew with the level */
#define SOUNDS   8                              /* the ends of sounds are counted, not asked for: online_sound.c */
#define DISTURB  16                             /* a bad console: updates and the disc are held up at random, differently each time */
#define RECORDS  16000

struct {
    int options, seed, started, count;          /* 0x00 set by the test before the level; then the state */
    Record *log;                                /* 0x10 */
    int stopAt, unused;                        /* 0x14 waits in front of this update, so that memory can be compared */
    int freePages;                              /* 0x1C the fewest there were */
    int updates, slow;                          /* 0x20 slow: updates that took longer than one frame */
    int length;                                 /* 0x28 of the script, 0 = no end */
    int heldUpdates, heldReads;                 /* 0x2C by DISTURB */
    int checkpointAt, restartAt, levels;        /* 0x34 updates for a checkpoint and for a restart from it, 0 = none; 0x3C levels begun */
} online_replay = { ONE_TICK | CLOCK | SEED | SOUNDS, 1, 0, 0, 0, -1, 0, 0x7FFFFFFF, 0, 0, 0, 0, 0, 0, 0, 0 };
static int online_clock = 0;

/* the cycles of the processor / 1024: about 716 in a millisecond */
static unsigned int cycles(void)
{
    unsigned int a, d;

    __asm {
        rdtsc
        mov a, eax
        mov d, edx
    }
    return a >> 10 | d << 22;
}
#define MS 716

static unsigned int online_chance = 0;

/* not the same in two runs: from the cycle counter */
static unsigned int chance(void)
{
    online_chance = (online_chance ^ cycles()) * 1664525 + 1013904223;
    return online_chance >> 12;
}

static unsigned int online_readStart = 0, online_readHold = 0;

/* is the next piece from the disc held back? */
int online_discHeld(void)
{
    if (!(online_replay.options & DISTURB))
        return 0;
    if (!online_readHold) {
        online_readStart = cycles();
        online_readHold = 1 + chance() % (250 * MS);
        online_replay.heldReads++;
    }
    if (cycles() - online_readStart < online_readHold)
        return 1;
    online_readHold = 0;
    return 0;
}

/* one update in eight takes up to 60 ms longer */
static void holdUpdate(void)
{
    unsigned int start = cycles(), hold;

    if (chance() % 8)
        return;
    hold = chance() % (60 * MS);
    online_replay.heldUpdates++;
    while (cycles() - start < hold)
        ;
}

static int isLevel(void)
{
    return byte_7DE455 == 10 && g_numPlayers == 2 && !(g_gameFlags & 0x20000000);
}

/* a level begins, or begins again from a checkpoint */
void online_levelStart(void)
{
    if (!isLevel())
        return;
    online_replay.levels++;
    if (online_replay.started) {                /* again: all goes on, but the sounds have stopped */
        online_soundReset(online_replay.options & SOUNDS);
        return;
    }
    if (!online_replay.log)
        online_replay.log = online_kernel_165(RECORDS * sizeof(Record));
    online_replay.started = 1;
    online_replay.count = 0;
    online_replay.updates = 0;
    online_clock = 100000;
    online_soundReset(online_replay.options & SOUNDS);
    if (online_replay.options & SEED)
        randSeed(online_replay.seed);
}

/* how many ticks this update has */
int online_ticks(int ticks)
{
    if (!online_replay.started)
        return ticks;
    if (ticks > 1)
        online_replay.slow++;
    return online_replay.options & ONE_TICK ? 1 : ticks;
}

struct { int buttons, updates; } online_testPad[2] = { { 0, 0 }, { 0, 0 } };

static int online_padBefore = 0;                /* what the second controller held in the last update */

void online_padHook(Pad *pad, int index)
{
    if (index > 1)
        return;
    if (index == 1 && !pad->present) {          /* the second controller is not there: it is made up */
        int i;

        pad->present = 1;
        for (i = 0; i < 7; i++)
            pad->axis[i] = 128;
        pad->unk0C = 0;
    }
    if (index == 1) {
        pad->unk08 = online_padBefore;          /* the game forgets it when no controller is there */
        pad->unk0C = 0;
    }
    if (online_replay.started && isLevel())
        online_scriptPad(pad, index, online_replay.updates, online_replay.length, online_replay.seed);
    if (online_testPad[index].updates > 0) {
        online_testPad[index].updates--;
        pad->unk0C |= online_testPad[index].buttons;
    }
    if (index == 1)
        online_padBefore = pad->unk0C;
    pad->buttons = pad->unk0C & ~pad->unk08;
    pad->buttonsPressed = pad->unk08 & ~pad->unk0C;
}

/* the clock has counted the frames of an update that is over */
void online_updateEnd(void)
{
    unsigned long statistics[9];

    if (!online_replay.started)
        return;
    online_clock += dword_4E7940;
    online_soundTick(dword_4E7944);
    if (online_replay.options & CLOCK) {
        dword_7497A8 = online_clock;
        dword_7497AC = online_clock;
    }
    if (!isLevel() || dword_79094C > 100)
        return;
    if (online_replay.log && online_replay.count < RECORDS)
        online_stateRecord(&online_replay.log[online_replay.count++], online_replay.updates);
    if (online_replay.updates % 64 == 0) {
        statistics[0] = sizeof(statistics);
        online_kernel_181(statistics);
        if ((int)statistics[2] < online_replay.freePages)
            online_replay.freePages = statistics[2];
    }
    if (online_replay.options & DISTURB)
        holdUpdate();
    if (online_replay.checkpointAt && online_replay.updates == online_replay.checkpointAt)
        sub_25EF80(0);
    if (online_replay.restartAt && online_replay.updates == online_replay.restartAt)
        sub_653B0(1);
    online_replay.updates++;
    while (online_replay.updates == *(volatile int *)&online_replay.stopAt)
        ;
}
