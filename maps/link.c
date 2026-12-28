/* src/online_link.c against the library's own link.c, on the PC. LIB is a clone of xboxgames-online that has client/link.c:
   clang -I LIB/client maps/link.c src/online_link.c LIB/client/link.c LIB/client/monocypher/monocypher.c -o link && ./link */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "link.h"
#include "monocypher/monocypher.h"
#include "../src/online_link.h"

void online_crypto_blake2b_init(void *ctx, unsigned int size) { crypto_blake2b_init(ctx, size); }
void online_crypto_blake2b_update(void *ctx, const void *data, unsigned int size) { crypto_blake2b_update(ctx, data, size); }
void online_crypto_blake2b_final(void *ctx, unsigned char *hash) { crypto_blake2b_final(ctx, hash); }

int main(int count, char **args)
{
    static const char *files[] = { "", "key=ABC\r\n", "user=x", "key=PFNY766L9Q2GVDZGJXHJ\r\nuser=JizzyRivers\r\n", "user=Jos\xC3\xA9\nkey=pfny-766L-9Q2G-VDZG-JXHJ", "key=PFNY766L9Q2GVDZGJXHJX\r\n",
        "key=PFNY766L9Q2GVDZGJXH0\r\n", "\r\n\r\nkey=PFNY766L9Q2GVDZGJXHJ", "key=PFNY766L9Q2GVDZGJXHJ\nkey=no\n", "key=\n", "user=0123456789012345678901234567890123456789012345678901234567890123456789\nkey=PFNY766L9Q2GVDZGJXHJ" };
    static unsigned char data[0x8000];
    OnlineLink ours;
    link_account theirs;
    char a[65], b[65];
    int i, bad = 0;

    for (i = 0; i < (int)(sizeof(files) / sizeof(*files)); i++) {
        int x = online_linkRead(&ours, files[i]), y;

        memset(&theirs, 0, sizeof(theirs));
        y = link_read(&theirs, files[i]);
        if (x != y || strcmp(ours.id, theirs.id) || strcmp(ours.secret, theirs.secret) || strcmp(ours.user, theirs.user))
            bad++, printf("file %d: %d %d\n", i, x, y);
    }
    /* a file with SIZE and its sha-256 on the command line: made by the caller */
    online_linkRead(&ours, files[3]);
    link_read(&theirs, files[3]);
    for (i = 1; i + 1 < count; i += 2) {
        int size = atoi(args[i]), n;

        for (n = 0; n < size; n++)
            data[n] = (unsigned char)(n * 7 + n / 256);
        online_linkSign(&ours, "tsfp upload", data, size, a);
        link_sign(&theirs, "tsfp upload", args[i + 1], b);
        if (strcmp(a, b))
            bad++, printf("size %d differs\n", size);
    }
    printf("%d files, %d sums, %d bad\n", (int)(sizeof(files) / sizeof(*files)), (count - 1) / 2, bad);
    return bad != 0;
}
