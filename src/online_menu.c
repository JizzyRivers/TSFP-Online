/* the line "Online Co-op" of the main menu, and the box it opens for now: how much memory is free */
#include <stdio.h>
#include "online.h"

/* the kernel's functions, reached through the game's own imports (build.py gives online_kernel_N its place) */
typedef struct MemoryStatistics {
    unsigned long length, totalPages, availablePages, committedBytes, reservedBytes, cachePages, poolPages, stackPages, imagePages;
} MemoryStatistics;
extern long  (__stdcall *online_kernel_181)(MemoryStatistics *);        /* MmQueryStatistics */
extern void *(__stdcall *online_kernel_165)(unsigned long);             /* MmAllocateContiguousMemory */
extern void  (__stdcall *online_kernel_171)(void *);                    /* MmFreeContiguousMemory */

typedef struct OnlineMemory { unsigned long total, freeNow, largest, freeAfter; } OnlineMemory;     /* bytes */
OnlineMemory online_memory = { 1 };
void sub_71730(void *item, int help);             /* help line of an item */

char online_text[256] = "?";

static unsigned long freeBytes(void)
{
    MemoryStatistics s;

    s.length = sizeof(s);
    s.availablePages = 0;
    online_kernel_181(&s);
    online_memory.total = s.totalPages * 4096;
    return s.availablePages * 4096;
}

/* the largest piece of physical memory in one block: tried out, and given back at once */
static unsigned long largestBlock(void)
{
    unsigned long low = 0, high = freeBytes() / 4096;

    while (low < high) {
        unsigned long middle = (low + high + 1) / 2;
        void *p = online_kernel_165(middle * 4096);

        if (p) {
            online_kernel_171(p);
            low = middle;
        } else
            high = middle - 1;
    }
    return low * 4096;
}

void online_menuItem(void)
{
    sub_79D60("Online Co-op", ONLINE_ITEM, 0x30000, 0.0f, 0, 0);
    sub_71730(sub_71630(), (int)"Play the story with a friend on another Xbox");
}

void online_menuChosen(Menu *menu)
{
    online_memory.freeNow = freeBytes();
    online_memory.largest = largestBlock();
    online_memory.freeAfter = freeBytes();
    sprintf(online_text, "Free memory: %u KB\nLargest block: %u KB", online_memory.freeNow / 1024, online_memory.largest / 1024);
    sub_7A270(menu, online_text, 0);
}
