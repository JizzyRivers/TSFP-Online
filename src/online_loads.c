/* when is something from the disc there? During a level the game reads ahead: the archive of a scene, the blocks of a level, the camera of a scene. It goes on in the
   update in which the disc has finished, and that is another one on every console: a scene then begins earlier on one of them. Here each console says with its input that
   its own reading is over, and both go on in the update in which both have said so */
#include "online_loads.h"

static int online_loadOn = 0;
static int online_loadCount[LOADS] = { 0 };     /* readings that are over for both */
static int online_loadMine[LOADS] = { 0 };      /* the one that is under way is over here */
static unsigned char online_loadSaid[2] = { 0 };        /* by the two inputs of this update: for each kind two bits, how many are over */
int online_loadWaits = 0;                       /* the game stands still until its reading is over: no updates go by */
int online_loadLate[LOADS] = { 0 };             /* updates that a reading waited for the other console, for the report */
#ifdef HUNT
int online_loadRaw = 0;                         /* tests: as the game does it */
#define ON (online_loadOn && !online_loadRaw)
#else
#define ON online_loadOn
#endif

void online_loadReset(int on)
{
    int i;

    for (i = 0; i < LOADS; i++)
        online_loadCount[i] = online_loadMine[i] = online_loadLate[i] = 0;
    online_loadSaid[0] = online_loadSaid[1] = 0;
    online_loadOn = on;
}

/* goes with the input of this console */
unsigned char online_loadSay(void)
{
    int i, said = 0;

    for (i = 0; i < LOADS; i++)
        said |= ((online_loadCount[i] + online_loadMine[i]) & 3) << i * 2;
    return said;
}

void online_loadHear(int player, unsigned char said) { online_loadSaid[player] = said; }

/* a reading is under way; done: what the disc says here. Is it over? */
int online_loadDone(int kind, int done)
{
    int next = online_loadCount[kind] + 1 & 3;

    if (!ON || online_loadWaits)
        return done;
    if (done && (online_loadSaid[0] >> kind * 2 & 3) == next && (online_loadSaid[1] >> kind * 2 & 3) == next) {
        online_loadCount[kind]++;
        online_loadMine[kind] = 0;
        return 1;
    }
    if (done)
        online_loadLate[kind]++;
    online_loadMine[kind] = done != 0;
    return 0;
}

/* the one that is under way is not wanted any more, or was waited for. What was said about it must not count for the next one */
void online_loadDrop(int kind)
{
    if (ON) {
        online_loadCount[kind]++;
        online_loadMine[kind] = 0;
    }
}
