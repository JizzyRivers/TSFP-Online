# Netplay

Online play for original Xbox games that never had it, or only had system
link: recompiled games first of all.

- `server/`: introduces consoles and relays for those that cannot reach each
  other. Node, no dependencies.
- `client/`: the C library a game links with. Uses
  [Monocypher](https://monocypher.org) for the cryptography.
- `game/`: the same as one source file, for games built with the Xbox SDK's own
  compiler.
- [INTEGRATING.md](INTEGRATING.md): adding it to a game.
- [PROTOCOL.md](PROTOCOL.md): the packets, and what is and is not protected.

```
node netplay/server/server.js      # UDP 7475; counts at http://127.0.0.1:7476
node --test netplay/test           # real clients against a real server; needs gcc
```

## Trying it on an Xbox

`test/xbox/build.sh` (needs docker) makes `test/xbox/out/NetplayTest.iso`, for
xemu, and `default.xbe`, for a folder on a console's hard drive. Host or join,
and it shows whether the players are connected directly, the ping, the loss,
and a square for each that its left stick moves on both screens.

With only one Xbox, `test/partner.c` is the other player:

```
cd netplay
gcc -O2 -o partner test/partner.c client/netplay.c client/monocypher/monocypher.c -lm
./partner host                   # prints the code to type on the Xbox
./partner join ABCD-EFGH-JKLM    # or joins the Xbox's room
```

Several xemus at once, unattended: `partner host 3600` prints a code,
`test/xbox/build.sh <code>` makes `out/auto.iso`, which joins that room by
itself, and the host prints what it hears from each (three at most). Every xemu
needs its own copy of the hard disk image.

## Running the server

The server needs its UDP port reachable from the internet. Cloudflare's proxy
does not carry UDP, so its DNS name must be a "DNS only" record, which shows
the machine's address. `ops/deploy-netplay.sh` installs or
updates it there over SSH (`ops/systemd/homebrew-netplay.service`), with a Node
of its own under `/opt/homebrew-netplay`.
