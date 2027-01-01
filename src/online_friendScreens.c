/* "Friends" in the page of the story: who is there, invites, messages, game nights. What the lines show is copied when a page is filled: the store may
   send something new at any time, and then the page is filled again */
#include <stdio.h>
#include <string.h>
#include "game.h"
#include "sound.h"
#include "frontvars.h"
#include "menucalls.h"
#include "text.h"
#include "online_maps.h"
#include "online_friends.h"
#include "online_faces.h"
#include "draw.h"

#define ROOT dword_7613E4
#define JOIN 100                                /* ids of the invites */
#define TYPED 38                                /* letters of a message that is typed in: one line of the keyboard */
#define READY 6

enum { FRIENDS_START, FRIENDS_LIST, FRIENDS_ONE, FRIENDS_DROP, FRIENDS_NOTES, FRIENDS_NOTE, FRIENDS_READY, FRIENDS_ASKS, FRIENDS_ASK, FRIENDS_PLANS, FRIENDS_KEYS, FRIENDS_PAGES };
enum { START_LIST, START_NOTES, START_ASKS, START_PLANS, START_ADD, START_MET };
enum { ONE_INVITE, ONE_WRITE, ONE_READY, ONE_DROP };

unsigned long __stdcall online_GetTickCount(void);
void sub_71730(void *item, int help);
Menu *sub_7D090(Menu *parent, char *text, int max, float width, int *value, int flags, void *done, void *cancel);
static void fillFriends(Menu *menu), updateFriends(Menu *menu), fillKeys(Menu *menu);

MenuDef online_friendsPage[2] = { { fillFriends, updateFriends, 0, 0 }, { fillFriends, updateFriends, 0, 0 } };      /* the same twice: a page that is open is not filled again */
MenuDef online_friendsKeys[1] = { { fillKeys, 0, 0, 0 } };
static int online_friendsNow = 0, online_friendsTurn = 0;
static unsigned int online_friendsSum = 0;      /* of what the page shows */
static int online_friendsLines[FRIENDS_PAGES];  /* where the cursor was on each page: the id of the line */
static int online_friendsFrom = 0;              /* the page that a message is written from */
static int online_friendsAdd = 0;               /* the keyboard is for a name, not for a message */
static char online_friendsWho[SOCIAL_NAME] = "", online_friendsWhoShown[SOCIAL_NAME] = "";
static struct { char name[SOCIAL_NAME], shown[SOCIAL_NAME], row[96], help[128]; } online_friendsLine[SOCIAL_FRIENDS];
static struct { char id[9], code[SOCIAL_CODE], text[64]; } online_friendsCall[SOCIAL_CALLS];
static social_note online_friendsNotes[SOCIAL_NOTES], online_friendsNote;
static char online_friendsText[640], online_friendsTyped[64], online_friendsStarts[4][64];
static char *online_friendsReady[READY] = { "Want to play some co-op?", "On my way!", "Give me 5 minutes", "Not now, maybe later", "Good game!", "Same time tomorrow?" };

static void click(void)
{
    SoundRequest request;

    sub_45390(&request);
    request.id = 3358;
    sub_45820(&request);
}

int online_friendsIsPage(int def) { return def == (int)&online_friendsPage[0] || def == (int)&online_friendsPage[1] || def == (int)online_friendsKeys; }

/* shows the page anew; what the game goes back to from ours stays what it was */
static void show(void)
{
    int *list;

    online_friendsTurn = !online_friendsTurn;
    sub_79B70(ROOT, online_friendsNow == FRIENDS_KEYS ? online_friendsKeys : &online_friendsPage[online_friendsTurn]);
    list = (int *)dword_7BA260[dword_7BA9E0].unk04;
    while (list[0] && online_friendsIsPage(list[list[0]]))
        list[0]--;
}

static void go(int page) { online_friendsNow = page; show(); }

void online_friendsOpen(void)
{
    click();
    memset(online_friendsLines, 0, sizeof(online_friendsLines));
    if (online_store.invites)
        online_friendsLines[FRIENDS_START] = JOIN + online_store.invites - 1;      /* the newest one */
    online_friendsStart();                      /* it may be linked by now */
    go(FRIENDS_START);
}

