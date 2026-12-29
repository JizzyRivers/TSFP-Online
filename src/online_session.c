/* the connection with the other console, and what both agree on before a level */
#include <string.h>
#include "game.h"
#include "frontvars.h"
#include "../b/pad.h"
#include "level.h"
#include "profile.h"
#include "model.h"
#include "online_session.h"

#define HELLO 1
#define START 2
#define SCENE 5                                 /* 5 bytes: this scene was skipped */
#define OVER 6                                  /* 5 bytes: back in the menus after this round */
#define PICK 7                                  /* OnlineStart: the host has picked this level, or none (mission 255) */
#define CHOICE 8                                /* 3 bytes: line, ready */
#define WORK 0x100000

extern void *(__stdcall *online_kernel_165)(unsigned long);             /* MmAllocateContiguousMemory */
extern void  (__stdcall *online_kernel_171)(void *);                    /* MmFreeContiguousMemory */
int online_build = 1;                           /* a checksum of our code, written by build.py: other builds cannot join */
extern int dword_790954;                                                /* cheats that are on */
extern int dword_4C0458, dword_4C045C;
extern struct { int on, local; } online_view;
unsigned long __stdcall online_GetTickCount(void);
void __stdcall Sleep(unsigned long time);
void sub_2D38C0(void), sub_65470(void), sub_98DB0(int unused), sub_1CD590(int scene), online_overCheck(void);
PlayerSettings *sub_69620(int slot);
int  sub_64D60(int stage), sub_64DD0(int second, int stage);

/* who can be played in each level: people of its time, by their numbers in dword_53A3C8. The first two are those of the game */
unsigned char online_characters[13][ONLINE_CHARACTERS] = {
    { 12, 75, 149, 103, 102, 115 },             /* 2401: Cortez, Private Hicks, Corporal Hart, Private Jones, Anya, the General */
    { 12, 8, 9, 10, 161, 13 },                  /* 1924: Captain Ash, Warrant Officer Cain, British Soldier, Keely, the Jungle Queen */
    { 12, 0, 1, 61, 62, 63 },                   /* 1969: Harry Tipper, Kitten Celeste, Leonid, Oleg, Nurse Gulag */
    { 12, 0, 1, 65, 3, 6 },                     /* 1969: Swinging Tipper, Henchman, Henchwoman */
    { 12, 25, 22, 33, 20, 21 },                 /* 1994: Jo-Beth Casey, Gladstone, Jed, Dr. Lancet, the Deerhaunter */
    { 12, 25, 22, 33, 20, 21 },
    { 12, 68, 90, 85, 76, 88 },                 /* 2052: Amy Chen, Dr. Cortez, Dr. Amy, Security, Envirosuit */
    { 12, 68, 90, 85, 76, 88 },
    { 12, 45, 144, 83, 49, 56 },                /* 2243: R-110, R One-Oh-Seven, Jack Sprocket, Sgt Rock, Capt Night */
    { 12, 45, 144, 83, 49, 56 },
    { 12, 45, 144, 83, 49, 56 },
    { 116, 75, 149, 103, 102, 115 },            /* 2401: Time Assassin Cortez */
    { 12, 45, 8, 9, 10, 161 },                  /* 1924 */
};
OnlineSession online_session = { ONLINE_OFF };
netplay online_netplayState = { 0 };
static struct { int players, cheats, aspectX, aspectY; float aspect; } online_before = { 1, 0, 4, 3, 1.0f };
static volatile int online_held = 0;

static int tryHold(void)
{
    int was;

    __asm {
        mov eax, 1
        xchg eax, online_held
        mov was, eax
    }
    return !was;
}

void online_hold(void)
{
    while (!tryHold())
        Sleep(1);
}

void online_release(void) { online_held = 0; }

