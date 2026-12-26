/* why did two games differ, and how fast was it? A small test of how this console calculates, sent to the other one, and a report that is
   written into the folder of the game when a level is over */
#include <stdio.h>
#include <string.h>
#include "game.h"
#include "online_session.h"
#include "online_state.h"

void *__stdcall CreateFileA(char *name, unsigned long access, unsigned long share, void *security, unsigned long how, unsigned long flags, void *other);
int   __stdcall WriteFile(void *file, void *data, unsigned long size, unsigned long *written, void *overlapped);
int   __stdcall CloseHandle(void *file);
extern int online_lengths[4], online_memoryFree, online_modelsAdded;
extern int online_trace[24][8], online_traced;
extern struct { int options, seed, started, count, log, command, unused, freePages, updates, slow, length; } online_replay;

OnlineDiffer online_differ[2] = { { 0 } };      /* the record of the update that differed: here, there */
char online_differText[128] = "";
char online_reportText[8192] = "";
static char *online_fields[16] = { "update", "ticks", "gameTick", "clock", "sync", "syncCalls", "local", "pads", "players", "props", "health", "seen", "chrs", "views", "mode", "streaming" };
static char *online_tests[ONLINE_TESTS] = { "root and division", "long division", "long root", "sine", "sine, long", "cosine", "arc tangent", "tangent", "logarithm", "to whole numbers", "control word", "control word of SSE", "big numbers", "sine by cosine" };

static unsigned int bits(float x) { return *(unsigned int *)&x; }

/* the same calculations everywhere; the results as one number for each kind */
void online_selfTest(unsigned int *out)
{
    unsigned int h[ONLINE_TESTS], mxcsr = 0, r = 12345;
    unsigned short control = 0;
    int i, whole;
    float x, y, z;
    double d;

    for (i = 0; i < ONLINE_TESTS; i++)
        h[i] = 1;
    for (i = 0; i < 2000; i++) {
        r = r * 214013 + 2531011;
        x = (float)(int)(r >> 8) * 0.0000123f + 0.001f;         /* 0.001 to 206 */
        r = r * 214013 + 2531011;
        y = (float)(int)(r >> 8) * 0.00000071f + 0.25f;
        __asm {
            sqrtss xmm0, x
            movss xmm1, y
            divss xmm1, xmm0
            movss z, xmm1
        }
        h[0] = online_mix(h[0], bits(z));
        __asm {
            fld dword ptr x
            fdiv dword ptr y
            fmul dword ptr x
            fstp qword ptr d
        }
        h[1] = online_mix(online_mix(h[1], ((unsigned int *)&d)[0]), ((unsigned int *)&d)[1]);
        __asm {
            fld dword ptr x
            fsqrt
            fstp qword ptr d
        }
        h[2] = online_mix(online_mix(h[2], ((unsigned int *)&d)[0]), ((unsigned int *)&d)[1]);
        __asm {
            fld dword ptr x
            fsin
            fst dword ptr z
            fstp qword ptr d
        }
        h[3] = online_mix(h[3], bits(z));
        h[4] = online_mix(online_mix(h[4], ((unsigned int *)&d)[0]), ((unsigned int *)&d)[1]);
        __asm {
            fld dword ptr x
            fcos
            fstp dword ptr z
        }
        h[5] = online_mix(h[5], bits(z));
        __asm {
            fld dword ptr x
            fld dword ptr y
            fpatan
            fstp dword ptr z
        }
        h[6] = online_mix(h[6], bits(z));
        __asm {
            fld dword ptr y
            fptan
            fstp ST(0)
            fstp dword ptr z
        }
        h[7] = online_mix(h[7], bits(z));
        __asm {
            fld1
            fld dword ptr x
            fyl2x
            fstp dword ptr z
        }
        h[8] = online_mix(h[8], bits(z));
        __asm {
            cvtss2si eax, x
            mov whole, eax
            fld dword ptr x
            fistp dword ptr r
        }
        h[9] = online_mix(online_mix(h[9], whole), r);
        whole = online_mix(i, 99);              /* 32 bits: more than the arithmetic keeps. xemu cuts them off first, unless hard_fpu = false */
        __asm {
            fild whole
            fmul dword ptr y
            fstp dword ptr z
        }
        h[12] = online_mix(h[12], bits(z));
        __asm {
            fld dword ptr x
            fsin
            fld dword ptr y
            fcos
            fmulp ST(1), ST(0)
            fstp dword ptr z
        }
        h[13] = online_mix(h[13], bits(z));
        r = online_mix(i, 77);
    }
    __asm {
        fnstcw control
        stmxcsr mxcsr
    }
    h[10] = control;
    h[11] = mxcsr & 0xFFC0;
    memcpy(out, h, sizeof(h));
}

