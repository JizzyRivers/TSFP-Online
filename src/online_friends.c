/* the store's side of friends: when it is on the line, what friends see of this console, the results of levels, and the small box for what comes in */
#include <stdio.h>
#include <string.h>
#include "game.h"
#include "level.h"
#include "text.h"
#include "draw.h"
#include "online_link.h"
#include "online_maps.h"
#include "online_friends.h"
#include "online_faces.h"

#define GAME "timesplitters"                    /* the store's name for it */
#define WHITE  0x7F7F7F7F
#define YELLOW 0x7F6A107F
#define RED    0x7F20207F
#define SHOWN 6000                              /* milliseconds */
#define INVITE 300000                           /* as long as the store keeps one */

unsigned long __stdcall online_GetTickCount(void);
int sub_64D60(int stage);                       /* which level of the story, or -1 */
extern void *g_net;                             /* the game's own network: System Link */
extern int online_build;
extern int dword_7DE328;                        /* updates that the level has lasted */
extern void (*dword_7EB2E4)(void);              /* something else draws the whole picture */

char online_friendsMet[SOCIAL_NAME] = "", online_friendsWant[SOCIAL_NAME] = "";
static char online_friendsVersion[12] = "";
static OnlineNews online_friendsNews = { "" };
static char online_friendsNewsWho[SOCIAL_NAME] = "";                /* whose news it is, or empty */
static int online_friendsSlow = 0;
static struct { int seed, round; } online_friendsTold = { 0, 0 };       /* the level that the store has heard of */

/* ---- on the line ---- */

void online_friendsStart(void)
{
    char text[ONLINE_LINK_SIZE + 1];

    if (online_store_running() || g_net)
        return;
    online_mapsLinkText(text);
    sprintf(online_friendsVersion, "%08x", online_build);
    if (online_store_start(GAME, online_friendsVersion, online_mapsStore.name, online_mapsStore.address, (unsigned short)online_mapsStore.port, text)) {
        online_social_messages(&online_store);
        online_facesStart();
    }
    memset(text, 0, sizeof(text));
}

void online_friendsStop(void)
{
    online_store_stop();
    online_friendsNews.on = 0;
    online_friendsWant[0] = 0;
}

social_friend *online_friendsFind(char *name)
{
    int i;

    for (i = 0; i < online_store.count; i++)
        if (!strcmp(online_store.friends[i].name, name))
            return &online_store.friends[i];
    return 0;
}

int online_friendsSend(char *name, char *text)
{
    char utf[SOCIAL_SAY];

    if (strlen(text) * 2 >= sizeof(utf))
        return 0;
    online_textWrite(utf, text, 0);
    return online_social_say(&online_store, name, utf);
}

/* ---- what friends see ---- */

static void tellWhere(void)
{
    char text[80], utf[160];
    int level, state = SOCIAL_MENU, open = 0;

    if (++online_friendsSlow & 31)
        return;
    strcpy(text, "In the menus");
    if (dword_79094C < 100) {
        state = SOCIAL_PLAYING;
        level = byte_7DE455 == 10 ? sub_64D60(dword_79094C) : -1;
        if (level < 0)
            strcpy(text, "Playing");
        else {
            strcpy(text, online_session.state == ONLINE_PLAYING ? "Online co-op: " : g_numPlayers == 2 ? "Co-op: " : "Story: ");
            strncat(text, sub_3D7B0(word_4D1AC0[level].unk00), 34);
        }
    } else if (online_session.state == ONLINE_WAIT) {
        state = SOCIAL_LOBBY;
        open = online_session.hosting;
        strcpy(text, "Waiting for a player");
    } else if (online_session.state == ONLINE_CONNECTED) {
        state = SOCIAL_LOBBY;
        strcpy(text, "Choosing a level");
    }
    online_textWrite(utf, text, 0);
    online_social_at(&online_store, state, utf, open);
}

