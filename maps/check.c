/* Runs the console's map check on a PC for maps/test.js.
   cl /fsanitize=address /Zi /Isrc maps\check.c src\online_map.c        or: cc -fsanitize=address -Isrc maps/check.c src/online_map.c
   Each map gets memory of exactly its size, so that a read outside it is noticed. */
#include <stdio.h>
#include <stdlib.h>
#include "online_map.h"

int main(int n, char **arg)
{
    FILE *f = n > 1 ? fopen(arg[1], "rb") : 0;
    int size;

    if (!f)
        return 2;
    while (fread(&size, 4, 1, f) == 1) {
        unsigned char *map = malloc(size);
        const char *why;

        if (size && (!map || fread(map, size, 1, f) != 1))
            return 3;
        why = online_map_check(map, size);
        puts(why ? why : "ok");
        free(map);
    }
    return 0;
}
