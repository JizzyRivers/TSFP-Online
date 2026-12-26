/* the characters that the players have chosen. A story level comes with a list of its own models; those of other characters are looked up in the
   list of all models, which the arcade uses, and added behind it. Their files are in chr.pak and gun.pak */
#include <string.h>
#include "actors.h"
#include "game.h"
#include "model.h"
#include "online_session.h"

typedef struct Entry {                          /* PropRecord of src/j/kind1b2.c */
    int   model, kind, text, name, name2;       /* the last three are places in the file, -1 none */
    float distance;
    int   skeleton, unk1C, flags, created;
} Entry;

extern PropHandler dword_4FCA60[];
extern int dword_75EAA8;                        /* number of models in the level's list */
int  sub_64D60(int stage), sub_64DD0(int second, int stage);
void *memAlloc(int size, int memType);
void memFree(void *block);
void *sub_62F50(char *name, int memType, int *size);
int  pakOpen(char *name, int inMemory, int memType);
int online_memoryFree = 0, online_modelsAdded = 0;

static int isOnline(void) { return online_session.state == ONLINE_PLAYING && byte_7DE455 == 10 && g_numPlayers == 2 && !(g_gameFlags & 0x20000000); }

/* the k-th model of a kind of character: itself, from afar, its arms, a part */
static int modelOf(int type, int k)
{
    ChrType *t = &dword_53A3C8[type];

    if (k == 3)
        return type == 22 ? 1474 : type == 33 ? 1490 : -1;
    return k == 0 ? t->model : k == 1 ? t->model2 : t->model3 == 0xFFFF ? -1 : t->model3;
}

static int isMissing(int model) { return model >= 0 && model < 2512 && word_78B860[model] < 0; }

/* somebody whom the level may not know? */
static int needModels(void)
{
    int i, own = 0;

    if (!isOnline())
        return 0;
    for (i = 0; i < 2; i++)
        own |= online_session.start.choice[i] > 1;
    return own;
}

static char *keep(char *text)
{
    char *copy = memAlloc((strlen(text) + 16) & ~15, 1);

    strcpy(copy, text);
    return copy;
}

/* the list of the models of the level has just been made */
void online_addModels(void)
{
    int player, k, i, size = 0, count, found = 0;
    int wanted[8], start;
    Entry got[8], *entry;
    char names[8][2][96];
    char *file;

    online_modelsAdded = 0;
    if (!needModels())
        return;
    count = 0;
    for (player = 0; player < 2; player++)
        for (k = 0; k < 4; k++) {
            int model = modelOf(byte_7DE414[player], k);

            for (i = 0; i < count; i++)
                if (wanted[i] == model)
                    break;
            if (i == count && isMissing(model))
                wanted[count++] = model;
        }
    for (player = 0; player < 2; player++)              /* some come only when the level needs them: a player is there from the start */
        for (k = 0; k < 4; k++) {
            int model = modelOf(byte_7DE414[player], k);

            if (model >= 0 && model < 2512 && word_78B860[model] >= 0)
                dword_791D4C[word_78B860[model]].flags &= ~0x2000000;
        }
    if (count && (file = sub_62F50("host0:prop/table/prop_all_xbas.raw", 0, &size)) != 0) {
        start = ((int *)file)[1] + 8;
        for (entry = (Entry *)(file + start); (char *)(entry + 1) <= file + size; entry++)
            for (i = 0; i < count; i++)
                if (entry->model == wanted[i] && found < 8) {
                    got[found] = *entry;
                    strncpy(names[found][0], file + 8 + entry->name, 95);
                    names[found][0][95] = 0;
                    names[found][1][0] = 0;
                    if (entry->name2 >= 0)
                        strncpy(names[found][1], file + 8 + entry->name2, 95);
                    names[found][1][95] = 0;
                    found++;
                    wanted[i] = -2;
                }
        memFree(file);
    }
    if (found && (ModelInfo *)memAlloc(found * sizeof(ModelInfo), 1) == dword_791D4C + dword_75EAA8)       /* directly behind the list */
        for (i = 0; i < found; i++) {
            ModelInfo *m = &dword_791D4C[dword_75EAA8];

            memset(m, 0, sizeof(ModelInfo));
            m->kind = got[i].kind;
            m->tex0 = keep(names[i][0]);
            m->tex1 = names[i][1][0] ? keep(names[i][1]) : 0;
            *(char **)((char *)m + 0x0C) = m->tex0;
            *(float *)((char *)m + 0x18) = got[i].distance * got[i].distance;
            m->unk1C = got[i].skeleton;
            m->unk24 = got[i].unk1C;
            m->flags = got[i].flags & ~0x2000000;       /* not loaded when needed, but with the level */
            m->created = dword_4FCA60[got[i].created];
            word_78B860[got[i].model] = dword_75EAA8++;
            online_modelsAdded++;
        }
    pakOpen("pak/gun.pak", 0, 1);               /* the arms. Not earlier: this takes the memory behind the list */
    pakOpen("pak/chr.pak", 0, 1);
    for (player = 0; player < 2; player++)              /* without its models: the one of the game */
        for (k = 0; k < 4; k++)
            if (isMissing(modelOf(byte_7DE414[player], k)))
                byte_7DE414[player] = online_characters[sub_64D60(dword_79094C)][player];
}

/* what the characters of the level need is being put on the list of files: those of the game may appear in it although nobody plays them */
void online_preload(void)
{
    int i;

    if (needModels())
        for (i = 0; i < 2; i++)
            sub_D7780(sub_64DD0(i, dword_79094C), sub_64DD0(i, dword_79094C));
}