/* names the values that differ */
void online_reportDiffer(void)
{
    unsigned int *a = (unsigned int *)&online_differ[0].record, *b = (unsigned int *)&online_differ[1].record;
    char *out = online_differText;
    int i;

    out += sprintf(out, "The games differ\nsince update %d:", online_session.differs);
    if (!online_differ[0].type || !online_differ[1].type)
        return;
    for (i = 1; i < 16; i++)
        if (a[i] != b[i] && out - online_differText < 90)
            out += sprintf(out, " %s", online_fields[i]);
}

void online_reportWrite(void)
{
    OnlineHello *me = &online_session.hello[online_session.slot], *other = &online_session.hello[1 - online_session.slot];
    unsigned int *a = (unsigned int *)&online_differ[0].record, *b = (unsigned int *)&online_differ[1].record;
    char *out = online_reportText;
    unsigned long written;
    void *file;
    int i;

    out += sprintf(out, "level %d, round %d, player %d, delay %d, direct %d, rtt %d ms\r\n", online_session.start.mission, online_session.round, online_session.slot + 1, online_session.delay,
                   online_np_is_direct(&online_netplayState, online_session.peer), online_np_rtt(&online_netplayState, online_session.peer));
    out += sprintf(out, "updates %d, slow %d, waited %d, longest wait %d ms, free pages %d\r\n", online_replay.updates, online_replay.slow, online_session.waits, online_session.longest, online_replay.freePages);
    out += sprintf(out, "updates of 1 tick %d, 2 ticks %d, 3 ticks %d\r\n", online_lengths[1], online_lengths[2], online_lengths[3]);
    out += sprintf(out, "memory of the level left %d KB, characters %d %d, models added %d\r\n", online_memoryFree / 1024, online_session.start.choice[0], online_session.start.choice[1], online_modelsAdded);
    out += sprintf(out, "screen: here %dx%d %d:%d, there %dx%d %d:%d\r\n", me->width, me->height, me->aspectX, me->aspectY, other->width, other->height, other->aspectX, other->aspectY);
    for (i = 0; i < ONLINE_TESTS; i++)
        out += sprintf(out, "%-20s %08x %08x%s\r\n", online_tests[i], me->tests[i], other->tests[i], me->tests[i] != other->tests[i] ? "  DIFFERENT" : "");
    out += sprintf(out, "lost %d, differs since update %d\r\n", online_session.lost, online_session.differs);
    if (online_differ[0].type)
        for (i = 0; i < 16; i++)
            out += sprintf(out, "%-10s %08x %08x%s\r\n", online_fields[i], a[i], online_differ[1].type ? b[i] : 0, a[i] != b[i] ? "  DIFFERENT" : "");
    if (online_differ[0].type && online_differ[1].type)
        for (i = 0; i < ONLINE_WORDS && out - online_reportText < sizeof(online_reportText) - 80; i++)
            if (online_differ[0].words[i] != online_differ[1].words[i]) {
                int part = i % (ONLINE_PLAYER + ONLINE_VIEW), view = part >= ONLINE_PLAYER;

                out += sprintf(out, "%s %d %03x  %08x %08x\r\n", view ? "view" : "player", i / (ONLINE_PLAYER + ONLINE_VIEW) + 1, view ? 0x27C + (part - ONLINE_PLAYER) * 4 : 0x70 + part * 4,
                               online_differ[0].words[i], online_differ[1].words[i]);
            }
    for (i = online_traced > 24 ? online_traced - 24 : 0; i < online_traced && out - online_reportText < sizeof(online_reportText) - 100; i++) {
        int *t = online_trace[i % 24];

        out += sprintf(out, "%s stage %d %08x %08x %08x %06x %06x %d\r\n", t[0] == 1 ? "start" : t[0] == 2 ? "next " : "other", t[1], t[2], t[3], t[4], t[5], t[6], t[7]);
    }
    file = CreateFileA("D:\\online_report.txt", 0x40000000, 0, 0, 2, 0x80, 0);
    if (file == (void *)-1)                     /* from a disc */
        return;
    WriteFile(file, online_reportText, out - online_reportText, &written, 0);
    CloseHandle(file);
}
