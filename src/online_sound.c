/* when does a sound end? The game asks the sound hardware, and its answer comes a little earlier or later each time. Scripts, characters and the
   clock of the level wait for it. Here the answer is counted in ticks from the length of the sound, so that it is the same on every console.
   What is heard does not change: only what the game is told */
#include "actors.h"
#include "sound.h"

typedef struct Sample { void *data; char *file; int stream, size; struct LoopName *loop; } Sample;
extern void *off_4CA9B4;
#define SOUND_INFO(i) (&((SoundInfo *)off_4CA9B4)[i])
extern Sample dword_565B48[];                   /* what is loaded of each sound */
extern int g_musicSize[20], g_musicRate[20];
extern int dword_4E8CEC;                        /* ticks a second */
float sub_27FA0(int sound);                     /* seconds */

#define SLOTS  128
#define LEAD_MEMORY 3                           /* ticks before a sound from memory begins; until then it does not count as playing */
#define LEAD_STREAM 4                           /* a stream counts as playing at once, but is heard later */

typedef struct Playing {
    int   handle;                               /* 0 = free */
    float left;                                 /* ticks, at normal speed */
    float speed;                                /* 0 = held */
    int   lead;
    int   loop;
    int   memory;                               /* it is not a stream */
} Playing;
static Playing online_playing[SLOTS] = { 0 };
static int online_next = 0;
static float online_musicLeft = 0.0f;
static int online_musicLoop = 0;
int online_soundOn = 0;                         /* the sounds are counted */

static Playing *find(int handle)
{
    int i;

    for (i = 0; i < SLOTS; i++)
        if (online_playing[i].handle == handle)
            return &online_playing[i];
    return 0;
}

/* for the test: the first and the last frame in which the first sounds played, by our count and by the hardware; from the start, 0 = never */
#define MEASURED 256
typedef struct Measure { int sound, handle, start, memory, first, last, realFirst, realLast; } Measure;
Measure online_measure[MEASURED] = { 0 };
int online_measures = 0;
int sub_22030(void), sub_27BB0(int handle), online_soundPlaying(int handle, int real);

static void measureStart(int sound, int handle, int memory)
{
    Measure *m = &online_measure[online_measures];

    if (online_measures >= MEASURED)
        return;
    m->sound = sound;
    m->handle = handle;
    m->start = sub_22030();
    m->memory = memory;
    m->first = m->last = m->realFirst = m->realLast = 0;
    online_measures++;
}

static void measureTick(void)
{
    int i, now = sub_22030();

    for (i = 0; i < online_measures; i++) {
        Measure *m = &online_measure[i];
        int t = now - m->start + 1;

        if (t > 1200)                           /* long over, and the number may be given out again */
            continue;
        if (online_soundPlaying(m->handle, 0)) {
            m->last = t;
            if (!m->first)
                m->first = t;
        }
        if (sub_27BB0(m->handle)) {
            m->realLast = t;
            if (!m->realFirst)
                m->realFirst = t;
        }
    }
}

/* a sound is about to start; failed: the hardware had no room. Returns what the caller takes for failed */
int online_soundStart(int sound, int handle, float pitch, int failed)
{
    Playing *p;
    int i;

    if (!online_soundOn)
        return failed;
    if (!dword_565B48[sound].data && !dword_565B48[sound].file)
        return 1;
    for (i = 0; i < SLOTS && online_playing[online_next].handle; i++)
        online_next = (online_next + 1) % SLOTS;
    p = &online_playing[online_next];
    online_next = (online_next + 1) % SLOTS;
    p->handle = handle;
    p->left = sub_27FA0(sound) * dword_4E8CEC;
    p->speed = pitch < 0.001f ? 0.0f : pitch;
    p->memory = dword_565B48[sound].data != 0;
    p->lead = p->memory ? LEAD_MEMORY : LEAD_STREAM;
    p->loop = (SOUND_INFO(sound)->flags >> 4) & 1;
    if (!p->loop && !failed && p->speed > 0.0f)
        measureStart(sound, handle, p->memory);
    return 0;
}

void online_soundStop(int handle)
{
    Playing *p = find(handle);

    if (p && handle)
        p->handle = 0;
}

void online_soundPitch(int handle, float pitch)
{
    Playing *p = find(handle);

    if (p)
        p->speed = pitch < 0.001f ? 0.0f : pitch;
}

/* started, and not at its end; real: what the hardware says */
int online_soundPlaying(int handle, int real)
{
    Playing *p;

    if (!online_soundOn)
        return real;
    p = find(handle);
    return p && (!p->memory || p->lead <= 0);
}

/* the same, and it can be heard already */
int online_soundHeard(int handle, int real)
{
    Playing *p;

    if (!online_soundOn)
        return real;
    p = find(handle);
    return p && p->lead <= 0 && p->speed > 0.0f;
}

void online_musicStart(int track, int loop)
{
    online_musicLoop = loop;
    online_musicLeft = track >= 0 && g_musicRate[track] > 0 && g_musicSize[track] > 0 ? g_musicSize[track] / (g_musicRate[track] * (72.0f / 64.0f)) * dword_4E8CEC : 0.0f;
}

int online_musicPlaying(int real)
{
    return online_soundOn ? online_musicLeft > 0.0f : real;
}

/* once for each update */
void online_soundTick(int ticks)
{
    int i;

    for (i = 0; i < SLOTS; i++) {
        Playing *p = &online_playing[i];

        if (!p->handle)
            continue;
        if (p->lead > 0) {
            if (p->memory || p->speed > 0.0f)
                p->lead -= ticks;
            continue;
        }
        if (!p->loop && p->speed > 0.0f) {
            p->left -= ticks * p->speed;
            if (p->left <= 0.0f)
                p->handle = 0;
        }
    }
    if (!online_musicLoop && online_musicLeft > 0.0f)
        online_musicLeft -= ticks;
    measureTick();
}

void online_soundReset(int on)
{
    int i;

    for (i = 0; i < SLOTS; i++)
        online_playing[i].handle = 0;
    online_next = 0;
    online_musicLeft = 0.0f;
    online_measures = 0;
    online_soundOn = on;
}