void online_friendsLabel(char *out)
{
    int waits = online_store.unread + online_store.asked + online_store.invites;

    if (waits > 0)
        sprintf(out, "Friends (%d new)", waits);
    else
        strcpy(out, "Friends");
}

static unsigned int add(unsigned int sum, const void *data, int size)
{
    const unsigned char *p = (const unsigned char *)data;

    while (size--)
        sum = (sum ^ *p++) * 16777619;
    return sum;
}

/* on the line, but it has not answered for a while: the library has forgotten the friends by then, and goes on trying */
static int isLost(void) { return online_store.state == SOCIAL_ON && online_store.failures > 2; }

static unsigned int addText(unsigned int sum, const char *text) { return add(sum, text, strlen(text) + 1); }

/* everything of the store that the page shows, as one number */
static unsigned int what(void)
{
    unsigned int sum = add(2166136261u, &online_store.state, 4);
    int i, all = online_friendsNow == FRIENDS_LIST, there = 0, running = online_store_running() + isLost();

    sum = add(sum, &running, 4);
    switch (online_friendsNow) {
    case FRIENDS_START:
        sum = add(sum, &online_store.unread, 4);
        sum = add(sum, &online_store.asked, 4);
        sum = add(sum, &online_store.plans, 4);
        sum = addText(sum, online_friendsMet);
        for (i = 0; i < online_store.invites; i++)
            sum = addText(sum, online_store.calls[i].id);
        for (i = 0; i < online_store.count; i++)
            there += online_store.friends[i].online != SOCIAL_AWAY;
        sum = add(sum, &there, 4);
        break;
    case FRIENDS_LIST:
    case FRIENDS_ONE:
        for (i = 0; i < online_store.count; i++) {
            social_friend *who = &online_store.friends[i];

            if (!all && strcmp(who->name, online_friendsWho))
                continue;
            sum = addText(sum, who->name);
            sum = add(sum, &who->online, 4);
            sum = addText(sum, who->text);
            sum = addText(sum, who->game);
        }
        break;
    case FRIENDS_NOTES:
        sum = add(sum, &online_store.unread, 4);
        for (i = 0; i < online_store.notes; i++)
            sum = add(sum, &online_store.note[i].id, 4);
        break;
    case FRIENDS_ASKS:
        for (i = 0; i < online_store.asked; i++)
            sum = addText(sum, online_store.asks[i]);
        break;
    case FRIENDS_PLANS:
        for (i = 0; i < online_store.plans; i++) {
            sum = addText(sum, online_store.plan[i].id);
            sum = add(sum, &online_store.plan[i].minutes, 4);
        }
        break;
    case FRIENDS_NOTE: case FRIENDS_READY: case FRIENDS_ASK: case FRIENDS_DROP:
        sum = 0;                                /* they are about a copy */
        break;
    }
    return sum;
}

/* B: one page back */
static int friendsBack(Menu *menu)
{
    switch (online_friendsNow) {
    case FRIENDS_START:
        if (online_session.state != ONLINE_OFF)
            online_pageShow();
        else
            sub_7A7A0(menu);
        return 0;
    case FRIENDS_ONE: online_friendsNow = FRIENDS_LIST; break;
    case FRIENDS_DROP: online_friendsNow = FRIENDS_ONE; break;
    case FRIENDS_NOTE: online_friendsNow = online_store.notes ? FRIENDS_NOTES : FRIENDS_START; break;
    case FRIENDS_READY: online_friendsNow = online_friendsFrom; break;
    case FRIENDS_ASK: online_friendsNow = online_store.asked ? FRIENDS_ASKS : FRIENDS_START; break;
    default: online_friendsNow = FRIENDS_START; break;
    }
    show();
    return 0;
}

static void setWho(const char *name)
{
    memset(online_friendsWho, 0, sizeof(online_friendsWho));
    strncpy(online_friendsWho, name, sizeof(online_friendsWho) - 1);
    online_textRead(online_friendsWhoShown, sizeof(online_friendsWhoShown), online_friendsWho);
}

