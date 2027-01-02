# timesplitters dx

timesplitters future perfect, the og xbox one, w the stuff it shoulda had: **online story co-op** n **shared mapmaker maps**. (used to be called tsfp-online, same thing)

story co-op over the internet: two xboxes, two couches, one campaign. the game shipped with story co-op on split screen only, so we fixed that 20 years late

each of u gets the whole screen. no split screen, no squintin

## props first

none of this happens without [nrgst183](https://github.com/nrgst183) n the [timesplitters-fp-xbox-decomp](https://github.com/nrgst183/timesplitters-fp-xbox-decomp). thats a byte matching decomp of the whole game, an insane amount of work, n we just bolt stuff onto it. go star it, go help it, theres functions left to match

## what works

- whole first level played on a real xbox with an xemu on the other end. 41,603 updates, not one difference
- the newer build on the real xbox too: joined with a room code off the public relay, went direct at 20 ms, 9,242 updates with explosions n an added character, not one difference, n it stayed at normal speed
- level 1 into level 2 on the real xbox, the spot where it used to freeze. xbox hosted, xemu joined, 29,225 updates over both levels, not one difference, longest wait on the xbox was 60 ms
- same thing again w build 10: level 1, pick new characters, into level 2. direct at 18 ms, 25,733 updates, not one difference
- host / join with a room code, player list, ping, says if ur direct or on a relay
- 3 ways to connect: the public relay, ur own relay, or straight to each other with no server
- cutscenes play on both, one person skips it n it skips for both
- pick ur character, 6 per level, all from the right time period. u get to pick again before every level
- hold **back** while playin to see whos on, who theyre playin as n the ping
- kills, headshots n score for both of u after every level, online n split screen. 100 a kill, 50 more if it was a headshot. restart from a checkpoint n u lose what u got after it. waits for **a** from both, 30 seconds max. xemu to xemu so far, the real xbox test is next
- level 2 up to n thru the castle gate, on a real xbox w an xemu. that cutscene used to knock the two games apart, now both wait for each others disc
- friends in the game: see whos on, invite em, they join w no code. messages too, typed or one of the quick ones. story > friends, u gotta link ur xbox in [nomad](https://github.com/JizzyRivers/proteus) first
- it says when a newer build is out: a blade slides in, hit update now n nomad gets it, puts it in n starts the game again. its under story > update too. xemu only so far
- build 14 shows ur friends avatars, frames n name colors. that part ran on a real xbox
- share mapmaker maps right from the game: browse, search, download, upload, vote. theres over 100 community maps on there. uploaded one from a real xbox, pulled it back down n played it
- if one console chokes on an explosion both take bigger steps, so the game stays full speed insteada goin slow motion

## what dont, or aint proven yet

- two real xboxes together, so far one side was always an xemu
- own server n direct play on a real xbox. works xemu to xemu, the console test is next
- the levels after that all start n run in sync for the first few seconds, nobody played em thru
- somebody drops out, the game sits there for 10 seconds before it gives up
- u hear sounds from around both players, its a feature now
- some levels are real tight on memory with the extra characters
- both of u need the exact same build
- voice notes n game nights in the friends pages are in there but nobody tested em yet

## just wanna play

get [nomad](https://github.com/JizzyRivers/proteus) on ur xbox n grab the patch from [releases](https://github.com/JizzyRivers/timesplitters-dx/releases). it builds the dx version from ur own copy, us retail, unpacked or a `.cci` / `.iso`. no pc stuff needed, the rest down here is for buildin it urself

## u need

- ur own copy of the game, us retail. nothin from the game is in here n nobody here is gonna send u one
- a modded xbox, or xemu
- only to build it: windows, python 3.12, git, the xbox sdk with visual c++ 7.1, n the [decomp](https://github.com/nrgst183/timesplitters-fp-xbox-decomp)

**xemu playin with a real xbox needs `hard_fpu = false` under `[perf]` in its toml**. slower, but without it the two do math different n the game drifts apart. ask me how i know

## build it

```
git clone --recurse-submodules https://github.com/JizzyRivers/timesplitters-dx
```

copy `config.example.json` to `config.json`, fill in where ur stuff is, then

```
python build.py online --iso=online     disc image for xemu, out/online.iso
python build.py online --console        default.xbe for a real xbox, out/online/default.xbe
```

to get it on the console: `python tools/extract.py private/console` pulls the files outta ur disc image, then `python tools/console.py ur.xbox.ip --data --xbe online` sends it all over ftp into `F:\Homebrew\TSFP-Online`. it only ever writes in that one folder

## play

story > online co-op. one hosts, reads the code out loud, the other one joins n types it in. thats it

**online co-op > connection** if u wanna change how u find each other

| | whats it do | friend types |
|---|---|---|
| xboxhomebrew.store | public relay, goes direct if ur routers are cool with it | the code |
| own server | same but its ur box. both of u put the address in once | the code |
| direct play | no server. best one for the same house or a vpn | hosts ip n the code |

- **run ur own relay**: its one node file, [guide is here](https://github.com/JizzyRivers/xboxgames-online/blob/main/SELF-HOSTING.md)
- direct play over the internet: the host forwards udp 7475 to the xbox, n the friend types the hosts internet ip, not the one on the screen
- xemu can join direct play fine. hostin from it needs that port forwarded in xemu too

## maps

mapmaker > online maps. grab what other people made, it lands in ur normal mapmaker list n u can play it right there. upload one of urs n u get a 6 character code to give out, anybody can load it with that. it shows up in the public list once somebody looked at it

- the maps live on xboxhomebrew.store, u need a network cable n thats it, no account needed
- every map gets checked on the server n again on ur console before the game touches it, cuz the game believes anything a map file tells it
- maps u made with the regular disc game show up for upload too. it only reads em
- ur profile name goes on the map. got an account? link ur xbox in [nomad](https://github.com/JizzyRivers/proteus) (white button) n the maps u send go under that insteada
- sent some before u linked? send the same one again from the same xbox, it keeps its code n moves to ur account
- takin one back down works from the console that sent it

when somethin goes sideways in co-op theres an `online_report.txt` next to the xbe after a level

## how it works

the original xbe stays put. our code goes in a new section on the end n the functions we change get a jump to it. both consoles run the entire game n only send each other the buttons, so every single update has to come out the same on both, down to the last bit. a pentium 3 n an emulator dont even agree on what a sine is, so that was fun

long version with all the gory details: [docs/HOW-IT-WORKS.md](docs/HOW-IT-WORKS.md)

the netplay itself is its own repo, [xboxgames-online](https://github.com/JizzyRivers/xboxgames-online), so other games can use it. its in `netplay/` as a submodule. wanna do another game? [start here](https://github.com/JizzyRivers/xboxgames-online/blob/main/GAMES.md)

## licence stuff

- our own code n docs: bsd 2 clause or cc0, whichever u like. its in [LICENSE](LICENSE)
- `netplay/` is bsd 2 clause or cc0
- the decomp is mit for their own work, that dont cover the game itself. who made what is in [NOTICE.md](NOTICE.md)
- dont post xbes or isos built with this, theyre full of the games code. share the source, everybody brings their own disc
