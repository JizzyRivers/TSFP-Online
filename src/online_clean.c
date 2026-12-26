/* memory that nobody has set: a real console has the dashboard's leftovers in it, xemu zeros. Both start with zeros here; JUNK: a copy for tests that has numbers there */
#include <string.h>
#include "online.h"

static void fill(unsigned int *at, unsigned int *end)
{
#ifdef JUNK
    unsigned int r = JUNK;

    for (; at < end; at++) {
        r = r * 214013 + 2531011;
        *at = 0x3F000000 + (r >> 8);            /* 0.5 to 2 and some */
    }
#else
    for (; at < end; at++)
        *at = 0;
#endif
}

/* all memory of the game, before anything is in it */
void online_cleanMemory(int base, int size) { fill((unsigned int *)base, (unsigned int *)(base + size)); }

/* the part of this thread's stack that is free now */
void online_cleanStack(void)
{
    unsigned int here, limit;

    __asm {
        mov eax, fs:[8]
        mov limit, eax
        mov here, esp
    }
    fill((unsigned int *)(limit + 64), (unsigned int *)(here - 512));
}
