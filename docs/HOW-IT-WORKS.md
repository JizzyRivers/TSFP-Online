# How it works, exactly

The plain version is in the [README](../README.md).

## The build

The original executable stays as it is, at its addresses. Our code goes into a new section, `ONLINE`, at 0x8A0000, and each function we replace gets a jump to the new one. Replacements are compiled from the decompilation's own files, with a patch from `patches/`.

A build is refused when
- a file defines a variable without an original address, unless its name begins with `online_`
- a named reference in a function that is still the original's leads somewhere else than in the original
- a replaced function is not proven to match

## Building

Windows, Python 3.12, git, the Xbox SDK with Visual C++ 7.1, the decompilation (of 2026-12-27 or newer: `src/fesl` has to be there), your `default.xbe` (US retail) and disc image. Copy `config.example.json` to `config.json` and fill it in. Then:

```
python build.py step3          out/step3/default.xbe
python build.py step3 --iso    and a test disc, out/test.iso
```

The result has no valid signature: it needs xemu or a modded console.

| Build | Contents |
|---|---|
| step1 | an empty new section |
| step2 | `sub_438B0`, which reads the controllers, replaced by its own unchanged source |
| step3 | the line "Online Co-op" in the main menu; its box shows the free memory |
| step3test | the same, and buttons can be pressed by `tools/drive.py` |
| basetest | only the button input |
| replay | the replay test: scripted controllers, one tick per update, counted sound ends, a log of checksums |
| early | for a console: whole-screen view on or off, with its frame rate |
| online | story co-op with another console: Story, Online Co-op in the main menu |
| view | the same, and with `online_view` = 1 each console shows only its own player (`online_view+4` = 0 or 1) on the whole screen |

## Testing

`tools/drive.py` boots a disc in xemu, presses buttons, takes pictures and reads memory through the debugger port. `tools/pc.py D:/xemu` makes the folders `private/xemu`, `xemu2` and `xemu3` that it needs. Each has its own settings and EEPROM, and a small `hdd.qcow2` that holds only what that machine writes; the rest is read from your `hdd.img`, which is not changed. Run it again after `hdd.img` has changed. The path of xemu.exe is set in the scripts.

`tools/replay.py NAME SECONDS` plays the first story level for two players in two xemu copies at once (`private/xemu` and `private/xemu2`), with the same scripted controllers, and compares 16 values after every update. NAME begins with `replay-`. `--b "set:online_replay=0x1F"` disturbs the second machine: random slow updates and late disc reads. `tools/memdiff.py` names the variables that differ between two memory dumps.

## Is the game the same twice?

Yes, in all runs so far, once these are fixed: one tick for each update, the frame counter, the seeds of the random generators, and the ends of sounds. Scripts and characters wait until speech is over, and the original asks the sound hardware for that, which answers a little earlier or later each time. `src/online_sound.c` counts the ends from the length of each sound instead.

| Run | Second machine | Updates compared | Differences |
|---|---|---|---|
| sound hardware asked, as in the original | normal | 3,299 | from update 1,514 |
| s2 | normal | 4,183 | none |
| t1 | disturbed | 3,732 | none |
| l1, another script | disturbed | 12,417 | none |
| c1, restart from a checkpoint at 2,200 | disturbed | 4,218 | none |

On the undisturbed machine the counted starts equal the hardware's, and the ends differ by 0 (streams) or 1 frame (memory) in the median, 10 at most.

Not tested: other levels, streaming of level parts during play (it never happened in these runs), different player settings on the two consoles, and real hardware.

## A whole screen for each player

`src/online_view.c`. Drawing changes the state of the game: it marks which props were seen and places the animations of some, and the next update reads that. The radars count too: they mark who is on them, which decides whether some props run. With only the own view drawn the two machines differed from update 1,353 on. So every console goes through the drawing of both views in the same order, both in the size of the whole screen, and what belongs to the other player is clipped away. While a view is drawn the game believes that one player is on the console, so the display and menus have the size of a game for one.

Where the game itself gives one camera the whole screen, as in flights through a level, both consoles show that one. When a player pauses, the other sees "Game Paused".

Open points: both views are still computed, so it costs about as much as the split screen or more; sounds are heard from the places of both players.

## Online co-op

`python build.py online --iso=online` for xemu, `--console` for a console's hard disk. The console version has its own title ID and so its own saves; `tools/extract.py` and `tools/console.py` put the game's files and the build on the console. Both versions of one build can play together, different builds cannot.

`src/online_session.c` is the connection and the start of a level, `online_step.c` the exchange of controllers and checksums for each update, `online_screens.c` the menu. The netplay library (`netplay/`, a submodule: the shared repository xboxgames-online) and the SDK's `xnet.lib` are linked into the new section; the game's own network code is never started at the same time.

### How the consoles find each other

Online Co-op, Connection. The choice and the addresses are remembered. Everything is UDP, and sealed between the two consoles: a server cannot read or change it.

