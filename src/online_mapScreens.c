/* "Online Maps" in the menu of the MapMaker: one page of the menus that shows online_maps.page. What the pages do is in online_maps.c */
#include <stdio.h>
#include <string.h>
#include "game.h"
#include "sound.h"
#include "frontvars.h"
#include "menucalls.h"
#include "text.h"
#include "maths.h"
#include "online_maps.h"

#define ROOT dword_7613E4
#define LINE 100                                /* ids of what is below a list */

extern MenuDef off_523830[];                    /* the menu of the MapMaker */
void sub_71730(void *item, int help);
Menu *sub_7D090(Menu *parent, char *text, int max, float width, int *value, int flags, void *done, void *cancel);
static void fillMaps(Menu *menu), updateMaps(Menu *menu), fillKeys(Menu *menu);

MenuDef online_mapsPage[2] = { { fillMaps, updateMaps, 0, 0 }, { fillMaps, updateMaps, 0, 0 } };        /* the same twice: a page that is open is not filled again */
MenuDef online_mapsKeys[1] = { { fillKeys, 0, 0, 0 } };
static int online_mapsTurn = 0, online_mapsShown = -1, online_mapsAsk = 0, online_mapsWant = 0;        /* Ask: the job that a question is about; Want: JOB_LIST or JOB_INFO, what the keyboard is for */
static int online_mapsLine[MAPS_KEYS + 1];      /* where the cursor was on each page */
static char online_mapsHelp[ONLINE_SAVES][64], online_mapsText[640], online_mapsTitle[64], online_mapsAs[72];
static char *online_mapsSorts[3] = { "Newest maps", "Best maps", "All maps by name" };

static void click(void)
{
    SoundRequest request;

    sub_45390(&request);
    request.id = 3358;
    sub_45820(&request);
}

static int isOurs(int def) { return def == (int)&online_mapsPage[0] || def == (int)&online_mapsPage[1] || def == (int)online_mapsKeys; }

/* shows online_maps.page; what the game goes back to from ours stays what it was */
static void show(void)
{
    int *list;

    online_mapsTurn = !online_mapsTurn;
    sub_79B70(ROOT, online_maps.page == MAPS_KEYS ? online_mapsKeys : &online_mapsPage[online_mapsTurn]);
    list = (int *)dword_7BA260[dword_7BA9E0].unk04;
    while (list[0] && isOurs(list[list[0]]))
        list[0]--;
}

static void go(int page) { online_maps.page = page; show(); }

void online_mapsOpen(void)
{
    click();
    memset(online_mapsLine, 0, sizeof(online_mapsLine));
    online_mapsStart();
    show();
}

/* B: one page back */
static int mapsBack(Menu *menu)
{
    switch (online_maps.page) {
    case MAPS_START:
        online_mapsClose();
        sub_7A7A0(menu);
        return 0;
    case MAPS_WAIT:
        online_mapsStop();
        break;
    case MAPS_TEXT:
        online_maps.page = online_maps.back;
        break;
    case MAPS_ONE:
        online_maps.page = online_maps.count ? MAPS_LIST : MAPS_START;
        break;
    case MAPS_GOT:
        online_maps.page = MAPS_ONE;
        break;
    case MAPS_ASK:
        online_maps.page = online_mapsAsk == JOB_REPORT ? MAPS_ONE : MAPS_MINE;
        break;
    default:
        online_maps.page = MAPS_START;
        break;
    }
    show();
    return 0;
}

/* ---- what the lines do ---- */

static void list(int number)
{
    online_maps.number = number;
    online_mapsLine[MAPS_LIST] = 0;
    online_mapsJob(JOB_LIST, online_maps.page == MAPS_LIST ? MAPS_LIST : MAPS_START);
    show();
}

static void startChosen(Menu *menu)
{
    click();
    online_mapsLine[MAPS_START] = menu->item;
    switch (menu->item) {
    case 0: case 1: case 2:
        online_maps.sort = menu->item;
        online_maps.query[0] = 0;
        online_maps.count = 0;
        list(1);
        break;
    case 3:
        online_mapsWant = JOB_LIST;
        go(MAPS_KEYS);
        break;
    case 4:
        online_mapsWant = JOB_INFO;
        go(MAPS_KEYS);
        break;
    case 5:
        online_mapsSaves();
        online_mapsLine[MAPS_SAVES] = 0;
        go(MAPS_SAVES);
        break;
    case 6:
        online_mapsLine[MAPS_MINE] = 0;
        go(MAPS_MINE);
        break;
    }
}

