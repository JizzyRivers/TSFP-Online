#ifndef ONLINE_MAP_H
#define ONLINE_MAP_H
/* Is this a map that is safe to load? The same rules as maps/validate.js, checked against it by maps/test.js: change both.
   size is the number of bytes that the map uses (MapHeader.size), or 0x8000 with zeros behind them. Returns 0, or why not. */
#define ONLINE_MAP_RULES 3
const char *online_map_check(const unsigned char *map, int size);
#endif