| Choice | How it works | What the player types |
|---|---|---|
| xboxhomebrew.store | The public server introduces the consoles. They then talk straight to each other if their routers allow it, otherwise the server relays | the room code |
| Own server | The same over your own server | its address once on both consoles, then the room code |
| Direct play | No server: the console that hosts is the server of its room (`netplay/game/online_host.c`) | the host's address, then the room code |

The list of players shows `direct` or `relay` beside the ping.

An address is a name or a number, with `:port` if it is not 7475 (a comma does as well: it is on the first page of the keyboard).

Your own server: [SELF-HOSTING.md](https://github.com/JizzyRivers/xboxgames-online/blob/main/SELF-HOSTING.md). This game is `45410066` in `NETPLAY_TITLES`.

Direct play works at once in a home network or a VPN. Over the internet the host's router must forward UDP port 7475 to the console, and the other player types the host's internet address, not the one on the screen. An xemu with the usual NAT network can join, but hosts only with that port forwarded in its settings.

`tools/play.py NAME SECONDS` lets two xemu copies play each other, `--real` over the public server, `--route own` or `--route direct` for the others, `--type` with the code (and address) typed on the game's keyboard.

The room page lists the players with their character and ping. After the level is chosen, both choose a character from six of that time (`online_characters` in `online_session.c`; the first two are the game's own pair). `online_characters.c` adds the models that a level does not have. Between two levels both consoles go through the menus to that page again (`online_session.next`), with the line of the last level selected. Who skips a scene skips it for both.

While BACK is held in a level or a scene, `online_list.c` shows the players, their characters and the ping. The game itself does not use that button there. The list is drawn on that console only, after the picture is complete, and changes nothing that the updates read.

One update normally is one frame. A console that needs longer asks for a longer update, up to three frames, and both play it: the speed of the game stays right, at fewer pictures.

Levels also read ahead from the disc while they are played: the archive of the next section, blocks of the level, the camera of a scene. The game goes on with them as soon as its own disc is ready, which is another update on every console. `src/online_loads.c` therefore sends "my reading is over" with the input, and both consoles go on in the update in which both have said so. Without it a scene inside a level began earlier on one console, and the games differed from there. The build `hunt` tests that: it holds the disc back on one console, starts a scene of the level by itself, and remembers every object of the last updates.

Tested on a real console with xemu: the whole first level, 41,603 updates without a difference (before the characters, scenes and longer updates were added); with those, 9,242 updates without a difference, 397 of them longer ones (2 or 3 frames), about 59 frames of game time a second, connected directly at 20 ms after meeting over the public server. Tested in xemu only: those, the three connections, the start of every level, pause, quit, a wrong code, a lost connection.

Left out for now: the screen after a level. A connection counts as lost after 10 seconds, during which the game stands still. With characters that a level does not have, little memory is left in some (1.3 MB).

A real console and xemu calculate differently in three ways:
- `rsqrtss` is rough on the console's processor and exact in xemu. build.py replaces all 335.
- Sines, arc tangents and logarithms keep 64 bits on the console, but only the 24 that the arithmetic is set to in xemu. build.py shortens every result (`"steady": "all"`), in the library too.
- Numbers of more than 24 bits (whole numbers, doubles) are cut off *before* a calculation by xemu's fast mode. This can only be switched off in xemu: `[perf] hard_fpu = false`, slower. **An xemu that plays with a console needs it**; `Play on PC.bat` has it, tests have `play.py --exact ab`.

`"noise": true` disturbs the last bits of sines for a test. `src/online_clean.c` clears all memory at the start (`/DJUNK=n`: fills it with numbers for a test; no difference found). `src/online_report.c` compares how both consoles calculate, names what differed on the screen, and writes `online_report.txt` beside the executable on a hard disk after every level, with the differing words of the players and views.

## Friends and messages

`src/online_friends.c` keeps the store on the line (`netplay/game/online_store.c`), tells friends where this console is, sends in the result of a level that was won online, and draws the small box at the top. `src/online_friendScreens.c` is the pages behind "Friends" on the Story page. Only a console that is linked with Proteus uses any of it.

`src/online_update.c` asks the store once, in the menus, for the newest build (`src/online_latest.c`, a plain list of names and versions). When it is newer than `ONLINE_BUILD` the small box says so and the Story page gets the line "Update to build N". The game does not replace itself: the list is no proof of anything, and a player may have other patches in the same file. It restarts the console into Proteus with a note in the launch data, and Proteus gets the build over https, puts it in and starts the game again. `ONLINE_BUILD` has to be the version in `recomp.ini` and the tag of the release.

- It runs from the first time the Story page opens. `patches/friends_net.patch` stops it when the game starts its own network (System Link): only one of the two can be up.
- All of it is called when the picture is complete, so it never touches the updates that both consoles play in step.
- The store knows a level by its number, 1 to 13. Both consoles make the same id for the result from the room's code, the seed and the round.
