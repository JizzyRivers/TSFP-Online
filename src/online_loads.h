/* online_loads.c */
#define LOAD_ARCHIVE 0                          /* src/b/csstream.c */
#define LOAD_BLOCK   1                          /* src/c/bg.c */
#define LOAD_CAMERA  2                          /* src/b/csanim.c */
#define LOADS        3

void online_loadReset(int on), online_loadHear(int player, unsigned char said), online_loadDrop(int kind);
unsigned char online_loadSay(void);
int  online_loadDone(int kind, int done);
