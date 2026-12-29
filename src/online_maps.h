#ifndef ONLINE_MAPS_H
#define ONLINE_MAPS_H
/* the shared maps: online_maps.c talks to the store and keeps the files, online_mapScreens.c is what is seen. The store: xboxhomebrew.store, docs/TSFP-MAPS.md there */
#define ONLINE_MAP_LINES 20                     /* a page of the store's list */
#define ONLINE_SAVES 100                        /* 50 of this build, 50 of the disc's own */
#define ONLINE_MINE 32

enum { MAPS_START, MAPS_LIST, MAPS_ONE, MAPS_SAVES, MAPS_MINE, MAPS_WAIT, MAPS_TEXT, MAPS_GOT, MAPS_ASK, MAPS_KEYS };       /* what is on the screen */
enum { JOB_NONE, JOB_LIST, JOB_INFO, JOB_GET, JOB_SEND, JOB_VOTE, JOB_REPORT, JOB_DELETE };

typedef struct OnlineMapLine {
    char code[8], name[33], author[25];
    int up, down, downloads, member, story, modes, tiles;
} OnlineMapLine;

typedef struct OnlineSave { char name[32], folder[48]; int date, old; } OnlineSave;     /* old: of the disc's own title, on a console with this build beside it */
typedef struct OnlineMine { char code[8], name[32]; unsigned char owner[32]; } OnlineMine;

typedef struct OnlineMaps {
    int page, back;                             /* 0x00 back: where the text or the question leads */
    int job, sent;                              /* 0x08 sent: the request is on its way */
    int sort, number, total;                    /* 0x10 newest, best, by name; the page of the list, from 1; how many there are */
    int count, saves, chosen;                   /* 0x1C lines; saved maps; the line of the list that was opened */
    int vote;                                   /* 0x28 1 or -1 */
    char query[24], code[8], typed[32];
    char text[512];                             /* what went wrong, or well */
    OnlineMapLine line[ONLINE_MAP_LINES], one;
    char account[40];                           /* who the uploads are from, as the game writes it; empty: not linked */
    char about[232];                            /* the text of the one */
    OnlineSave save[ONLINE_SAVES];
} OnlineMaps;
extern OnlineMaps online_maps;
extern struct OnlineMapsFile { int magic; unsigned char secret[32]; int count; OnlineMine mine[ONLINE_MINE]; } online_mapsFile;
extern struct OnlineStore { char name[40]; int port; unsigned char address[4]; } online_mapsStore;

void online_mapsStart(void);                    /* the first page: the network, the file */
void online_mapsClose(void);
void online_mapsJob(int job, int back);         /* asks the store; back: the page if it does not work */
void online_mapsPoll(void);                     /* every frame */
void online_mapsStop(void);                     /* B while waiting */
void online_mapsSaves(void);                    /* looks for the maps on the hard disk */
void online_mapsSend(int save);
void online_mapsPlay(void);                     /* the map that came becomes the one of the MapMaker's menu */
void online_mapsLinkText(char *text);           /* the file of the linked account, ONLINE_LINK_SIZE and a zero; empty: none */
void online_textRead(char *out, int room, const char *text);    /* UTF-8 up to a tab or the end of the line, in the letters of the game and without its codes */
char *online_textWrite(char *out, const char *text, int web);   /* and back, up to twice as long; web: as part of an address */
void online_mapsOpen(void);                     /* the screens */
#endif