/* the room is there: the code goes to the friend it was opened for */
static void invite(void)
{
    social_friend *who;

    if (!online_friendsWant[0] || online_session.state == ONLINE_NETWORK || online_session.state == ONLINE_ENTER)
        return;
    if (online_session.state == ONLINE_WAIT && online_session.hosting) {
        who = online_friendsFind(online_friendsWant);
        if (!who || who->online != SOCIAL_HERE)
            online_friendsSay(online_friendsWant, "is not in this game any more", 1);
        else if (!online_social_invite_friend(&online_store, who, online_session.code))
            online_friendsSay(online_friendsWant, "could not be invited. Try it again in a moment", 1);
    }
    online_friendsWant[0] = 0;
}

/* a level was won together. Both consoles say the same numbers, that makes it a sure one */
static void tellResult(void)
{
    char row[2][48], map[4], id[33], shared[48], *rows[2], *code;
    int i, n = 0;

    if (online_session.state != ONLINE_PLAYING || !online_scoreShown() ||
        online_friendsTold.seed == online_session.start.seed && online_friendsTold.round == online_session.round)
        return;
    online_friendsTold.seed = online_session.start.seed;
    online_friendsTold.round = online_session.round;
    memset(shared, 0, sizeof(shared));
    for (code = online_session.hosting ? online_session.code : online_session.typed; *code && n < 16; code++)      /* one of them was typed in by hand */
        if (*code != '-' && *code != ' ')
            shared[n++] = *code >= 'a' && *code <= 'z' ? *code - 32 : *code;
    sprintf(shared + n, "/%d/%d", online_session.start.seed, online_session.round);
    online_social_match_id(id, shared, strlen(shared));
    for (i = 0; i < 2; i++) {
        sprintf(row[i], "score=%d,kills=%d,heads=%d", online_scorePoints(i), online_scores[i].kills, online_scores[i].headshots);
        rows[i] = row[i];
    }
    sprintf(map, "%d", online_session.start.mission % 13 + 1);
    online_social_match(&online_store, id, "story", map, 1, dword_7DE328 / (dword_4E8CEC ? dword_4E8CEC : 60), online_session.slot, (const char *const *)rows, 2);
}

/* ---- the box ---- */

void online_friendsSay(char *head, char *text, int bad)
{
    strncpy(online_friendsNews.head, head, sizeof(online_friendsNews.head) - 1);
    strncpy(online_friendsNews.text, text, sizeof(online_friendsNews.text) - 1);
    online_friendsNews.bad = bad;
    online_friendsNews.cut = 0;
    online_friendsNewsWho[0] = 0;
    online_friendsNews.on = 1;
    online_friendsNews.since = online_GetTickCount();
}

/* the next thing that the store has told */
static void hear(void)
{
    social_event event;
    char name[40], text[80], note[112], out[256];

    while (!online_friendsNews.on && online_social_next(&online_store, &event)) {
        online_textRead(name, sizeof(name), event.name);
        online_textRead(text, sizeof(text), event.text);
        online_textRead(note, sizeof(note), event.note);
        switch (event.type) {
        case SOCIAL_EVENT_NOTE:
            if (event.was)
                sprintf(out, "A voice message, %d seconds. It plays on xboxhomebrew.store", event.was);
            else
                strcpy(out, text);
            online_friendsSay(name, out, 0);
            break;
        case SOCIAL_EVENT_PLAN:
            if (event.number)
                sprintf(out, "In %d minutes: %s", event.number, note);
            else
                sprintf(out, "Starts now: %s", note);
            online_friendsSay(text, out, 0);
            break;
        case SOCIAL_EVENT_CALL:
            online_friendsSay(name, "invites you to play. Go to Story, Friends", 0);
            break;
        case SOCIAL_EVENT_ASKED:
            online_friendsSay(name, "wants to be friends. Go to Story, Friends", 0);
            break;
        case SOCIAL_EVENT_AWARD:
            sprintf(out, "%s   +%d", note, event.number);
            online_friendsSay(text, out, 0);
            break;
        case SOCIAL_EVENT_BEST:
            if (!strcmp(event.name, "story")) {
                sprintf(out, "%d points in this level", event.number);
                online_friendsSay("Your best one yet", out, 0);
            }
            break;
        case SOCIAL_EVENT_MET:
            strncpy(online_friendsMet, event.name, sizeof(online_friendsMet) - 1);
            break;
        case SOCIAL_EVENT_ERROR:
            online_friendsSay("That did not work", text, 1);
            break;
        case SOCIAL_EVENT_DONE:
            if (!strcmp(event.text, "say"))
                online_friendsSay(name, "has your message", 0);
            else if (!strcmp(event.text, "call"))
                online_friendsSay(name, "has your invite", 0);
            else if (!strcmp(event.note, "friends"))
                online_friendsSay(name, "is your friend now", 0);
            else if (!strcmp(event.note, "asked"))
                online_friendsSay(name, "has been asked", 0);
            if (!strcmp(event.name, online_friendsMet))
                online_friendsMet[0] = 0;
            break;
        }
        if (online_friendsNews.on && (event.type == SOCIAL_EVENT_NOTE || event.type == SOCIAL_EVENT_CALL || event.type == SOCIAL_EVENT_ASKED || event.type == SOCIAL_EVENT_DONE))
            strncpy(online_friendsNewsWho, event.name, sizeof(online_friendsNewsWho) - 1);
    }
}

