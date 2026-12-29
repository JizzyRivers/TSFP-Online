/* "Story" in the main menu leads to a page with the story of this console and "Online Co-op"; the screens behind that */
#include <stdio.h>
#include <string.h>
#include "game.h"
#include "sound.h"
#include "frontvars.h"
#include "menucalls.h"
#include "text.h"
#include "texture.h"
#include "draw.h"
#include "panels.h"
#include "screen.h"
#include "level.h"
#include "online.h"
#include "online_session.h"
#include "online_friends.h"
#include "online_update.h"

extern MenuDef off_5238E0[1];                   /* the list of the story levels */
extern struct { int options, seed, started, count, log, command; } online_replay;
void sub_71730(void *item, int help);
Menu *sub_7D090(Menu *parent, char *text, int max, float width, int *value, int flags, void *done, void *cancel);

extern MenuDef off_5238D0[1];                   /* the difficulties */
static void fillPage(Menu *menu), updatePage(Menu *menu), fillCode(Menu *menu), fillStory(Menu *menu), fillCharacters(Menu *menu), fillRoute(Menu *menu), fillAddress(Menu *menu), updateStory(Menu *menu);
MenuDef online_storyPage[2] = { { fillStory, updateStory, 0, 0 }, { fillStory, updateStory, 0, 0 } };
MenuDef online_characterPage[2] = { { fillCharacters, updatePage, 0, 0 }, { fillCharacters, updatePage, 0, 0 } };
MenuDef online_page[2] = { { fillPage, updatePage, 0, 0 }, { fillPage, updatePage, 0, 0 } };    /* the same twice: a page that is open is not filled again */
MenuDef online_codePage[1] = { { fillCode, 0, 0, 0 } };
MenuDef online_routePage[1] = { { fillRoute, 0, 0, 0 } };
MenuDef online_addressPage[1] = { { fillAddress, 0, 0, 0 } };
static char online_address[ONLINE_ADDRESS] = "";       /* what is typed: the own server, or the console to join */
static char online_routeText[64] = "", online_friendsItem[32] = "";
static char *online_help[3] = {
    "Room codes over the public server. Straight to the other console if the routers allow it, otherwise through the server",
    "The same over a server that you or a friend runs. Both players need the same address",
    "No server. The other player types in the address of the console that hosts"
};
static char *online_routes[3] = { "xboxhomebrew.store", "Own server", "Direct play" };
static int online_turn = 0;
static int online_shown = 0;                    /* what() when the page was filled */
static int online_players = 1;                  /* dword_5236C4 before the levels for two were shown */
static int online_second = 0;
char online_text[256] = "";

#define ROOT dword_7613E4

static void click(void)
{
    SoundRequest request;

    sub_45390(&request);
    request.id = 3358;
    sub_45820(&request);
}

static char online_updateItem[48] = "";

/* everything that the page shows, as one number */
static int what(void)
{
    return online_session.state | online_session.choosing << 4 | online_session.ready[0] << 5 | online_session.ready[1] << 6 | online_session.start.choice[0] << 8 | online_session.start.choice[1] << 12;
}

static int isOurs(int def)
{
    return online_friendsIsPage(def) || def == (int)&online_page[0] || def == (int)&online_page[1] || def == (int)online_codePage || def == (int)online_routePage || def == (int)online_addressPage || def == (int)&online_characterPage[0] || def == (int)&online_characterPage[1] ||
           online_session.state != ONLINE_OFF && (def == (int)off_5238E0 || def == (int)off_5238D0);
}

/* does this player choose a character now? */
static int isChoosing(void) { return online_session.state == ONLINE_CONNECTED && online_session.choosing && !online_session.ready[online_session.slot]; }

/* shows the page anew; what the game goes back to from it stays what it was */
static void refill(void)
{
    int *list;

    online_turn = !online_turn;
    sub_79B70(ROOT, isChoosing() ? &online_characterPage[online_turn] : &online_page[online_turn]);
    list = (int *)dword_7BA260[dword_7BA9E0].unk04;
    while (list[0] && isOurs(list[list[0]]))
        list[0]--;
}

void online_pageShow(void) { refill(); }
void online_pageOpen(void) { online_routeLoad(); online_players = dword_5236C4; refill(); }
static void friends(Menu *menu) { online_friendsOpen(); }

