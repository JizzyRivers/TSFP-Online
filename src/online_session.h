#ifndef ONLINE_SESSION_H
#define ONLINE_SESSION_H
/* a game with another console: online_session.c is the connection and the start of levels, online_step.c the updates in step, online_screens.c the menus */
#define NP_MAX_PEERS 1
#include "../netplay/game/online_net.h"
#include "../netplay/game/online_host.h"
#include "actors.h"
#include "online_state.h"
#define ONLINE_TESTS 14

enum { ONLINE_OFF, ONLINE_NETWORK, ONLINE_ENTER, ONLINE_WAIT, ONLINE_CONNECTED, ONLINE_PLAYING, ONLINE_FAILED };

typedef struct OnlineHello {                    /* what each console says about itself, reliable */
    unsigned char type, aspectX, aspectY, ticksPerSecond;
    short width, height;
    char name[16];                              /* of the profile */
    PlayerSettings settings;
    unsigned int tests[ONLINE_TESTS];           /* how it calculates: online_report.c */
} OnlineHello;

#define ONLINE_PLAYER 46                        /* words of a player from 0x70 on, and of a view from 0x27C on, that a report holds */
#define ONLINE_VIEW 52
#define ONLINE_WORDS (2 * (ONLINE_PLAYER + ONLINE_VIEW))
typedef struct OnlineDiffer { int type; Record record; unsigned int words[ONLINE_WORDS]; } OnlineDiffer;   /* the state after the update that differed, reliable */

typedef struct OnlineStart {                    /* from the host: play this level, reliable */
    unsigned char type, mission, difficulty, unused;
    unsigned char choice[2];                    /* line of each player in online_characters */
    unsigned char pad[2];
    int seed;
} OnlineStart;

typedef struct OnlineSession {
    int state;                                  /* 0x00 */
    int hosting, slot, peer;                    /* 0x04 slot: 0 the host, 1 the guest: which player this console is */
    int startDue;                               /* 0x10 the host has said which level */
    int round;                                  /* 0x14 levels and restarts begun together */
    int lost;                                   /* 0x18 the game is over: the other one is gone, or the games differ */
    int localPad;                               /* 0x1C */
    int waits, longest;                         /* 0x20 updates that waited for the other console, and the longest wait in milliseconds */
    int differs;                                /* 0x28 update from which on the games differed, 0 = never */
    int delay;                                  /* 0x2C */
    char code[16];                              /* 0x30 of the room */
    char typed[16];                             /* 0x40 */
    char *error;                                /* 0x50 */
    OnlineHello hello[2];                       /* by slot */
    OnlineStart start;
    int choosing;                               /* the host has picked a level: both choose who they are */
    int ready[2];
    int over;                                   /* the last round after which the other console went back to its menus, -1 = none */
    int scene, sceneSkipped;                    /* the scene that runs here, and the last one that the other player skipped; numbers from 1 */
    unsigned char address[4];                   /* of this console, in its own network */
    int next;                                   /* the level that the story goes on with, once both have chosen again who they are; 0 = none */
} OnlineSession;
/* how the consoles find each other: online_route.c */
enum { ROUTE_STORE, ROUTE_OWN, ROUTE_DIRECT };  /* the public server; a server of the player's own; no server, the console that hosts is one itself: netplay/game/online_host.c */
#define ONLINE_PORT ONLINE_HOST_PORT
#define ONLINE_ADDRESS 40
typedef struct OnlineRoute { int magic, kind; char own[ONLINE_ADDRESS], host[ONLINE_ADDRESS]; } OnlineRoute;    /* own: the player's server; host: the console that was joined last */
extern OnlineRoute online_route;
void online_routeLoad(void), online_routeSave(void);
int  online_routeStart(int hosting);            /* 0: the address makes no sense */
int  online_routeRead(char *text, char *name, unsigned char *ip, int *port);
#define ONLINE_CHARACTERS 6
extern unsigned char online_characters[13][ONLINE_CHARACTERS];
extern OnlineSession online_session;
extern netplay online_netplayState;

void online_sessionOpen(int hosting), online_sessionLeave(void), online_sessionPoll(void), online_sessionEnd(char *error);
void online_hold(void), online_release(void);   /* while something is changed that the thread of the loading screen uses as well */
void online_hostPick(int mission, int difficulty), online_hostStart(void), online_beginLevel(void), online_choose(int line, int ready), online_sceneTick(void), online_sayOver(void);
int  online_ping(void), online_isDirect(void);
char *online_nameOf(int player), *online_characterOf(int player);
void online_listHeld(int held);                 /* online_list.c */
typedef struct OnlineCount { int kills, headshots; } OnlineCount;
extern OnlineCount online_scores[2];            /* online_score.c: of the level that runs */
int  online_scorePoints(int player), online_scoreShown(void);
void online_stepLevel(int level), online_stepFinish(void);
void online_selfTest(unsigned int *out), online_reportDiffer(void), online_reportWrite(void);
extern OnlineDiffer online_differ[2];
extern char online_differText[128];
int  online_stepMessage(np_event *event);
#endif
