#ifndef ONLINE_HTTP_H
#define ONLINE_HTTP_H
/* One request at a time over plain HTTP; nothing waits: call online_httpPoll in every frame. The network is that of netplay/game/online_net.c,
   which only one user can have: never while a game with another console is open */
enum { HTTP_IDLE, HTTP_BUSY, HTTP_DONE, HTTP_FAILED };
typedef struct OnlineHttp {
    int state, status;                          /* 200, 404 ... */
    int length, total;                          /* bytes that came; X-Total, or -1 */
} OnlineHttp;
extern OnlineHttp online_http;

int  online_httpNet(const char *name, int port, const unsigned char *address);     /* starts the network at first; 0 not yet, 1 ready, 2 cable, 3 no address, 4 no name, 5 other */
int  online_httpRandom(void *out, int size);                                        /* only when it is ready */
/* head: the request with the empty line at its end. The answer goes to out, at most room bytes; one that is longer fails.
   head, body and out stay in use until it is done */
void online_httpStart(const char *head, const void *body, int bodySize, void *out, int room);
int  online_httpPoll(void);
void online_httpStop(void);                                                         /* drops a request */
void online_httpClose(void);                                                        /* and the network */
#endif