/* the game with the other console is over; why, or 0 when this player wanted it */
void online_sessionEnd(char *error)
{
    if (online_session.state == ONLINE_OFF || online_session.state == ONLINE_FAILED)
        return;
    if (online_session.state == ONLINE_PLAYING && !online_session.lost) {       /* the level has to be left first: online_step.c */
        online_session.lost = 1;
        online_session.error = error;
        return;
    }
    if (online_session.state >= ONLINE_ENTER) {
        online_np_leave(&online_netplayState);
        Sleep(20);                              /* so that it is sent */
    }
    online_net_stop();
    online_session.error = error;
    online_session.state = error ? ONLINE_FAILED : ONLINE_OFF;
}

void online_sessionLeave(void)
{
    online_hold();
    online_sessionEnd(0);
    online_session.state = ONLINE_OFF;
    online_release();
}

void online_sessionOpen(int hosting)
{
    char typed[16];

    online_sessionLeave();
    memcpy(typed, online_session.typed, sizeof(typed));
    memset(&online_session, 0, sizeof(online_session));
    memcpy(online_session.typed, typed, sizeof(typed));
    online_session.hosting = hosting;
    online_session.over = -1;
    online_session.state = ONLINE_NETWORK;
    if (!online_routeStart(hosting)) {
        online_session.error = "This address is not valid.";
        online_session.state = ONLINE_FAILED;
    }
}

static char *errorText(int error)
{
    switch (error) {
    case NP_ERROR_VERSION:
    case NP_ERROR_BUILD:      return "The other console has another version of this game. Both need the newest one.";
    case NP_ERROR_TITLE:
    case NP_ERROR_BAD_CODE:   return "There is no room with this code.";
    case NP_ERROR_FULL:       return "Somebody is already playing in this room.";
    case NP_ERROR_BUSY:
    case NP_ERROR_ROOM_TAKEN: return "The server is busy. Please try again.";
    case NP_ERROR_NO_SERVER:  return online_route.kind == ROUTE_DIRECT ? "The other console does not answer. Check its address." : "The server does not answer.";
    }
    return "The connection was lost.";
}

/* the network is there: into the room. Takes a moment */
static void enter(void)
{
    np_config config;
    void *work = online_kernel_165(WORK);
    int begun;

    if (!work) {
        online_sessionEnd("There is not enough memory.");
        return;
    }
    memset(&config, 0, sizeof(config));
    online_net_config(&config);
    config.title = 0x45410066;
    config.build = online_build;
    config.players = 2;
    if (online_route.kind == ROUTE_DIRECT && online_session.hosting)
        online_host_begin(&config);
    memcpy(online_session.address, config.local.ip, 4);
    begun = online_session.hosting ? online_np_host(&online_netplayState, &config, work, online_session.code)
                                   : online_np_join(&online_netplayState, &config, work, online_session.typed);
    online_kernel_171(work);
    online_session.state = ONLINE_ENTER;
    if (!begun)
        online_sessionEnd(online_session.hosting ? errorText(-1) : errorText(NP_ERROR_BAD_CODE));
}

static void sayHello(void)
{
    OnlineHello *hello = &online_session.hello[online_session.slot];

    hello->type = HELLO;
    hello->aspectX = dword_4C0458;
    hello->aspectY = dword_4C045C;
    hello->ticksPerSecond = dword_4E8CEC;
    hello->width = dword_4E8CF0;
    hello->height = dword_4E8CF4;
    hello->settings = *sub_69620(0);
    memset(hello->name, 0, sizeof(hello->name));
    if (g_playerSlots[0].info)
        strncpy(hello->name, g_playerSlots[0].info->name, sizeof(hello->name) - 1);
    online_selfTest(hello->tests);
    online_np_send(&online_netplayState, online_session.peer, 1, hello, sizeof(OnlineHello));
}

static void sendNumber(int type, int value)
{
    unsigned char data[5];

    data[0] = type;
    memcpy(data + 1, &value, 4);
    online_hold();
    online_np_send(&online_netplayState, online_session.peer, 1, data, 5);
    online_release();
}

int online_isDirect(void) { return online_route.kind == ROUTE_DIRECT || online_np_is_direct(&online_netplayState, online_session.peer); }
int online_ping(void) { return online_np_rtt(&online_netplayState, online_session.peer); }