static void busy(void) { online_friendsSay("One moment", "Too much is still on its way to the store. Try it again", 1); }

static void word(char *what, char *name)
{
    if (!online_social_friend_word(&online_store, what, name))
        busy();
}

/* ---- what the lines do ---- */

/* the code of an invite is what another console says: only what a code can have goes on */
static void joinRoom(int line)
{
    char *code = online_friendsCall[line].code;
    int n;

    online_social_invite_done(&online_store, online_friendsCall[line].id);
    for (n = 0; code[n]; n++)
        if (!(code[n] >= 'A' && code[n] <= 'Z' || code[n] >= '0' && code[n] <= '9' || code[n] == '-'))
            break;
    if (code[n] || !n || n > 14) {
        online_friendsSay("That did not work", "This invite makes no sense", 1);
        show();
        return;
    }
    online_routeLoad();
    online_route.kind = ROUTE_STORE;            /* invites are for the rooms of the public server. Not saved */
    online_sessionLeave();
    strcpy(online_session.typed, code);
    online_sessionOpen(0);
    online_pageOpen();
}

static void startChosen(Menu *menu)
{
    click();
    if (menu->item >= JOIN) {
        joinRoom(menu->item - JOIN);
        return;
    }
    online_friendsLines[FRIENDS_START] = menu->item;
    switch (menu->item) {
    case START_LIST: online_friendsWho[0] = 0; go(FRIENDS_LIST); break;
    case START_NOTES: online_friendsLines[FRIENDS_NOTES] = 0; go(FRIENDS_NOTES); break;
    case START_ASKS: online_friendsLines[FRIENDS_ASKS] = 0; go(FRIENDS_ASKS); break;
    case START_PLANS: go(FRIENDS_PLANS); break;
    case START_ADD: online_friendsAdd = 1; go(FRIENDS_KEYS); break;
    case START_MET:
        word("ask", online_friendsMet);
        online_friendsMet[0] = 0;
        online_friendsLines[FRIENDS_START] = 0;
        show();
        break;
    }
}

static void friendChosen(Menu *menu)
{
    click();
    online_friendsLines[FRIENDS_ONE] = 0;
    setWho(online_friendsLine[menu->item].name);
    go(FRIENDS_ONE);
}

static void inviteChosen(void)
{
    if (online_session.state >= ONLINE_NETWORK && online_session.state <= ONLINE_WAIT) {       /* a room is open already */
        if (!online_session.hosting || online_route.kind != ROUTE_STORE) {
            online_friendsSay("Not from this room", "Friends can be invited to a room of your own on xboxhomebrew.store", 1);
            return;
        }
    } else {
        online_routeLoad();
        online_route.kind = ROUTE_STORE;
        online_sessionOpen(1);
    }
    strcpy(online_friendsWant, online_friendsWho);
    online_pageOpen();
}

static void oneChosen(Menu *menu)
{
    click();
    online_friendsLines[FRIENDS_ONE] = menu->item;
    online_friendsFrom = FRIENDS_ONE;
    switch (menu->item) {
    case ONE_INVITE: inviteChosen(); break;
    case ONE_WRITE: online_friendsAdd = 0; go(FRIENDS_KEYS); break;
    case ONE_READY: go(FRIENDS_READY); break;
    case ONE_DROP: go(FRIENDS_DROP); break;
    }
}

static void dropChosen(Menu *menu)
{
    click();
    if (menu->item) {
        word("drop", online_friendsWho);
    }
    go(menu->item ? FRIENDS_LIST : FRIENDS_ONE);
}

static void noteChosen(Menu *menu)
{
    int i = 0;

    click();
    online_friendsLines[FRIENDS_NOTES] = 0;     /* it leaves the list */
    while (i < menu->item && strcmp(online_friendsNotes[i].from, online_friendsNotes[menu->item].from))
        i++;
    online_friendsNote = online_friendsNotes[i];        /* the oldest of theirs first: what is before a read one counts as read */
    setWho(online_friendsNote.from);
    online_social_read(&online_store, &online_friendsNote);
    go(FRIENDS_NOTE);
}

