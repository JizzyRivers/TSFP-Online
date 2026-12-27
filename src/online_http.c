/* requests to the store of the maps, for the SDK's own network library: see online_http.h. The answer is not trusted: every length is checked */
#include <xtl.h>
#include <winsockx.h>
#include "../netplay/game/online_net.h"
#include "online_http.h"

#define QUIET 30000                             /* milliseconds without any progress */
#define CONNECT 8000                            /* and until somebody answers at all */
#define HEAD 4096

enum { ONLINE_CONNECT, ONLINE_SEND, ONLINE_HEAD, ONLINE_BODY };

OnlineHttp online_http = { HTTP_IDLE, 0, 0, -1 };
static struct {
    SOCKET socket;
    int open, step, sent, want, got, headGot, bodySize, room, mine;
    DWORD since;
    const char *head, *body;
    char *out;
} online_httpWork;
static char online_httpHead[HEAD + 1];

int online_httpNet(const char *name, int port, const unsigned char *address)
{
    if (!online_httpWork.mine) {
        online_net_start(name, (uint16_t)port, address, 0);
        online_httpWork.mine = 1;
    }
    switch (online_net_poll()) {
    case ONLINE_NET_STARTING: return 0;
    case ONLINE_NET_READY: return 1;
    case ONLINE_NET_NO_CABLE: online_httpWork.mine = 0; return 2;
    case ONLINE_NET_NO_ADDRESS: online_httpWork.mine = 0; return 3;
    case ONLINE_NET_NO_NAME: online_httpWork.mine = 0; return 4;
    }
    online_httpWork.mine = 0;
    return 5;
}

int online_httpRandom(void *out, int size) { return online_net_random(NULL, out, size); }

void online_httpStop(void)
{
    if (online_httpWork.open)
        closesocket(online_httpWork.socket);
    online_httpWork.open = 0;
    online_http.state = HTTP_IDLE;
}

void online_httpClose(void)
{
    online_httpStop();
    if (online_httpWork.mine)
        online_net_stop();
    online_httpWork.mine = 0;
}

static int online_httpEnd(int state)
{
    online_httpStop();
    online_http.state = state;
    return state;
}

void online_httpStart(const char *head, const void *body, int bodySize, void *out, int room)
{
    SOCKADDR_IN address;
    np_config config;
    u_long yes = 1;

    online_httpStop();
    online_http.status = online_http.length = 0;
    online_http.total = -1;
    online_httpWork.head = head;
    online_httpWork.body = (const char *)body;
    online_httpWork.bodySize = bodySize;
    online_httpWork.out = (char *)out;
    online_httpWork.room = room;
    online_httpWork.step = ONLINE_CONNECT;
    online_httpWork.sent = online_httpWork.got = online_httpWork.headGot = 0;
    online_httpWork.want = -1;
    online_httpWork.since = GetTickCount();
    memset(&config, 0, sizeof(config));
    online_net_config(&config);
    online_httpWork.socket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (online_httpWork.socket == INVALID_SOCKET) {
        online_http.state = HTTP_FAILED;
        return;
    }
    online_httpWork.open = 1;
    online_http.state = HTTP_BUSY;
    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_port = htons(config.server.port);
    memcpy(&address.sin_addr, config.server.ip, 4);
    if (ioctlsocket(online_httpWork.socket, FIONBIO, &yes) ||
        connect(online_httpWork.socket, (const struct sockaddr *)&address, sizeof(address)) && WSAGetLastError() != WSAEWOULDBLOCK)
        online_httpEnd(HTTP_FAILED);
}

/* does the line start with this name, in any case? The value behind it, a number, or -1 */
static int online_httpNumber(const char *line, const char *name)
{
    int value = 0, digits = 0;

    for (; *name; name++, line++)
        if ((*line >= 'A' && *line <= 'Z' ? *line + 32 : *line) != *name)
            return -1;
    while (*line == ' ')
        line++;
    for (; *line >= '0' && *line <= '9' && digits < 9; line++, digits++)
        value = value * 10 + *line - '0';
    return digits && (*line == '\r' || *line == '\n' || *line == ' ') ? value : -1;
}

/* the headers are complete: 0 when they make no sense */
static int online_httpRead(void)
{
    const char *line = online_httpHead;
    int value;

    if (memcmp(line, "HTTP/1.", 7) || line[8] != ' ')
        return 0;
    online_http.status = online_httpNumber(line + 9, "");
    if (online_http.status < 200 || online_http.status > 599)
        return 0;
    while ((line = strchr(line, '\n')) != NULL && *++line) {
        if ((value = online_httpNumber(line, "content-length:")) >= 0)
            online_httpWork.want = value;
        if ((value = online_httpNumber(line, "x-total:")) >= 0)
            online_http.total = value;
        if (!memcmp(line, "Transfer-Encoding:", 18) || !memcmp(line, "transfer-encoding:", 18))
            return 0;                           /* never sent to somebody who speaks HTTP/1.0 */
    }
    return online_httpWork.want <= online_httpWork.room;
}

