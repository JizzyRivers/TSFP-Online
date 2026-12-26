#ifndef ONLINE_STATE_H
#define ONLINE_STATE_H
/* checksums of the state of a level, for the tests and to see whether two consoles still agree */
typedef struct Record {
    int update, ticks, gameTick, clock;
    unsigned int sync, syncCalls, local, pads;
    unsigned int players, props, health, seen;
    unsigned int chrs, views, mode, streaming;
} Record;
unsigned int online_mix(unsigned int h, unsigned int v);
void online_stateRecord(Record *r, int update);
unsigned int online_stateSum(Record *r);        /* the whole record as one number */
struct Pad;
void online_scriptPad(struct Pad *pad, int player, int n, int length, int seed);
#endif