static void answerChosen(Menu *menu)
{
    click();
    online_friendsFrom = FRIENDS_NOTE;
    online_friendsAdd = 0;
    if (menu->item == 2)
        friendsBack(menu);
    else
        go(menu->item ? FRIENDS_READY : FRIENDS_KEYS);
}

/* where a message leads that was sent */
static int after(void) { return online_friendsFrom == FRIENDS_ONE ? FRIENDS_ONE : online_store.notes ? FRIENDS_NOTES : FRIENDS_START; }

static void readyChosen(Menu *menu)
{
    click();
    if (!online_friendsSend(online_friendsWho, online_friendsReady[menu->item]))
        busy();
    go(after());
}

static void askChosen(Menu *menu)
{
    click();
    setWho(online_friendsLine[menu->item].name);
    online_friendsLines[FRIENDS_ASKS] = 0;
    go(FRIENDS_ASK);
}

static void askAnswered(Menu *menu)
{
    click();
    word(menu->item ? "no" : "yes", online_friendsWho);
    go(FRIENDS_START);
}

static void okay(Menu *menu) { click(); friendsBack(menu); }

static int isEmpty(char *text)
{
    while (*text == ' ')
        text++;
    return !*text;
}

static void typed(Menu *menu)
{
    char utf[SOCIAL_NAME * 2 + 24];

    if (isEmpty(online_friendsTyped))
        ;
    else if (online_friendsAdd) {
        online_textWrite(utf, online_friendsTyped, 0);
        word("ask", utf);
    } else if (!online_friendsSend(online_friendsWho, online_friendsTyped))
        busy();
    go(online_friendsAdd ? FRIENDS_START : after());
}

static void untyped(Menu *menu) { go(online_friendsAdd ? FRIENDS_START : online_friendsFrom); }

static void fillKeys(Menu *menu)
{
    online_friendsTyped[0] = 0;
    sub_75B70(0, online_friendsAdd ? "Name on xboxhomebrew.store" : online_friendsWhoShown, 0.0f, 0, 0);
    sub_7D090(menu, online_friendsTyped, online_friendsAdd ? SOCIAL_NAME - 1 : TYPED, 60.0f, 0, 0, typed, untyped);
    sub_75E70();
}

/* ---- what is on the pages ---- */

static void begin(Menu *menu, char *title)
{
    sub_75B70(0xA000, title, 65.0f, 0, friendsBack);
    menu->unk218 = 9;
    sub_71B10(1, 2.0f, 1, 1);
    sub_71C50(0x32200);
}

static void end(Menu *menu, int line)
{
    MenuItem *item;

    for (item = menu->items; item && item->id != line; item = item->next)
        ;
    if (item)
        sub_77110(menu, line);
    else
        sub_770E0(menu, 0);                     /* that line is not there now: the first one that can be chosen. Without this there is no cursor at all */
    sub_771D0(dword_7BB1E8);
    sub_75E70();
}

static void addLine(char *text, int id, void *callback, char *help)
{
    sub_79D60(text, id, 0, 0.0f, callback, 0);
    if (help)
        sub_71730(sub_71630(), (int)help);
}

static void addBlock(char *text) { sub_79D60(text, -1, 0x32C04, 0.0f, 0, 0); }

/* a page that only says something */
static void message(Menu *menu, char *title, char *text)
{
    begin(menu, title);
    addBlock(text);
    addLine("OK", 0, okay, 0);
    end(menu, 0);
}

static void doing(char *out, social_friend *who)
{
    char text[64];

    if (who->online == SOCIAL_AWAY) {
        strcpy(out, "Not there");
        return;
    }
    online_textRead(text, sizeof(text), who->online == SOCIAL_HERE ? who->text : who->game);
    if (who->online == SOCIAL_HERE)
        strcpy(out, text[0] ? text : "In this game");
    else
        sprintf(out, "Plays %s", text[0] ? text : "another game");
}

