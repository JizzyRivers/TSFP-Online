/* direct play: the console that hosts is the server of its own room, with the packets of netplay/PROTOCOL.md, so that the library stays as it is.
   What the library here sends to "the server" is answered at once and waits in online_queue; the guest's library takes this console for its server.
   Game data goes between the two only, sealed as always. One guest, no memory of its own beyond this file */
#include <string.h>
#include "online_session.h"

enum { HELLO = 1, CHALLENGE, ENTER, ENTERED, PROBLEM, KEEP, STATE, LEAVE, RELAY, RELAYED };
#define COOKIES 8
#define QUEUE 6
#define SILENCE 12000                           /* ms: longer than the 10 s after which the library gives up */
#define WRONG 30                                /* wrong codes a minute, from everybody together */

typedef struct Member { int used; np_address from; unsigned char nonce[8], token[16], key[32]; unsigned long seen; } Member;

static struct { np_address from; unsigned char cookie[16]; } online_cookies[COOKIES] = { 0 };
static struct { int size; unsigned char data[1500]; } online_queue[QUEUE] = { 0 };
static unsigned char online_relayed[1500] = { 0 };
static Member online_members[2] = { 0 };        /* the host, the guest */
static struct { int first, count, cookie, wrong; unsigned long since; unsigned char room[4], verifier[16], title[4], build[4]; } online_room = { 0 };

static np_address self(void)
{
    np_address a;

    a.ip[0] = 127;
    a.ip[1] = a.ip[2] = 0;
    a.ip[3] = 1;
    a.port = ONLINE_PORT;
    return a;
}

static int same(np_address *a, np_address *b) { return a->port == b->port && !memcmp(a->ip, b->ip, 4); }

/* in the same time wherever the difference is */
static int equal(unsigned char *a, unsigned char *b, int size)
{
    int i, other = 0;

    for (i = 0; i < size; i++)
        other |= a[i] ^ b[i];
    return !other;
}

static void answer(np_address *to, unsigned char *data, int type, int size)
{
    np_address me = self();
    int at;

    data[0] = 'H';
    data[1] = 'X';
    data[2] = 1;
    data[3] = type;
    if (!same(to, &me)) {
        online_net_send(0, to, data, size);
        return;
    }
    if (online_room.count == QUEUE)             /* lost, as on the way */
        return;
    at = (online_room.first + online_room.count++) % QUEUE;
    online_queue[at].size = size;
    memcpy(online_queue[at].data, data, size);
}

static unsigned char *cookieOf(np_address *from)
{
    int i;

    for (i = 0; i < COOKIES; i++)
        if (online_cookies[i].from.port && same(&online_cookies[i].from, from))
            return online_cookies[i].cookie;
    return 0;
}

/* proves that somebody receives at the address he writes from. The guest's stays while others ask */
static void challenge(np_address *from, unsigned char *nonce)
{
    unsigned char out[34], *cookie = cookieOf(from);
    int i;

    if (!cookie) {
        for (i = 0; i < COOKIES; i++) {
            online_room.cookie = (online_room.cookie + 1) % COOKIES;
            if (!(online_members[0].used && same(&online_cookies[online_room.cookie].from, &online_members[0].from)) &&
                !(online_members[1].used && same(&online_cookies[online_room.cookie].from, &online_members[1].from)))
                break;
        }
        cookie = online_cookies[online_room.cookie].cookie;
        if (!online_net_random(0, cookie, 16))
            return;
        online_cookies[online_room.cookie].from = *from;
    }
    memcpy(out + 4, nonce, 8);
    memcpy(out + 12, cookie, 16);
    memcpy(out + 28, from->ip, 4);
    out[32] = (unsigned char)from->port;
    out[33] = (unsigned char)(from->port >> 8);
    answer(from, out, CHALLENGE, sizeof(out));
}

static void problem(np_address *from, unsigned char *nonce, int code)
{
    unsigned char out[13];

    memcpy(out + 4, nonce, 8);
    out[12] = code;
    answer(from, out, PROBLEM, sizeof(out));
}

/* the other one's key. No addresses: they need not look for a way, this is it */
static void sendState(int slot)
{
    Member *to = &online_members[slot], *other = &online_members[1 - slot];
    unsigned char out[59];

    if (!to->used)
        return;
    memset(out, 0, sizeof(out));
    memcpy(out + 4, to->nonce, 8);
    out[12] = other->used;
    out[13] = 1 - slot;
    memcpy(out + 15, other->key, 32);
    answer(&to->from, out, STATE, other->used ? 59 : 13);
}

static void sendEntered(int slot)
{
    unsigned char out[30];

    memcpy(out + 4, online_members[slot].nonce, 8);
    out[12] = slot;
    out[13] = 2;
    memcpy(out + 14, online_members[slot].token, 16);
    answer(&online_members[slot].from, out, ENTERED, sizeof(out));
}

