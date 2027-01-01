#ifndef ONLINE_FACES_H
#define ONLINE_FACES_H
/* online_faces.c: avatars and the colours of names, from xboxhomebrew.store */
#include "../netplay/game/online_store.h"

void online_facesStart(void);
int  online_facePictured(const char *name);     /* names as the store writes them */
void online_faceDraw(const char *name, float x, float y, float size, int alpha);
unsigned int online_faceColour(const char *name, unsigned int other);
#endif
