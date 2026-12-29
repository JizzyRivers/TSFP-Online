#ifndef ONLINE_FRIENDS_H
#define ONLINE_FRIENDS_H
/* friends, invites, messages and game nights of the account that this console is linked to. online_friends.c keeps the store on the line and draws what comes in,
   online_friendScreens.c is the pages. What goes over the net: netplay/game/online_store.h. Nothing of it may reach the game itself: that has to stay the same on both consoles */
#include "online_session.h"
#include "../netplay/game/online_store.h"

typedef struct OnlineNews { char head[64], text[256]; int bad, on, cut; unsigned long since; } OnlineNews;  /* cut: the texts have been made to fit */
extern char online_friendsMet[SOCIAL_NAME];     /* somebody of the last level who is no friend yet, or empty */
extern char online_friendsWant[SOCIAL_NAME];    /* who gets the code as soon as the room is there, or empty */

void online_friendsStart(void);                 /* "Story" was opened. Does nothing when it runs already, or without an account */
void online_friendsStop(void);                  /* the game wants the network for itself */
void online_friendsFrame(void);                 /* every picture, when it is complete */
void online_friendsSay(char *head, char *text, int bad);        /* the small box at the top, for a few seconds; the texts are those of the game */
social_friend *online_friendsFind(char *name);
int  online_friendsSend(char *name, char *text);                /* a message in the letters of the game. 0: too much is waiting */

void online_friendsOpen(void);                  /* the pages */
void online_friendsLabel(char *out);            /* "Friends", and what waits there */
int  online_friendsIsPage(int def);
void online_pageOpen(void), online_pageShow(void);              /* online_screens.c: "Online Co-op" from elsewhere; and from one of its own lines */
int  online_listShown(void);                    /* online_list.c */
#endif