static void typed(Menu *menu)
{
    int i, n = 0;

    if (online_mapsWant == JOB_LIST) {
        strcpy(online_maps.query, online_maps.typed);
        online_maps.sort = 0;
        online_maps.count = 0;
        online_maps.page = MAPS_START;
        list(1);
        return;
    }
    for (i = 0; online_maps.typed[i]; i++) {
        char c = online_maps.typed[i];

        if (c >= 'a' && c <= 'z')
            c -= 32;
        if (c == '-' || c == ' ')
            continue;
        if (n < 7)
            online_maps.code[n++] = strchr("23456789ABCDEFGHJKLMNPQRSTUVWXYZ", c) ? c : '?';
    }
    online_maps.code[n] = 0;
    online_maps.count = 0;                      /* B leads to the start from it */
    if (n != 6 || strchr(online_maps.code, '?')) {
        strcpy(online_maps.text, "This is not a code. Codes have 6 letters and digits, without I, O, 0 and 1.");
        online_maps.back = MAPS_START;
        go(MAPS_TEXT);
        return;
    }
    online_mapsJob(JOB_INFO, MAPS_START);
    show();
}

static void untyped(Menu *menu) { go(MAPS_START); }

static void fillKeys(Menu *menu)
{
    online_maps.typed[0] = 0;
    sub_75B70(0, online_mapsWant == JOB_LIST ? "Search" : "Code of the map", 0.0f, 0, 0);
    sub_7D090(menu, online_maps.typed, online_mapsWant == JOB_LIST ? 20 : 7, 50.0f, 0, online_mapsWant == JOB_LIST ? 0 : 2, typed, untyped);
    sub_75E70();
}

static void lineChosen(Menu *menu)
{
    click();
    if (menu->item >= LINE) {
        list(online_maps.number + (menu->item == LINE ? 1 : -1));
        return;
    }
    online_mapsLine[MAPS_LIST] = menu->item;
    strcpy(online_maps.code, online_maps.line[menu->item].code);
    online_mapsJob(JOB_INFO, MAPS_LIST);
    show();
}

static void oneChosen(Menu *menu)
{
    click();
    online_mapsLine[MAPS_ONE] = menu->item;
    strcpy(online_maps.code, online_maps.one.code);
    switch (menu->item) {
    case 0:
        online_mapsJob(JOB_GET, MAPS_ONE);
        break;
    case 1: case 2:
        online_maps.vote = menu->item == 1 ? 1 : -1;
        online_mapsJob(JOB_VOTE, MAPS_ONE);
        break;
    case 3:
        online_mapsAsk = JOB_REPORT;
        online_maps.page = MAPS_ASK;
        break;
    }
    show();
}

static void saveChosen(Menu *menu)
{
    click();
    online_mapsLine[MAPS_SAVES] = menu->item;
    online_mapsSend(menu->item);
    show();
}

static void mineChosen(Menu *menu)
{
    click();
    online_mapsLine[MAPS_MINE] = menu->item;
    strcpy(online_maps.code, online_mapsFile.mine[menu->item].code);
    online_mapsAsk = JOB_DELETE;
    go(MAPS_ASK);
}

static void answered(Menu *menu)
{
    click();
    if (menu->item)
        online_mapsJob(online_mapsAsk, online_mapsAsk == JOB_REPORT ? MAPS_ONE : MAPS_MINE);
    else
        online_maps.page = online_mapsAsk == JOB_REPORT ? MAPS_ONE : MAPS_MINE;
    show();
}

static void okay(Menu *menu) { click(); mapsBack(menu); }
static void play(Menu *menu) { click(); online_mapsPlay(); sub_79B70(ROOT, off_523830); }

/* ---- what is on the pages ---- */