static void host(Menu *menu) { click(); online_sessionOpen(1); refill(); }
static void join(Menu *menu) { click(); sub_79B70(ROOT, online_route.kind == ROUTE_DIRECT ? online_addressPage : online_codePage); }
static void route(Menu *menu) { click(); sub_79B70(ROOT, online_routePage); }
static void leave(Menu *menu) { click(); online_sessionLeave(); refill(); }
static void again(Menu *menu) { click(); online_choose(online_session.start.choice[online_session.slot], 0); refill(); }
static void levels(Menu *menu) { click(); online_players = dword_5236C4; dword_5236C4 = 2; sub_79B70(ROOT, off_5238E0); }

/* B: out of the room first, then out of the page */
static int back(Menu *menu)
{
    if (online_session.state != ONLINE_OFF) {
        online_sessionLeave();
        refill();
    } else
        sub_7A7A0(menu);
    return 0;
}

static void typed(Menu *menu)
{
    online_sessionOpen(0);
    refill();
}

static void untyped(Menu *menu) { refill(); }

static void fillCode(Menu *menu)
{
    online_session.typed[0] = 0;
    sub_75B70(0, "Room code", 0.0f, 0, 0);
    sub_7D090(menu, online_session.typed, 14, 50.0f, 0, 2, typed, untyped);
    sub_75E70();
}

/* an address was typed: for the own server that is all, for direct play the code comes next */
static void addressTyped(Menu *menu)
{
    char name[ONLINE_ADDRESS];
    unsigned char ip[4];
    int port;

    if (!online_routeRead(online_address, name, ip, &port)) {
        online_session.error = "This address is not valid.\n\nExamples:\n192.168.1.20\nmyserver.com:7475";
        online_session.state = ONLINE_FAILED;
        refill();
        return;
    }
    if (online_route.kind == ROUTE_DIRECT)
        strcpy(online_route.host, online_address);
    else {
        strcpy(online_route.own, online_address);
        online_route.kind = ROUTE_OWN;
    }
    online_routeSave();
    if (online_route.kind == ROUTE_DIRECT)
        sub_79B70(ROOT, online_codePage);
    else
        refill();
}

static void fillAddress(Menu *menu)
{
    int direct = online_route.kind == ROUTE_DIRECT;

    strcpy(online_address, direct ? online_route.host : online_route.own);
    sub_75B70(0, direct ? "Address of the host" : "Address of the server", 0.0f, 0, 0);
    sub_7D090(menu, online_address, ONLINE_ADDRESS - 1, 60.0f, 0, 0, addressTyped, untyped);
    sub_75E70();
}

static void routeChosen(Menu *menu)
{
    click();
    if (menu->item == ROUTE_OWN) {
        if (online_route.kind == ROUTE_DIRECT)      /* only once the address is there */
            online_route.kind = ROUTE_STORE;
        sub_79B70(ROOT, online_addressPage);
        return;
    }
    online_route.kind = menu->item;
    online_routeSave();
    refill();
}

static int routeBack(Menu *menu) { refill(); return 0; }

static void fillRoute(Menu *menu)
{
    int i;

    sub_75B70(0xA000, "Connection", 65.0f, 0, routeBack);
    menu->unk218 = 9;
    sub_71B10(1, 2.0f, 1, 1);
    sub_71C50(0x32200);
    for (i = 0; i < 3; i++) {
        sub_79D60(online_routes[i], i, 0, 0.0f, routeChosen, 0);
        sub_71730(sub_71630(), (int)online_help[i]);
    }
    sub_770E0(menu, online_route.kind);
    sub_771D0(dword_7BB1E8);
    sub_75E70();
}

static char *characterName(int type) { return sub_3D7B0(dword_53A3C8[type].name); }

char *online_nameOf(int player) { return online_session.hello[player].name[0] ? online_session.hello[player].name : player ? "Guest" : "Host"; }
char *online_characterOf(int player) { return characterName(online_characters[online_session.start.mission % 13][online_session.start.choice[player] % ONLINE_CHARACTERS]); }

/* the list of the players: who is there, how far away, and as whom */
static void setPlayers(void)
{
    char *out = online_text, ping[32];
    int i;

    for (i = 0; i < 2; i++) {
        if (i == online_session.slot)
            strcpy(ping, "you");
        else
            sprintf(ping, "%d ms, %s", online_ping(), online_isDirect() ? "direct" : "relay");
        out += sprintf(out, "%d.  %s  (%s)%s\n", i + 1, online_nameOf(i), ping, i ? "" : "  host");
        if (online_session.choosing)
            out += sprintf(out, "%s\n", online_session.ready[i] ? online_characterOf(i) : "is choosing a character...");
    }
    if (online_session.choosing)
        strcpy(out, "\nHold BACK in the game to see who is playing.");
    else if (online_session.next)
        strcpy(out, "\nThe next level...");
    else
        sprintf(out, "\n%s", online_session.hosting ? "The other player is here!" : "The host is choosing the level.");
}