static void fillStart(Menu *menu)
{
    char name[SOCIAL_NAME], title[64];
    int i, there = 0;

    if (online_store.state != SOCIAL_ON || isLost()) {
        message(menu, "Friends", isLost() ? "xboxhomebrew.store does not answer.\n\nThis Xbox goes on trying by itself." :
            online_store.state == SOCIAL_NOT_LINKED ? "This Xbox is not linked to an account yet.\n\nLink it with Proteus, then the friends you have on xboxhomebrew.store are here too." :
            online_store.state == SOCIAL_REFUSED ? "The store does not know this Xbox any more.\n\nLink it again with Proteus." :
            online_store_running() ? "Connecting..." : "The network could not be started. Is the cable connected?");
        return;
    }
    for (i = 0; i < online_store.count; i++)
        there += online_store.friends[i].online != SOCIAL_AWAY;
    begin(menu, "Friends");
    for (i = 0; i < online_store.invites; i++) {
        strcpy(online_friendsCall[i].id, online_store.calls[i].id);
        strcpy(online_friendsCall[i].code, online_store.calls[i].code);
        online_textRead(name, sizeof(name), online_store.calls[i].from);
        sprintf(online_friendsCall[i].text, "Join %s", name);
        addLine(online_friendsCall[i].text, JOIN + i, startChosen, "You are invited: straight into the room, without a code");
    }
    sprintf(online_friendsStarts[0], there ? "My friends (%d there)" : "My friends", there);
    addLine(online_friendsStarts[0], START_LIST, startChosen, "Who is playing, invite somebody, write a message");
    sprintf(online_friendsStarts[1], online_store.unread ? "Messages (%d new)" : "Messages", online_store.unread);
    addLine(online_friendsStarts[1], START_NOTES, startChosen, "What your friends have written");
    if (online_store.asked) {
        sprintf(online_friendsStarts[2], "Friend requests (%d)", online_store.asked);
        addLine(online_friendsStarts[2], START_ASKS, startChosen, "Who wants to be your friend");
    }
    if (online_store.plans)
        addLine("Game nights", START_PLANS, startChosen, "The ones you said yes to that are near");
    if (online_friendsMet[0]) {
        online_textRead(name, sizeof(name), online_friendsMet);
        sprintf(online_friendsStarts[3], "Add %s", name);
        addLine(online_friendsStarts[3], START_MET, startChosen, "You have just played together");
    }
    online_textRead(title, 40, online_store.user);
    sprintf(online_friendsText, "By the name on xboxhomebrew.store. You are %s", title);
    addLine("Add a friend", START_ADD, startChosen, online_friendsText);
    i = online_friendsLines[FRIENDS_START];
    if (i == START_ASKS && !online_store.asked || i == START_PLANS && !online_store.plans || i == START_MET && !online_friendsMet[0])
        i = 0;
    end(menu, i);
}

/* a list that scrolls, with the small letters of the saves */
static void beginList(Menu *menu, char *title)
{
    menu->title = title;
    menu->unk218 = 80;
    sub_75B70(0xE000, title, 75.0f, 0, friendsBack);
    sub_780E0(48.0f, 0);
    sub_71BE0(1, 2.0f, 4.0f);
}

typedef struct ItemPlace { Rect all, inside; } ItemPlace;       /* as in the game's menu.c */

/* a line of a list with a face: picture, name in its colour, and behind it what they do */
static void drawLine(Menu *menu, MenuItem *item, ItemPlace *place)
{
    float high = place->all.y1 - place->all.y0, size = high - 4.0f, x = place->all.x0 + 8.0f, y;
    int colour, shadow, align = dword_7E7260;

    if (item->id < 0 || item->id >= SOCIAL_FRIENDS)
        return;
    sub_75F60(menu, item, &colour, &shadow);
    textSetFont(item->font);
    online_faceDraw(online_friendsLine[item->id].name, x, place->all.y0 + 2.0f, size, colour & 0x7F);
    sub_19D70(1);
    sub_19650(0);
    dword_7E7260 = 0;
    y = place->all.y0 + (high - flt_7E7264) * 0.5f;
    x += size + 8.0f;
    sub_42130(x, y, online_friendsLine[item->id].shown, online_faceColour(online_friendsLine[item->id].name, colour), shadow);
    if (online_friendsLine[item->id].row[0])
        sub_42130(x + textWidth(online_friendsLine[item->id].shown), y, online_friendsLine[item->id].row, colour, shadow);
    dword_7E7260 = align;
}