static void fit(char *text, float width)
{
    int n = strlen(text);

    if (textWidth(text) <= width)
        return;
    while (n > 3 && textWidth(text) > width)
        strcpy(text + --n - 3, "...");
}

static void draw(void)
{
    float w, x, y, gap, high, face, width[2];
    int style, filter, blend, align;

    if (!online_friendsNews.on || online_listShown() || dword_7EB2E4)
        return;
    style = textSetFont(22);
    filter = sub_19D70(1);
    blend = sub_19650(0);
    align = dword_7E7260;
    dword_7E7260 = 0;
    gap = dword_4E8CF0 * 0.03f;
    if (!online_friendsNews.cut) {
        fit(online_friendsNews.head, dword_4E8CF0 * 0.7f);
        fit(online_friendsNews.text, dword_4E8CF0 * 0.7f);
        online_friendsNews.cut = 1;
    }
    width[0] = textWidth(online_friendsNews.head);
    width[1] = textWidth(online_friendsNews.text);
    w = (width[0] > width[1] ? width[0] : width[1]) + gap * 2.0f;
    high = flt_7E7264;
    face = online_friendsNewsWho[0] && online_facePictured(online_friendsNewsWho) ? high * 2.4f : 0.0f;
    if (face > 0.0f)
        w += face + gap * 0.5f;
    x = (dword_4E8CF0 - w) * 0.5f;
    y = dword_4E8CF4 * 0.08f;
    sub_1EFB0((int)x, (int)y, (int)(x + w), (int)(y + high * 3.0f), 90);
    if (face > 0.0f) {
        online_faceDraw(online_friendsNewsWho, x + high * 0.3f, y + high * 0.3f, face, 0x7F);
        x += face + gap * 0.5f;
    }
    sub_42130(x + gap, y + high * 0.5f, online_friendsNews.head, online_friendsNews.bad ? RED : YELLOW, 0x0000005F);
    sub_42130(x + gap, y + high * 1.5f, online_friendsNews.text, WHITE, 0x0000005F);
    dword_7E7260 = align;
    sub_19650(blend);
    sub_19D70(filter);
    textSetFont(style);
}

/* the network calls are all made by the thread that draws. That of the loading screen only uses the connection with the other console, which has its own socket */
void online_friendsFrame(void)
{
    unsigned long now = online_GetTickCount();

    if (online_store_running()) {
        online_store_poll();
        while (online_store.invites && now - online_store.calls[0].at > INVITE)
            online_social_invite_done(&online_store, online_store.calls[0].id);
        tellWhere();
        invite();
        tellResult();
    }
    if (online_friendsNews.on && now - online_friendsNews.since > SHOWN)
        online_friendsNews.on = 0;
    if (dword_79094C < 100 && (g_gameFlags & 0x20000000))       /* a scene of the story: it waits until that is over */
        return;
    hear();
    draw();
}
