/* what people wear on xboxhomebrew.store: their avatar with its frame, and the colour of their name. The library fetches the pictures and checks them
   (netplay/client/social.h); they are DXT1 already, so the chip draws them as they come. It only draws, on this console */
#include <string.h>
#include "game.h"
#include "text.h"
#include "draw.h"
#include "drawstate.h"
#include "../a/prims.h"
#include "online_faces.h"

#define SLOTS 14                                /* more than a page shows */
#define DXT1  12

unsigned long __stdcall online_GetTickCount(void);
extern void *(__stdcall *online_kernel_165)(unsigned long);             /* MmAllocateContiguousMemory */
void __stdcall XGSetTextureHeader(int width, int height, int levels, int usage, int format, int pool, TexInfo *texture, int data, int pitch);
void __stdcall D3DResource_Register(void *resource, void *data);
void sub_22FF0(void);                           /* draws what has been collected */

static social_face online_facesRoom[SLOTS] = { 0 };
static struct { unsigned char id[8]; int is; unsigned long used; TexInfo texture; } online_faces[SLOTS] = { 0 };
static unsigned char *online_facesMemory = 0;   /* what the chip reads: in one piece, which the program itself is not */

/* after each start of the store part */
void online_facesStart(void)
{
    if (!online_facesMemory)
        online_facesMemory = online_kernel_165(SLOTS * SOCIAL_FACE_BYTES);
    if (online_facesMemory)
        online_social_faces(&online_store, online_facesRoom, SLOTS);
}

static const unsigned int online_facesColours[8] = { 0x3D171700, 0x3D2B1500, 0x2F371200, 0x16371D00, 0x12363600, 0x16264300, 0x2B1C4500, 0x3E173400 };

static TexInfo *texture(const social_look *look, unsigned long now)
{
    const unsigned char *data = online_social_face_of(&online_store, look, now);
    int i, oldest = 0;

    if (!data || !online_facesMemory)
        return 0;
    for (i = 0; i < SLOTS; i++) {
        if (online_faces[i].is && !memcmp(online_faces[i].id, look->face, 8)) {
            online_faces[i].used = now;
            return &online_faces[i].texture;
        }
        if (online_faces[oldest].is && (!online_faces[i].is || now - online_faces[i].used > now - online_faces[oldest].used))
            oldest = i;
    }
    if (online_faces[oldest].is && now - online_faces[oldest].used < 1000)      /* the chip may still be at it */
        return 0;
    memcpy(online_facesMemory + oldest * SOCIAL_FACE_BYTES, data, SOCIAL_FACE_BYTES);
    __asm { wbinvd }
    memset(&online_faces[oldest].texture, 0, sizeof(TexInfo));
    XGSetTextureHeader(SOCIAL_FACE, SOCIAL_FACE, 1, 0, DXT1, 0, &online_faces[oldest].texture, 0, 0);
    D3DResource_Register(&online_faces[oldest].texture, online_facesMemory + oldest * SOCIAL_FACE_BYTES);
    online_faces[oldest].texture.width = online_faces[oldest].texture.height = SOCIAL_FACE;
    online_faces[oldest].texture.unk24 = online_faces[oldest].texture.unk28 = SOCIAL_FACE;
    online_faces[oldest].is = 1;
    online_faces[oldest].used = now;
    memcpy(online_faces[oldest].id, look->face, 8);
    return &online_faces[oldest].texture;
}

int online_facePictured(const char *name)
{
    const social_look *look = online_social_look_of(&online_store, name);

    return look && look->pictured;
}

/* the first letter until the picture is there, and for those who have none. alpha 0 to 0x7F */
void online_faceDraw(const char *name, float x, float y, float size, int alpha)
{
    TexInfo *picture = texture(online_social_look_of(&online_store, name), online_GetTickCount());
    const char *p;
    char letter[2];
    unsigned int sum = 0;
    int align = dword_7E7260;

    sub_19D70(1);
    sub_19650(0);
    if (picture) {
        sub_1ED50(-1);
        sub_22FF0();
        dword_55FB7C[0] = picture;
        unk_55FA00.texture[0] = -99;            /* none of the game's: whatever it uses next is another one */
        sub_1B7B0(x, y, x + size, y + size, 0, 0, SOCIAL_FACE * 16, SOCIAL_FACE * 16, 0x7F7F7F00 | alpha);
        sub_1ED50(-1);
        return;
    }
    for (p = name; *p; p++)
        sum = sum * 31 + (unsigned char)*p;
    sub_1EFB0((int)x, (int)y, (int)(x + size), (int)(y + size), online_facesColours[(sum ^ sum >> 5) & 7] | alpha);
    letter[0] = *name >= 'a' && *name <= 'z' ? *name - 32 : *name;
    letter[1] = 0;
    dword_7E7260 = 0;
    sub_42130(x + (size - textWidth(letter)) * 0.5f, y + (size - flt_7E7264) * 0.5f, letter, 0x7F7F7F00 | alpha, 0);
    dword_7E7260 = align;
}

/* of a name; other: when they have none of their own */
unsigned int online_faceColour(const char *name, unsigned int other)
{
    const social_look *look = online_social_look_of(&online_store, name);
    unsigned int c = look ? look->color : 0;

    return c ? (c >> 17 & 127) << 24 | (c >> 9 & 127) << 16 | (c >> 1 & 127) << 8 | (other & 255) : other;
}