/* row: what is written behind the name */
static void addFace(int id, void *callback, char *help)
{
    MenuItem *item = sub_79D60(" ", id, 0x4000, 4.8f, callback, drawLine);

    item->font = 21;
    sub_71730(item, (int)help);
}

/* above what is about one friend: the one of online_friendsWho */
static void drawBig(Menu *menu, MenuItem *item, ItemPlace *place)
{
    float size = place->all.y1 - place->all.y0 - 6.0f;

    textSetFont(item->font);
    online_faceDraw(online_friendsWho, (place->all.x0 + place->all.x1 - size) * 0.5f, place->all.y0 + 6.0f, size, (int)(menu->alpha * 127.0f) & 0x7F);
}

static void addBig(void) { sub_793E0(0, 14.5f, drawBig); }

static void endList(Menu *menu, int line, int count)
{
    sub_781A0();
    sub_770E0(menu, line < count ? line : 0);
    sub_771D0(dword_7BB1E8);
}

static void setLine(int i, const char *name)
{
    memset(online_friendsLine[i].name, 0, SOCIAL_NAME);
    strncpy(online_friendsLine[i].name, name, SOCIAL_NAME - 1);
    online_textRead(online_friendsLine[i].shown, SOCIAL_NAME, name);
}

static void fillList(Menu *menu)
{
    int i, line = 0;

    if (!online_store.count) {
        message(menu, "My friends", "Nobody yet. Add a friend with the name that they have on xboxhomebrew.store.");
        return;
    }
    beginList(menu, "My friends");
    for (i = 0; i < online_store.count; i++) {
        setLine(i, online_store.friends[i].name);
        doing(online_friendsLine[i].help, &online_store.friends[i]);
        if (online_store.friends[i].online == SOCIAL_AWAY)
            online_friendsLine[i].row[0] = 0;
        else
            sprintf(online_friendsLine[i].row, " - %.70s", online_friendsLine[i].help);
        if (!strcmp(online_friendsLine[i].name, online_friendsWho))
            line = i;                           /* the order changes when somebody comes or goes */
        addFace(i, friendChosen, online_friendsLine[i].help);
    }
    endList(menu, line, online_store.count);
}

static void fillOne(Menu *menu)
{
    social_friend *who = online_friendsFind(online_friendsWho);
    const social_look *look;

    if (!who) {
        message(menu, online_friendsWhoShown, "Is not one of your friends any more.");
        return;
    }
    begin(menu, online_friendsWhoShown);
    addBig();
    doing(online_friendsText, who);
    look = online_social_look_of(&online_store, who->name);
    if (look && look->title[0]) {
        char *end = online_friendsText + strlen(online_friendsText);

        *end++ = '\n';
        online_textRead(end, 40, look->title);
    }
    addBlock(online_friendsText);
    if (who->online == SOCIAL_HERE && who->state != SOCIAL_PLAYING && online_session.state != ONLINE_CONNECTED)
        addLine("Invite", ONE_INVITE, oneChosen, "Opens a room for co-op and sends its code");
    addLine("Write a message", ONE_WRITE, oneChosen, "With the keyboard on the screen");
    addLine("Quick message", ONE_READY, oneChosen, "One of a few ready ones");
    addLine("Remove friend", ONE_DROP, oneChosen, 0);
    end(menu, online_friendsLines[FRIENDS_ONE]);
}

static void fillNotes(Menu *menu)
{
    int i, count = online_store.notes;

    if (!count) {
        message(menu, "Messages", online_store.unread ? "The next ones are on their way..." : "Nothing new. Everything you have read is on xboxhomebrew.store.");
        return;
    }
    beginList(menu, "Messages");
    for (i = 0; i < count; i++) {               /* the oldest one first */
        social_note *note = &online_friendsNotes[i];

        *note = online_store.note[i];
        setLine(i, note->from);
        if (note->seconds)
            sprintf(online_friendsLine[i].help, "Voice message, %d seconds", note->seconds);
        else
            online_textRead(online_friendsLine[i].help, sizeof(online_friendsLine[i].help), note->text);
        online_friendsLine[i].row[0] = 0;
        addFace(i, noteChosen, online_friendsLine[i].help);
    }
    endList(menu, online_friendsLines[FRIENDS_NOTES], count);
}