static void enter(np_address *from, unsigned char *p, int here)
{
    unsigned char *cookie = cookieOf(from), *nonce = p + 4;
    int slot = here ? 0 : 1;
    unsigned long now = online_net_milliseconds(0);
    Member *m = &online_members[slot];

    if (!cookie || !equal(cookie, p + 12, 16)) {
        challenge(from, nonce);
        return;
    }
    if (here) {
        memcpy(online_room.title, p + 30, 4);
        memcpy(online_room.build, p + 34, 4);
        memcpy(online_room.room, p + 38, 4);
        memcpy(online_room.verifier, p + 42, 16);
    } else {
        if (now - online_room.since > 60000) {
            online_room.since = now;
            online_room.wrong = 0;
        }
        if (online_room.wrong >= WRONG) {
            problem(from, nonce, NP_ERROR_BUSY);
            return;
        }
        if (p[28] != 2 || !online_members[0].used || !(equal(online_room.room, p + 38, 4) & equal(online_room.verifier, p + 42, 16))) {
            online_room.wrong++;
            problem(from, nonce, NP_ERROR_BAD_CODE);
            return;
        }
        if (memcmp(online_room.title, p + 30, 4) || memcmp(online_room.build, p + 34, 4)) {
            problem(from, nonce, memcmp(online_room.title, p + 30, 4) ? NP_ERROR_TITLE : NP_ERROR_BUILD);
            return;
        }
    }
    if (m->used && equal(m->nonce, nonce, 8) && equal(m->key, p + 58, 32)) {        /* the answer was lost: once more */
        m->from = *from;
        m->seen = now;
        sendEntered(slot);
        return;
    }
    if (m->used) {
        problem(from, nonce, NP_ERROR_FULL);
        return;
    }
    if (!online_net_random(0, m->token, 16))
        return;
    m->used = 1;
    m->from = *from;
    m->seen = now;
    memcpy(m->nonce, nonce, 8);
    memcpy(m->key, p + 58, 32);
    sendEntered(slot);
    sendState(0);
    sendState(1);
}

/* a packet for the server, from the guest or (here) from the library of this console */
static void serve(np_address *from, unsigned char *p, int size, int here)
{
    int slot = here ? 0 : 1;
    Member *m = &online_members[slot];
    unsigned char *cookie;

    if (p[2] != 1) {
        if (p[3] == HELLO && size >= 64)
            problem(from, p + 4, NP_ERROR_VERSION);
        return;
    }
    switch (p[3]) {
    case HELLO:
        if (size >= 64)
            challenge(from, p + 4);
        break;
    case ENTER:
        if (size >= 97)
            enter(from, p, here);
        break;
    case KEEP:
        if (size < 36 || !m->used || !equal(m->token, p + 20, 16))
            break;
        cookie = cookieOf(from);
        if (!cookie || !equal(cookie, p + 4, 16)) {     /* its router gave it another port */
            challenge(from, m->nonce);
            break;
        }
        m->from = *from;
        m->seen = online_net_milliseconds(0);
        sendState(slot);
        break;
    case RELAY:
        if (size < 22 || size > sizeof(online_relayed) || !m->used || !equal(m->token, p + 4, 16) || !same(&m->from, from) || p[20] != 1 - slot || !online_members[1 - slot].used)
            break;
        online_relayed[4] = slot;
        memcpy(online_relayed + 5, p + 21, size - 21);
        answer(&online_members[1 - slot].from, online_relayed, RELAYED, size - 16);
        break;
    case LEAVE:
        if (size >= 20 && m->used && equal(m->token, p + 4, 16)) {
            m->used = 0;
            sendState(1 - slot);
        }
        break;
    }
}

static void hostSend(void *user, const np_address *to, const void *data, int size)
{
    np_address me = self();

    if (same((np_address *)to, &me))
        serve(&me, (unsigned char *)data, size, 1);
    else
        online_net_send(user, to, data, size);
}

static int hostReceive(void *user, np_address *from, void *buffer, int capacity)
{
    int tries, size;
    unsigned char *p = buffer;

    if (online_members[1].used && online_net_milliseconds(0) - online_members[1].seen > SILENCE)
        online_members[1].used = 0;
    for (tries = 0; tries < 16; tries++) {
        if (online_room.count) {
            size = online_queue[online_room.first].size;
            if (size > capacity)
                size = capacity;
            memcpy(buffer, online_queue[online_room.first].data, size);
            online_room.first = (online_room.first + 1) % QUEUE;
            online_room.count--;
            *from = self();
            return size;
        }
        size = online_net_receive(user, from, buffer, capacity);
        if (size <= 0)
            return 0;
        if (size >= 4 && p[0] == 'H' && p[1] == 'X' && !same(from, &online_members[0].from))
            serve(from, p, size, 0);
    }
    return 0;
}

void online_hostBegin(np_config *config)
{
    memset(online_cookies, 0, sizeof(online_cookies));
    memset(online_members, 0, sizeof(online_members));
    memset(&online_room, 0, sizeof(online_room));
    online_members[0].from = self();
    online_room.since = online_net_milliseconds(0);
    config->server = self();
    config->platform.send = hostSend;
    config->platform.receive = hostReceive;
}