/* the other console is in its menus after an earlier round than the one that runs here: it will never come */
void online_overCheck(void)
{
    if (online_session.state == ONLINE_PLAYING && online_session.over >= 0 && online_session.over < online_session.round)
        online_sessionEnd("The other player has left the level.");
}

static void message(np_event *event)
{
    if (online_stepMessage(event))
        return;
    if (event->data[0] == HELLO && event->size == sizeof(OnlineHello)) {
        OnlineHello *mine = &online_session.hello[online_session.slot], *other = &online_session.hello[1 - online_session.slot];

        int i;

        memcpy(other, event->data, sizeof(OnlineHello));
        other->name[sizeof(other->name) - 1] = 0;
        for (i = 0; other->name[i]; i++)
            if (other->name[i] < 32 || other->name[i] > 126 || other->name[i] == '%')
                other->name[i] = ' ';
        if (other->ticksPerSecond != mine->ticksPerSecond)
            online_sessionEnd("One console runs at 50 Hz and the other at 60 Hz.");
        else if (online_session.state == ONLINE_WAIT)
            online_session.state = ONLINE_CONNECTED;
    } else if (event->data[0] == START && event->size == sizeof(OnlineStart) && !online_session.hosting) {
        memcpy(&online_session.start, event->data, sizeof(OnlineStart));
        if (online_session.start.mission < 13 && online_session.start.difficulty < 3)
            online_session.startDue = 1;
    } else if (event->data[0] == PICK && event->size == sizeof(OnlineStart) && !online_session.hosting) {
        memcpy(&online_session.start, event->data, sizeof(OnlineStart));
        online_session.choosing = online_session.start.mission < 13;
        online_session.next = 0;
        online_session.ready[0] = online_session.ready[1] = 0;
    } else if (event->data[0] == CHOICE && event->size == 3 && event->data[1] < ONLINE_CHARACTERS) {
        online_session.start.choice[1 - online_session.slot] = event->data[1];
        online_session.ready[1 - online_session.slot] = event->data[2] != 0;
    } else if (event->data[0] == SCENE && event->size == 5)
        memcpy(&online_session.sceneSkipped, event->data + 1, 4);
    else if (event->data[0] == OVER && event->size == 5) {
        memcpy(&online_session.over, event->data + 1, 4);
        online_overCheck();
    }
}

/* every frame, also while a level loads: then from the thread of the loading screen */
void online_sessionPoll(void)
{
    np_event event;
    int state;

    if (online_session.state == ONLINE_OFF || online_session.state == ONLINE_FAILED || !tryHold())
        return;
    if (online_session.state == ONLINE_NETWORK) {
        state = online_net_poll();
        if (state == ONLINE_NET_READY)
            enter();
        else if (state != ONLINE_NET_STARTING)
            online_sessionEnd(state == ONLINE_NET_NO_CABLE ? "No network cable is connected." :
                              state == ONLINE_NET_NO_ADDRESS ? "The console got no address from the router." :
                              state == ONLINE_NET_NO_NAME ? "The server was not found. Check its address." : "The network could not be started.");
        online_release();
        return;
    }
    while (online_session.state >= ONLINE_ENTER && online_session.state <= ONLINE_PLAYING && online_np_poll(&online_netplayState, &event)) {
        switch (event.type) {
        case NP_EVENT_READY:
            online_session.slot = online_np_slot(&online_netplayState);
            if (online_session.state == ONLINE_ENTER)
                online_session.state = ONLINE_WAIT;
            break;
        case NP_EVENT_PEER_JOINED:
            online_session.peer = event.peer;
            online_session.slot = online_np_slot(&online_netplayState);
            if (online_session.state == ONLINE_ENTER)
                online_session.state = ONLINE_WAIT;
            sayHello();
            break;
        case NP_EVENT_MESSAGE:
            message(&event);
            break;
        case NP_EVENT_PEER_LEFT:
            online_sessionEnd("The other player has left.");
            break;
        case NP_EVENT_FAILED:
            if (event.error != NP_ERROR_GONE || online_session.state < ONLINE_CONNECTED)
                online_sessionEnd(errorText(event.error));
            break;
        }
    }
    online_release();
}

