#ifndef ONLINE_H
#define ONLINE_H
/* what the patched files of the game use from our own; every new name begins with online_ */
#include "menu.h"
#define ONLINE_ITEM 8                           /* line of the main menu in the first builds */
struct Pad;
void online_menuItem(void);
void online_menuChosen(Menu *menu);
void online_story(void);                        /* "Story" in the main menu was chosen */
void *online_screenAfter(void *screen);          /* after a game */
void online_padHook(struct Pad *pad, int index);
#endif