static void fillPlans(Menu *menu)
{
    char title[96], game[64], *out = online_friendsText;
    int i;

    if (!online_store.plans) {
        message(menu, "Game nights", "Nothing in the next hour.");
        return;
    }
    for (i = 0; i < online_store.plans; i++) {
        social_plan *plan = &online_store.plan[i];

        online_textRead(title, sizeof(title), plan->title);
        online_textRead(game, sizeof(game), plan->game);
        out += sprintf(out, "%s%s\n%s\n", i ? "\n" : "", title, game);
        if (plan->minutes > 0)
            out += sprintf(out, "in %d minutes\n", plan->minutes);
        else
            out += sprintf(out, "is on now\n");
    }
    message(menu, "Game nights", online_friendsText);
}

static void fillFriends(Menu *menu)
{
    int i;

    if (online_store.state != SOCIAL_ON || isLost())        /* it went away: that is what the first page says */
        online_friendsNow = FRIENDS_START;
    online_friendsSum = what();
    switch (online_friendsNow) {
    case FRIENDS_START: fillStart(menu); break;
    case FRIENDS_LIST: fillList(menu); break;
    case FRIENDS_ONE: fillOne(menu); break;
    case FRIENDS_NOTES: fillNotes(menu); break;
    case FRIENDS_PLANS: fillPlans(menu); break;
    case FRIENDS_DROP:
        begin(menu, online_friendsWhoShown);
        addBlock("Remove from your friends? What you have written to each other can not be answered any more then.");
        addLine("No", 0, dropChosen, 0);
        addLine("Remove", 1, dropChosen, 0);
        end(menu, 0);
        break;
    case FRIENDS_NOTE:
        begin(menu, online_friendsWhoShown);
        addBig();
        if (online_friendsNote.seconds)
            sprintf(online_friendsText, "A voice message of %d seconds.\n\nIt plays on xboxhomebrew.store/players", online_friendsNote.seconds);
        else
            online_textRead(online_friendsText, sizeof(online_friendsText), online_friendsNote.text);
        addBlock(online_friendsText);
        addLine("Answer", 0, answerChosen, "With the keyboard on the screen");
        addLine("Quick answer", 1, answerChosen, "One of a few ready ones");
        addLine("OK", 2, answerChosen, 0);
        end(menu, 0);
        break;
    case FRIENDS_READY:
        begin(menu, online_friendsWhoShown);
        for (i = 0; i < READY; i++)
            addLine(online_friendsReady[i], i, readyChosen, 0);
        end(menu, 0);
        break;
    case FRIENDS_ASKS:
        if (!online_store.asked) {
            message(menu, "Friend requests", "Nobody is waiting for an answer.");
            break;
        }
        beginList(menu, "Friend requests");
        for (i = 0; i < online_store.asked; i++) {
            setLine(i, online_store.asks[i]);
            online_friendsLine[i].row[0] = 0;
            addFace(i, askChosen, "Wants to be your friend");
        }
        endList(menu, 0, online_store.asked);
        break;
    case FRIENDS_ASK:
        begin(menu, online_friendsWhoShown);
        addBlock("Wants to be your friend. Friends see when you play, and can write to you.");
        addLine("Yes", 0, askAnswered, 0);
        addLine("No", 1, askAnswered, 0);
        end(menu, 0);
        break;
    }
}

static void updateFriends(Menu *menu)
{
    if (online_session.state == ONLINE_CONNECTED) {     /* somebody has come into the room */
        online_pageShow();
        return;
    }
    if (online_store.state == SOCIAL_ON)
        online_social_soon(&online_store, online_GetTickCount() + 1000);
    if (online_friendsSum != what()) {
        if (menu->item >= 0) {
            online_friendsLines[online_friendsNow] = menu->item;
            if (online_friendsNow == FRIENDS_LIST && menu->item < SOCIAL_FRIENDS)
                strcpy(online_friendsWho, online_friendsLine[menu->item].name);
        }
        show();
    }
}
