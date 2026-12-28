/* what a game needs of the account link: read the file, sign what is sent. The same as link_read and link_sign of netplay's client/link.c, whose header this compiler
   cannot read, and SHA-256, which Monocypher does not have */
#include <string.h>
#include "online_link.h"

void online_crypto_blake2b_init(void *ctx, unsigned int size);
void online_crypto_blake2b_update(void *ctx, const void *data, unsigned int size);
void online_crypto_blake2b_final(void *ctx, unsigned char *hash);

static const unsigned int online_linkK[64] = {
    0x428A2F98, 0x71374491, 0xB5C0FBCF, 0xE9B5DBA5, 0x3956C25B, 0x59F111F1, 0x923F82A4, 0xAB1C5ED5, 0xD807AA98, 0x12835B01, 0x243185BE, 0x550C7DC3, 0x72BE5D74, 0x80DEB1FE, 0x9BDC06A7, 0xC19BF174,
    0xE49B69C1, 0xEFBE4786, 0x0FC19DC6, 0x240CA1CC, 0x2DE92C6F, 0x4A7484AA, 0x5CB0A9DC, 0x76F988DA, 0x983E5152, 0xA831C66D, 0xB00327C8, 0xBF597FC7, 0xC6E00BF3, 0xD5A79147, 0x06CA6351, 0x14292967,
    0x27B70A85, 0x2E1B2138, 0x4D2C6DFC, 0x53380D13, 0x650A7354, 0x766A0ABB, 0x81C2C92E, 0x92722C85, 0xA2BFE8A1, 0xA81A664B, 0xC24B8B70, 0xC76C51A3, 0xD192E819, 0xD6990624, 0xF40E3585, 0x106AA070,
    0x19A4C116, 0x1E376C08, 0x2748774C, 0x34B0BCB5, 0x391C0CB3, 0x4ED8AA4A, 0x5B9CCA4F, 0x682E6FF3, 0x748F82EE, 0x78A5636F, 0x84C87814, 0x8CC70208, 0x90BEFFFA, 0xA4506CEB, 0xBEF9A3F7, 0xC67178F2
};

static unsigned int turn(unsigned int x, int n) { return x >> n | x << (32 - n); }

static void shaBlock(unsigned int *h, const unsigned char *p)
{
    unsigned int w[64], v[8], a, b;
    int i;

    for (i = 0; i < 16; i++, p += 4)
        w[i] = (unsigned int)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3];
    for (; i < 64; i++)
        w[i] = w[i - 16] + w[i - 7] + (turn(w[i - 15], 7) ^ turn(w[i - 15], 18) ^ w[i - 15] >> 3) + (turn(w[i - 2], 17) ^ turn(w[i - 2], 19) ^ w[i - 2] >> 10);
    memcpy(v, h, 32);
    for (i = 0; i < 64; i++) {
        a = v[7] + (turn(v[4], 6) ^ turn(v[4], 11) ^ turn(v[4], 25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + online_linkK[i] + w[i];
        b = (turn(v[0], 2) ^ turn(v[0], 13) ^ turn(v[0], 22)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
        memmove(v + 1, v, 28);
        v[4] += a;
        v[0] = a + b;
    }
    for (i = 0; i < 8; i++)
        h[i] += v[i];
}

static void writeDigits(char *out, const unsigned char *data, int size)
{
    static const char online_linkHex[] = "0123456789abcdef";

    for (; size--; data++) {
        *out++ = online_linkHex[*data >> 4];
        *out++ = online_linkHex[*data & 15];
    }
    *out = 0;
}

static void sha256(char *out, const unsigned char *data, int size)
{
    unsigned int h[8];
    unsigned char last[128];
    int left = size & 63, room = left < 56 ? 64 : 128, i;

    h[0] = 0x6A09E667; h[1] = 0xBB67AE85; h[2] = 0x3C6EF372; h[3] = 0xA54FF53A;
    h[4] = 0x510E527F; h[5] = 0x9B05688C; h[6] = 0x1F83D9AB; h[7] = 0x5BE0CD19;
    for (i = 0; i + 64 <= size; i += 64)
        shaBlock(h, data + i);
    memset(last, 0, sizeof(last));
    memcpy(last, data + i, left);
    last[left] = 0x80;
    for (i = 0; i < 4; i++)
        last[room - 1 - i] = (unsigned char)((unsigned int)size * 8 >> i * 8);
    shaBlock(h, last);
    if (room == 128)
        shaBlock(h, last + 64);
    for (i = 0; i < 32; i++)
        last[i] = (unsigned char)(h[i / 4] >> (24 - i % 4 * 8));
    writeDigits(out, last, 32);
}

/* key=XXXXSSSSSSSSSSSSSSSS, small letters and dashes are forgiven, and user=... */
int online_linkRead(OnlineLink *link, const char *text)
{
    char key[20];
    int have = 0, length;

    memset(link, 0, sizeof(*link));
    while (*text) {
        for (length = 0; text[length] && text[length] != '\r' && text[length] != '\n'; length++)
            ;
        if (!strncmp(text, "key=", 4)) {
            int i, n = 0;

            for (i = 4; i < length; i++) {
                char c = text[i] >= 'a' && text[i] <= 'z' ? text[i] - 32 : text[i];

                if (c == '-' || c == ' ')
                    continue;
                if (n == 20 || !strchr("23456789ABCDEFGHJKLMNPQRSTUVWXYZ", c))
                    break;
                key[n++] = c;
            }
            have = i == length && n == 20;
        } else if (!strncmp(text, "user=", 5)) {
            int n = length - 5 < 63 ? length - 5 : 63;

            memset(link->user, 0, sizeof(link->user));
            memcpy(link->user, text + 5, n);
        }
        for (text += length; *text == '\r' || *text == '\n'; text++)
            ;
    }
    if (!have) {
        memset(link, 0, sizeof(*link));
        return 0;
    }
    memcpy(link->id, key, 4);
    memcpy(link->secret, key + 4, 16);
    return 1;
}

void online_linkSign(const OnlineLink *link, const char *what, const void *data, int size, char *out)
{
    double ctx[32];                             /* crypto_blake2b_ctx is 216 bytes */
    unsigned char hash[64];
    char sum[65];

    sha256(sum, (const unsigned char *)data, size);
    online_crypto_blake2b_init(ctx, 64);
    online_crypto_blake2b_update(ctx, what, strlen(what));
    online_crypto_blake2b_update(ctx, "\n", 1);
    online_crypto_blake2b_update(ctx, link->secret, 16);
    online_crypto_blake2b_update(ctx, "\n", 1);
    online_crypto_blake2b_update(ctx, sum, 64);
    online_crypto_blake2b_final(ctx, hash);
    writeDigits(out, hash, 32);
}