static int online_httpSome(const char *data, int size)      /* sends on; 1 when all of it is gone, -1 failed */
{
    while (online_httpWork.sent < size) {
        int n = send(online_httpWork.socket, data + online_httpWork.sent, size - online_httpWork.sent, 0);

        if (n <= 0)
            return n < 0 && WSAGetLastError() == WSAEWOULDBLOCK ? 0 : -1;
        online_httpWork.sent += n;
        online_httpWork.since = GetTickCount();
    }
    return 1;
}

int online_httpPoll(void)
{
    int n, k;

    if (online_http.state != HTTP_BUSY)
        return online_http.state;
    if (GetTickCount() - online_httpWork.since > (DWORD)(online_httpWork.step == ONLINE_CONNECT ? CONNECT : QUIET))
        return online_httpEnd(HTTP_FAILED);
    if (online_httpWork.step == ONLINE_CONNECT) {
        struct timeval none = { 0, 0 };
        fd_set can, bad;

        FD_ZERO(&can);
        FD_ZERO(&bad);
        FD_SET(online_httpWork.socket, &can);
        FD_SET(online_httpWork.socket, &bad);
        n = select(0, NULL, &can, &bad, &none);
        if (n < 0 || n && FD_ISSET(online_httpWork.socket, &bad))
            return online_httpEnd(HTTP_FAILED);
        if (!n)
            return HTTP_BUSY;
        online_httpWork.step = ONLINE_SEND;
        online_httpWork.since = GetTickCount();
    }
    if (online_httpWork.step == ONLINE_SEND) {  /* the head, then the body: sent counts from the start of each */
        n = 1;
        if (online_httpWork.head) {
            n = online_httpSome(online_httpWork.head, strlen(online_httpWork.head));
            if (n == 1) {
                online_httpWork.head = NULL;
                online_httpWork.sent = 0;
            }
        }
        if (n == 1)
            n = online_httpSome(online_httpWork.body, online_httpWork.bodySize);
        if (n < 0)
            return online_httpEnd(HTTP_FAILED);
        if (!n)
            return HTTP_BUSY;
        online_httpWork.step = ONLINE_HEAD;
    }
    for (k = 0; k < 32; k++) {
        if (online_httpWork.step == ONLINE_HEAD) {
            char *end;

            n = recv(online_httpWork.socket, online_httpHead + online_httpWork.headGot, HEAD - online_httpWork.headGot, 0);
            if (n > 0) {
                online_httpWork.since = GetTickCount();
                online_httpWork.headGot += n;
                online_httpHead[online_httpWork.headGot] = 0;
                end = strstr(online_httpHead, "\r\n\r\n");
                if (!end) {
                    if (online_httpWork.headGot >= HEAD)
                        return online_httpEnd(HTTP_FAILED);
                    continue;
                }
                n = online_httpWork.headGot - (end + 4 - online_httpHead);
                end[2] = 0;
                if (!online_httpRead() || n > online_httpWork.room)
                    return online_httpEnd(HTTP_FAILED);
                memcpy(online_httpWork.out, end + 4, n);
                online_httpWork.got = n;
                online_httpWork.step = ONLINE_BODY;
                continue;
            }
        } else {
            if (online_httpWork.want >= 0 && online_httpWork.got >= online_httpWork.want) {
                online_http.length = online_httpWork.want;
                return online_httpEnd(HTTP_DONE);
            }
            if (online_httpWork.got >= online_httpWork.room)
                return online_httpEnd(HTTP_FAILED);
            n = recv(online_httpWork.socket, online_httpWork.out + online_httpWork.got, online_httpWork.room - online_httpWork.got, 0);
            if (n > 0) {
                online_httpWork.since = GetTickCount();
                online_httpWork.got += n;
            } else if (n == 0 && online_httpWork.want < 0) {        /* no length was given: that was all */
                online_http.length = online_httpWork.got;
                return online_httpEnd(HTTP_DONE);
            }
        }
        if (n < 0 && WSAGetLastError() == WSAEWOULDBLOCK)
            return HTTP_BUSY;
        if (n <= 0)                             /* closed too early, or broken */
            return online_httpEnd(HTTP_FAILED);
    }
    return HTTP_BUSY;
}