static void begin(Menu *menu, char *title, float width)
{
    sub_75B70(0xA000, title, width, 0, mapsBack);
    menu->unk218 = 9;
    sub_71B10(1, 2.0f, 1, 1);
    sub_71C50(0x32200);
}

static void end(Menu *menu, int line)
{
    if (line)
        sub_770E0(menu, line);
    sub_771D0(dword_7BB1E8);
    sub_75E70();
}

static void add(char *text, int id, void *callback, char *help)
{
    sub_79D60(text, id, 0, 0.0f, callback, 0);
    if (help)
        sub_71730(sub_71630(), (int)help);
}

static void addText(char *text) { sub_79D60(text, -1, 0x32C04, 0.0f, 0, 0); }

/* a list that scrolls, with the small letters of the saves */
static void beginList(Menu *menu, char *title)
{
    menu->title = title;
    menu->unk218 = 80;
    sub_75B70(0xE000, title, 75.0f, 0, mapsBack);
    sub_780E0(48.0f, 0);                        /* 10 lines */
    sub_71BE0(1, 2.0f, 4.0f);
}

static void addLine(char *text, int id, void *callback, char *help)
{
    MenuItem *item = sub_79D60(text, id, 0x4000, 4.8f, callback, 0);

    item->font = 21;
    if (help)
        sub_71730(item, (int)help);
}

static void endList(Menu *menu, int line)
{
    sub_781A0();
    sub_770E0(menu, line);
    sub_771D0(dword_7BB1E8);
}

static void fillList(Menu *menu)
{
    int i, pages = online_maps.total > 0 ? (online_maps.total + ONLINE_MAP_LINES - 1) / ONLINE_MAP_LINES : 1;

    if (!online_maps.count) {
        begin(menu, "Online Maps", 65.0f);
        addText(online_maps.query[0] ? "No map was found." : "There are no maps here yet. Be the first one!");
        add("OK", 0, okay, 0);
        end(menu, 0);
        return;
    }
    sprintf(online_mapsTitle, "%s  %d / %d", online_maps.query[0] ? "Maps found" : online_mapsSorts[online_maps.sort], online_maps.number, pages);
    beginList(menu, online_mapsTitle);
    for (i = 0; i < online_maps.count; i++) {
        OnlineMapLine *line = &online_maps.line[i];

        sprintf(online_mapsHelp[i], "by %s   +%d -%d   %d x", line->author[0] ? line->author : "?", line->up, line->down, line->downloads);
        addLine(line->name, i, lineChosen, online_mapsHelp[i]);
    }
    if (online_maps.number < pages)
        addLine("Next page", LINE, lineChosen, 0);
    if (online_maps.number > 1)
        addLine("Previous page", LINE + 1, lineChosen, 0);
    endList(menu, online_mapsLine[MAPS_LIST]);
}

static void fillOne(Menu *menu)
{
    OnlineMapLine *one = &online_maps.one;
    char *out = online_mapsText;

    begin(menu, one->name, 90.0f);
    out += sprintf(out, "by %s%s%s\n", one->author[0] ? one->author : "?", one->member ? " (member)" : "", one->story ? "   Story mission" : "");
    sprintf(out, "Code %s   Votes +%d -%d   Downloads %d", one->code, one->up, one->down, one->downloads);
    addText(online_mapsText);
    if (online_maps.about[0]) {                 /* up to 224 letters: the small ones of the text in the menu of the MapMaker */
        sub_71B10(1, 4.0f, 1, 1);
        sub_79D60(online_maps.about, -2, 0x20904, 0.0f, 0, 0);
        sub_71B10(1, 2.0f, 1, 1);
    }
    add("Download", 0, oneChosen, "Saves it in the list of the MapMaker");
    add("Good map", 1, oneChosen, "Vote for it");
    add("Bad map", 2, oneChosen, "Vote against it");
    add("Report", 3, oneChosen, "Something is wrong with this map");
    end(menu, online_mapsLine[MAPS_ONE]);
}

