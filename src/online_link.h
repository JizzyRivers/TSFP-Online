#ifndef ONLINE_LINK_H
#define ONLINE_LINK_H
/* the account on xboxhomebrew.store that this console is linked to. Proteus does the linking and writes the file, every game may read it: LINKING.md of xboxgames-online */
#define ONLINE_LINK_FILE "E:\\XboxHomebrew\\link.txt"
#define ONLINE_LINK_SIZE 160                    /* the file is never longer */

typedef struct OnlineLink {
    char id[5];                                 /* the console's name with the store; empty: not linked */
    char secret[17];                            /* never shown and never sent */
    char user[64];                              /* whose it is, UTF-8 */
} OnlineLink;

int  online_linkRead(OnlineLink *link, const char *text);       /* the text of the file; 0: it is not one, and link is empty */
void online_linkSign(const OnlineLink *link, const char *what, const void *data, int size, char *out);       /* 64 hex digits and a zero */
#endif