static void setText(void)
{
    switch (online_session.state) {
    case ONLINE_NETWORK:
    case ONLINE_ENTER:
        strcpy(online_text, "Connecting...");
        break;
    case ONLINE_WAIT:
        if (online_session.hosting && online_route.kind == ROUTE_DIRECT)
            sprintf(online_text, "The address of this console is\n%d.%d.%d.%d\n\nThe room code is\n%s", online_session.address[0], online_session.address[1], online_session.address[2], online_session.address[3], online_session.code);
        else if (online_session.hosting)
            sprintf(online_text, "Your room code is\n\n%s\n\nThe other player chooses JOIN A GAME and types it in.", online_session.code);
        else
            strcpy(online_text, "Found the room.\nWaiting for the host...");
        break;
    case ONLINE_CONNECTED:
        setPlayers();
        break;
    case ONLINE_FAILED:
        strcpy(online_text, online_session.error ? online_session.error : "The connection was lost.");
        break;
    }
}

static void fillPage(Menu *menu)
{
    int state = online_session.state;

    online_shown = what();
    if (state != ONLINE_PLAYING)
        dword_5236C4 = online_players;
    sub_75B70(0xA000, "Online Co-op", 65.0f, 0, back);
    menu->unk218 = 9;
    sub_71B10(1, 2.0f, 1, 1);
    sub_71C50(0x32200);
    if (state == ONLINE_OFF) {
        sub_79D60("Host a game", 0, 0, 0.0f, host, 0);
        sub_71730(sub_71630(), (int)"Open a room and get a code for the other player");
        sub_79D60("Join a game", 1, 0, 0.0f, join, 0);
        sub_71730(sub_71630(), (int)"Type in the code of the other player's room");
        sprintf(online_routeText, "Connection: %s", online_routes[online_route.kind]);
        sub_79D60(online_routeText, 2, 0, 0.0f, route, 0);
        sub_71730(sub_71630(), (int)"How the two consoles find each other");
    } else {
        setText();
        sub_79D60(online_text, -1, 0x32C04, 0.0f, 0, 0);
        if (state == ONLINE_CONNECTED && online_session.choosing)
            sub_79D60("Another character", 0, 0, 0.0f, again, 0);
        else if (state == ONLINE_CONNECTED && online_session.hosting)
            sub_79D60("Choose a level", 0, 0, 0.0f, levels, 0);
        else if (state == ONLINE_WAIT && online_session.hosting && online_route.kind == ROUTE_STORE && online_store.state == SOCIAL_ON) {
            sub_79D60("Invite a friend", 0, 0, 0.0f, friends, 0);
            sub_71730(sub_71630(), (int)"Sends the code to somebody who is in the game now");
        }
        sub_79D60(state == ONLINE_FAILED ? "OK" : "Leave", 1, 0, 0.0f, leave, 0);
    }
    sub_771D0(dword_7BB1E8);
    sub_75E70();
}

/* the picture in a line of the list of characters */
static void drawCharacter(Menu *menu, MenuItem *item, Rect *rect)
{
    int type = online_characters[online_session.start.mission % 13][item->id];
    int picture = sub_2BE690(type == 75 ? 104 : type, 0), texture;
    float height = rect->y1 - rect->y0, right = rect->x1 - dword_7BA038 * 5.0f, left = right - dword_4C0460 * height * 0.8f;
    unsigned int colour;

    if (picture == -1)
        return;
    sub_19D70(1);
    texture = texGetId(picture);
    colour = ((unsigned int)(menu->alpha * 127.0f) << 24) | 0x7F7F7F;
    sub_1ED50(texture);
    sub_1BA70(left, rect->y0 + 2.0f, right, rect->y1 - 2.0f, 0, 0, g_texTable->info[texture].width << 4, g_texTable->info[texture].height << 4, colour, colour, colour, colour);
}

static void chosen(Menu *menu)
{
    click();
    online_choose(menu->item, 1);
    refill();
}

/* B on the page of the characters: the host picks another level; the guest stays */
static int unpick(Menu *menu)
{
    if (online_session.hosting) {
        online_hostPick(255, 0);
        refill();
    }
    return 0;
}

