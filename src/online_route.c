/* the ways to the other console, and what the player typed for them; kept in the game's own folder for its data */
#include <string.h>
#include "online_session.h"
#include "online_http.h"

#define MAGIC 0x31524E4F                        /* "ONR1" */
#define FILE_NAME "T:\\online_route.bin"

void *__stdcall CreateFileA(char *name, unsigned long access, unsigned long share, void *security, unsigned long how, unsigned long flags, void *other);
int   __stdcall ReadFile(void *file, void *data, unsigned long size, unsigned long *got, void *overlapped);
int   __stdcall WriteFile(void *file, void *data, unsigned long size, unsigned long *written, void *overlapped);
int   __stdcall CloseHandle(void *file);

OnlineRoute online_route = { MAGIC, ROUTE_STORE, "", "" };
struct { char name[32]; int port; unsigned char address[4]; } online_server = { "play.xboxhomebrew.store", ONLINE_PORT, { 185, 118, 133, 148 } };
static struct { char name[ONLINE_ADDRESS]; unsigned char ip[4]; int port; } online_target = { "" };     /* online_net.c keeps the name while it looks it up */
static int online_routeLoaded = 0;
static unsigned char online_nowhere[4] = { 127, 0, 0, 1 };

/* "name", "10.0.0.5" or either with ":port"; a comma does as well, because the keyboard has it beside the full stop. A name stays, with ip 0 */
int online_routeRead(char *text, char *name, unsigned char *ip, int *port)
{
    int length = 0, i, dots = 0, digits = 0, value = 0, number = 1;

    memset(ip, 0, 4);
    *port = ONLINE_PORT;
    while (*text == ' ')
        text++;
    for (; *text && *text != ':' && *text != ',' && *text != ' '; text++) {
        char c = *text;

        if (c >= 'A' && c <= 'Z')
            c += 'a' - 'A';
        if (!(c >= 'a' && c <= 'z' || c >= '0' && c <= '9' || c == '.' || c == '-') || length >= ONLINE_ADDRESS - 1)
            return 0;
        name[length++] = c;
    }
    name[length] = 0;
    while (*text == ' ')
        text++;
    if (*text == ':' || *text == ',') {
        for (text++, *port = 0; *text >= '0' && *text <= '9' && *port < 65536; text++)
            *port = *port * 10 + *text - '0';
        if (*port < 1 || *port > 65535)
            return 0;
        while (*text == ' ')
            text++;
    }
    if (*text || !length)
        return 0;
    for (i = 0; i < length; i++)
        if (name[i] != '.' && (name[i] < '0' || name[i] > '9'))
            number = 0;
    if (!number)
        return 1;
    for (i = 0; i <= length; i++)
        if (i < length && name[i] != '.') {
            value = value * 10 + name[i] - '0';
            if (++digits > 3 || value > 255)
                return 0;
        } else {
            if (!digits || dots > 3)
                return 0;
            ip[dots++] = value;
            digits = value = 0;
        }
    name[0] = 0;
    return dots == 4 && ip[0] != 0;
}

void online_routeLoad(void)
{
    OnlineRoute got;
    unsigned long size = 0;
    void *file;

    if (online_routeLoaded)
        return;
    online_routeLoaded = 1;
    file = CreateFileA(FILE_NAME, 0x80000000, 1, 0, 3, 0, 0);
    if (file == (void *)-1)
        return;
    if (ReadFile(file, &got, sizeof(got), &size, 0) && size == sizeof(got) && got.magic == MAGIC && got.kind >= ROUTE_STORE && got.kind <= ROUTE_DIRECT) {
        got.own[ONLINE_ADDRESS - 1] = got.host[ONLINE_ADDRESS - 1] = 0;
        online_route = got;
    }
    CloseHandle(file);
}

void online_routeSave(void)
{
    unsigned long written;
    void *file = CreateFileA(FILE_NAME, 0x40000000, 0, 0, 2, 0x80, 0);

    if (file == (void *)-1)
        return;
    WriteFile(file, &online_route, sizeof(online_route), &written, 0);
    CloseHandle(file);
}

int online_routeStart(int hosting)
{
    online_httpClose();                         /* the maps may still have the network */
    if (online_route.kind == ROUTE_STORE)
        online_net_start(online_server.name, (unsigned short)online_server.port, online_server.address, 0);
    else if (online_route.kind == ROUTE_DIRECT && hosting)
        online_net_start("", ONLINE_PORT, online_nowhere, ONLINE_PORT);
    else {
        if (!online_routeRead(online_route.kind == ROUTE_OWN ? online_route.own : online_route.host, online_target.name, online_target.ip, &online_target.port))
            return 0;
        online_net_start(online_target.name, (unsigned short)online_target.port, online_target.ip, 0);
    }
    return 1;
}