/* the host has picked a level, or none (255): now both choose who they are */
void online_hostPick(int mission, int difficulty)
{
    OnlineStart *start = &online_session.start;
    int goesOn = online_session.next && mission == online_session.next;

    if (!goesOn)         /* else each stays on the line that he had, until he takes another */
        memset(start, 0, sizeof(*start));
    start->type = PICK;
    start->mission = mission;
    start->difficulty = difficulty;
    if (!goesOn)
        start->choice[1] = 1;
    online_hold();
    if (online_session.state == ONLINE_CONNECTED && online_np_send(&online_netplayState, online_session.peer, 1, start, sizeof(*start))) {
        online_session.choosing = mission < 13;
        online_session.ready[0] = online_session.ready[1] = 0;
        online_session.next = 0;
    }
    online_release();
}

/* this player has chosen a line of online_characters */
void online_choose(int line, int ready)
{
    unsigned char data[3];

    data[0] = CHOICE;
    data[1] = online_session.start.choice[online_session.slot] = line;
    data[2] = online_session.ready[online_session.slot] = ready;
    online_hold();
    if (online_session.state == ONLINE_CONNECTED)
        online_np_send(&online_netplayState, online_session.peer, 1, data, 3);
    online_release();
}

/* both are ready */
void online_hostStart(void)
{
    OnlineStart *start = &online_session.start;

    start->type = START;
    start->seed = online_GetTickCount() & 0x7FFFFFFF;
    online_hold();
    if (online_session.state != ONLINE_CONNECTED || !online_np_send(&online_netplayState, online_session.peer, 1, start, sizeof(*start))) {
        online_release();
        return;
    }
    online_release();
    online_beginLevel();
}

/* both consoles: into the level, the same way as from the menus */
void online_beginLevel(void)
{
    OnlineHello *a = &online_session.hello[0], *b = &online_session.hello[1];

    online_session.startDue = 0;
    online_session.lost = 0;
    online_session.choosing = 0;
    online_session.next = 0;
    online_session.over = -1;
    online_session.scene = 0;
    online_session.sceneSkipped = 0;
    online_session.localPad = padGetMapping(0);
    online_before.players = 1;
    online_before.cheats = dword_790954;
    online_before.aspectX = dword_4C0458;
    online_before.aspectY = dword_4C045C;
    online_before.aspect = dword_4C0460;
    dword_790954 = 0;
    if (a->aspectX != b->aspectX || a->aspectY != b->aspectY) {         /* the shape of the picture decides what counts as seen */
        dword_4C0458 = 4;
        dword_4C045C = 3;
        dword_4C0460 = 1.0f;
    }
    padSetMapping(0, 0);
    padSetMapping(1, 1);
    dword_5236C4 = 2;
    frontVars.kind = 4;
    frontVars.mission = online_session.start.mission;
    frontVars.difficulty = online_session.start.difficulty;
    frontVars.unkFC = 0;
    frontVars.unkFD = 0;
    online_view.on = 1;
    online_view.local = online_session.slot;
    online_session.state = ONLINE_PLAYING;
    sub_2D38C0();
}

/* the last changes of level, for the report */
int online_trace[24][8] = { { 0 } };
int online_traced = 0;

void online_scoreStart(void);

void online_note(int what, int stage)
{
    int *t = online_trace[online_traced++ % 24];

    t[0] = what;
    t[1] = stage;
    t[2] = byte_7DE455 | byte_7DE456 << 8 | g_numPlayers << 16 | dword_7DE30C << 24;
    t[3] = g_gameFlags;
    t[4] = dword_7DE45C;
    t[5] = frontVars.mission | frontVars.missionStep << 8 | dword_5236C4 << 16;
    t[6] = online_session.state | online_session.lost << 8 | online_session.round << 16;
    t[7] = online_GetTickCount();
}