static void fillCharacters(Menu *menu)
{
    int i;

    online_shown = what();
    dword_5236C4 = online_players;
    menu->title = "Choose your character";
    menu->unk218 = 80;
    sub_75B70(0xE000, "Choose your character", 75.0f, 0, unpick);
    sub_780E0(0.0f, 3);
    sub_71BE0(1, 2.0f, 32.0f);
    for (i = 0; i < ONLINE_CHARACTERS; i++) {
        MenuItem *item = sub_79D60(characterName(online_characters[online_session.start.mission % 13][i]), i, 0, 19.0f, chosen, drawCharacter);

        item->font = 11;
        item->textX = 3.0f;
    }
    sub_781A0();
    sub_770E0(menu, online_session.start.choice[online_session.slot]);
    sub_771D0(dword_7BB1E8);
}

static void updatePage(Menu *menu)
{
    if (online_session.startDue && online_session.state == ONLINE_CONNECTED) {
        online_beginLevel();
        return;
    }
    if (online_replay.command) {
        online_sessionOpen(online_replay.command == 1);
        online_replay.command = 0;
    }
    if (online_session.hosting && online_session.state == ONLINE_CONNECTED && online_session.next) {
        online_hostPick(online_session.next, online_session.start.difficulty);
        return;
    }
    if (online_session.hosting && online_session.state == ONLINE_CONNECTED && online_session.choosing && online_session.ready[0] && online_session.ready[1]) {
        online_hostStart();
        return;
    }
    if (online_session.state == ONLINE_PLAYING)         /* the menus are closing */
        return;
    if (isChoosing() && (menu->def == &online_characterPage[0] || menu->def == &online_characterPage[1]))
        return;                                 /* what the other one does is not to be seen here */
    if (online_shown != what())
        refill();
    else if (online_session.state == ONLINE_CONNECTED && ++online_second >= 60) {
        online_second = 0;
        setPlayers();                           /* the ping */
    }
}

static void story(Menu *menu) { click(); sub_79B70(ROOT, off_5238E0); }
static void online(Menu *menu) { click(); online_pageOpen(); }
static int storyBack(Menu *menu) { sub_7A7A0(menu); return 0; }

/* the news came while the page was open: it is shown anew */
static void updateStory(Menu *menu)
{
    int *list;

    online_friendsLabel(online_friendsItem);
    if (online_updateNew[0] && !online_updateItem[0]) {
        sub_79B70(ROOT, &online_storyPage[menu->def == &online_storyPage[0]]);
        list = (int *)dword_7BA260[dword_7BA9E0].unk04;
        while (list[0] && (list[list[0]] == (int)&online_storyPage[0] || list[list[0]] == (int)&online_storyPage[1]))
            list[0]--;
    }
}

static void update(Menu *menu) { online_updateOpen(); }

static void fillStory(Menu *menu)
{
    online_friendsStart();
    sub_75B70(0xA000, sub_3D7B0(1030), 65.0f, 0, storyBack);
    menu->unk218 = 9;
    sub_71B10(1, 2.0f, 1, 1);
    sub_71C50(0x32200);
    sub_79D60(sub_3D7B0(dword_5236C4 == 2 ? 1031 : 1030), 0, 0, 0.0f, story, 0);
    sub_71730(sub_71630(), (int)sub_3D7B0(5794));
    sub_79D60("Online Co-op", 1, 0, 0.0f, online, 0);
    sub_71730(sub_71630(), (int)"Play the story with a friend on another Xbox");
    online_friendsLabel(online_friendsItem);
    sub_79D60(online_friendsItem, 2, 0, 0.0f, friends, 0);
    sub_71730(sub_71630(), (int)"Who is playing, invites and messages, with your account on xboxhomebrew.store");
    if (online_updateNew[0]) {
        online_updateLabel(online_updateItem);
        sub_79D60(online_updateItem, 3, 0, 0.0f, update, 0);
        sub_71730(sub_71630(), (int)"There is a newer version of this game");
    }
    sub_771D0(dword_7BB1E8);
    sub_75E70();
}

/* "Story" in the main menu */
void online_story(void) { sub_79B70(ROOT, online_storyPage); }

/* a level was chosen for two players: is it for the other console as well? */
int online_levelChosen(int difficulty)
{
    if (online_session.state != ONLINE_CONNECTED || !online_session.hosting) {
        if (online_session.state == ONLINE_OFF)
            return 0;
        refill();                               /* the other one left in the meantime */
        return 1;
    }
    online_hostPick(frontVars.mission, difficulty);
    refill();
    return 1;
}

/* the menus begin again after a game: with which screen? */
void *online_screenAfter(void *screen) { return online_session.state >= ONLINE_CONNECTED ? online_page : screen; }