static void fillSaves(Menu *menu)
{
    int i;

    if (!online_maps.saves) {
        begin(menu, "Upload a map", 65.0f);
        addText("There are no saved maps on the hard disk. Make one with the MapMaker first.");
        add("OK", 0, okay, 0);
        end(menu, 0);
        return;
    }
    beginList(menu, "Upload a map");
    for (i = 0; i < online_maps.saves; i++) {
        if (online_maps.save[i].old)
            strcpy(online_mapsHelp[i], "From the game on the disc");
        else {
            strncpy(online_mapsHelp[i], dateToString(online_maps.save[i].date), 63);
            online_mapsHelp[i][63] = 0;
        }
        addLine(online_maps.save[i].name, i, saveChosen, online_mapsHelp[i]);
    }
    endList(menu, online_mapsLine[MAPS_SAVES]);
}

static void fillMine(Menu *menu)
{
    int i;

    if (!online_mapsFile.count) {
        begin(menu, "My uploads", 65.0f);
        addText("Nothing from this console is online.");
        add("OK", 0, okay, 0);
        end(menu, 0);
        return;
    }
    beginList(menu, "My uploads");
    for (i = 0; i < online_mapsFile.count; i++) {
        sprintf(online_mapsHelp[i], "Code %s", online_mapsFile.mine[i].code);
        addLine(online_mapsFile.mine[i].name, i, mineChosen, online_mapsHelp[i]);
    }
    endList(menu, online_mapsLine[MAPS_MINE] < online_mapsFile.count ? online_mapsLine[MAPS_MINE] : 0);
}

static void fillMaps(Menu *menu)
{
    static char *online_mapsWaits[8] = { "", "Looking for maps...", "Looking for the map...", "Downloading...", "Uploading...", "Sending your vote...", "Sending...", "Taking it offline..." };

    online_mapsShown = online_maps.page;
    switch (online_maps.page) {
    case MAPS_START:
        begin(menu, "Online Maps", 65.0f);
        sprintf(online_mapsAs, online_maps.account[0] ? "Share one of your own as %s" : "Share one of your own and get a code for it", online_maps.account);
        add(online_mapsSorts[0], 0, startChosen, "Maps that other players have made");
        add(online_mapsSorts[1], 1, startChosen, "The ones with the most votes");
        add(online_mapsSorts[2], 2, startChosen, "The whole list");
        add("Search", 3, startChosen, "Look for a word in the name, the player or the text");
        add("Enter a code", 4, startChosen, "Load a map with the code that somebody gave you");
        add("Upload a map", 5, startChosen, online_mapsAs);
        add("My uploads", 6, startChosen, "The codes of your maps, and take one offline");
        end(menu, online_mapsLine[MAPS_START]);
        break;
    case MAPS_LIST: fillList(menu); break;
    case MAPS_ONE: fillOne(menu); break;
    case MAPS_SAVES: fillSaves(menu); break;
    case MAPS_MINE: fillMine(menu); break;
    case MAPS_WAIT:
        begin(menu, "Online Maps", 65.0f);
        addText(online_mapsWaits[online_maps.job]);
        add("Cancel", 0, okay, 0);
        end(menu, 0);
        break;
    case MAPS_TEXT:
        begin(menu, "Online Maps", 65.0f);
        addText(online_maps.text);
        add("OK", 0, okay, 0);
        end(menu, 0);
        break;
    case MAPS_GOT:
        begin(menu, online_maps.one.name, 65.0f);
        addText(online_maps.text);
        add("Play it", 0, play, "Loads it and goes to the menu of the MapMaker");
        add("OK", 1, okay, 0);
        end(menu, 0);
        break;
    case MAPS_ASK:
        begin(menu, "Online Maps", 65.0f);
        if (online_mapsAsk == JOB_REPORT)
            strcpy(online_mapsText, "Report this map? Do that when it does not work, or when nobody should have to see it.");
        else
            sprintf(online_mapsText, "The map with the code\n\n%s\n\nis online. Take it offline? Nobody can load it any more then.", online_maps.code);
        addText(online_mapsText);
        add(online_mapsAsk == JOB_REPORT ? "No" : "Leave it online", 0, answered, 0);
        add(online_mapsAsk == JOB_REPORT ? "Report it" : "Take it offline", 1, answered, 0);
        end(menu, 0);
        break;
    }
}

static void updateMaps(Menu *menu)
{
    online_mapsPoll();
    if (online_mapsShown != online_maps.page)
        show();
}
