#ifndef ONLINE_UPDATE_H
#define ONLINE_UPDATE_H
/* a newer build is out: the game says so, and Nomad gets it, puts it in and starts the game again. online_update.c */
#define ONLINE_GAME  "TimeSplitters DX"         /* play in recomp.ini, and the store's name for it */
#ifndef ONLINE_BUILD
#define ONLINE_BUILD "14"                       /* version in recomp.ini, and the tag of the release: build-14 */
#endif

extern char online_updateNew[16];               /* the version that is out, "" when this is the newest one or nobody knows */
void online_updateFrame(void);                  /* every picture */
void online_updateStop(void);                   /* somebody else needs the network now */
void online_updateOpen(void);                   /* the blade */
void online_updateLabel(char *out);             /* the line that leads to it */
int  online_updateReady(void);                  /* Nomad is on this console */
#endif