/* a stage begins, or a level again from a checkpoint; the settings are in place, and so far nothing has been made from them */
void online_levelStart(void)
{
    int level = byte_7DE455 == 10 && g_numPlayers == 2 && !(g_gameFlags & 0x20000000);

    int mission, i;

    online_scoreStart();
    online_note(1, dword_79094C);
    if (online_session.state != ONLINE_PLAYING)
        return;
    online_stepFinish();
    online_reportWrite();
    online_session.scene = 0;
    if (level) {
        mission = sub_64D60(dword_79094C);
        for (i = 0; i < 2; i++)
            if (mission >= 0)
                byte_7DE414[i] = online_characters[mission][online_session.start.choice[i] % ONLINE_CHARACTERS];
        padSetMapping(0, 0);
        padSetMapping(1, 1);
        online_stepLevel(level);
        online_overCheck();
        return;
    }
    if ((g_gameFlags & 0x20000000) && !online_session.lost) {           /* a scene of the story: each console by itself */
        padSetMapping(0, online_session.localPad);
        online_session.scene = ((GameSetup *)&byte_7DE400)->cutscene + 1;
        return;
    }
    sendNumber(OVER, online_session.round);
    online_view.on = 0;                         /* back in the menus */
    dword_790954 = online_before.cheats;
    dword_5236C4 = online_before.players;
    dword_4C0458 = online_before.aspectX;
    dword_4C045C = online_before.aspectY;
    dword_4C0460 = online_before.aspect;
    padSetMapping(0, online_session.localPad);
    online_hold();
    if (online_session.lost)
        online_sessionEnd(online_session.error);
    else
        online_session.state = ONLINE_CONNECTED;
    online_release();
}

/* a tick of a scene: who skips it skips it for both */
void online_sceneTick(void)
{
    Clock *scene = dword_70E164;

    if (!online_session.scene || online_session.state != ONLINE_PLAYING)
        return;
    if (online_session.lost) {
        online_session.scene = 0;
        sub_65470();                            /* as from the pause menu */
        return;
    }
    if (!scene || !scene->unk20)
        return;
    if (online_session.sceneSkipped == online_session.scene) {
        online_session.scene = -1;
        sub_98DB0(0);
    } else if (scene->unk1C && online_session.scene > 0) {
        if ((scene->length - 1) / dword_4D1994 - scene->unk08 > scene->unk14 + 1.0f)    /* not at its end */
            sendNumber(SCENE, online_session.scene);
        online_session.scene = -1;
    }
}

#define AFTER 8                                 /* frontVars.missionStep: the scene after a level. One is added when it is over */
#define MENUS 20

/* the story goes on. As in the game, but without the screen with the results of a level */
void online_storyStep(GameSetup *setup)
{
    int scene, i;

    online_note(2, dword_79094C);
    if (online_session.state != ONLINE_PLAYING)
        return;
    dword_5236C4 = 2;                           /* the pages of the menus count one */
    if (online_session.lost)
        frontVars.missionStep = MENUS;
    else if (frontVars.missionStep == 2) {
        if (!sub_64D10() || !(dword_7DE45C & 0x8000))
            frontVars.missionStep = MENUS;
        else if ((scene = word_4D1AC0[frontVars.mission].endScene) != -1) {
            sub_1CD590(scene);
            setup->unk00 = 1;
            setup->unk01 = 1;
            setup->unk02 = 0;
            setup->cutscene = scene;
            setup->mode = 10;
            setup->rules = 2;
            setup->difficulty = 0;
            setup->flags = 0x20000000;
            setup->stage = dword_51FC30[scene].stage;
            for (i = 0; i < setup->unk00; i++)
                setup->chr[i] = sub_64DD0(i, setup->stage);
            frontVars.missionStep = AFTER;
        } else
            frontVars.missionStep = AFTER + 1;
    }
    if (frontVars.missionStep == AFTER + 1) {
        if (frontVars.mission < 12)             /* by way of the menus: the page with the characters of the next level */
            online_session.next = frontVars.mission + 1;
        frontVars.missionStep = MENUS;
    }
    if (frontVars.missionStep == MENUS)
        setup->stage = 101;
}

/* the settings of a player's controller: from the console that he plays on */
PlayerSettings *online_settingsOf(int player, PlayerSettings *settings)
{
    return online_session.state == ONLINE_PLAYING && player < 2 ? &online_session.hello[player].settings : settings;
}
