"""plays with each other: our two xemu copies, one hosts and one joins, over a netplay server on this PC or the real one
usage: play.py NAME SECONDS [--real] [--script] [--log] [--shots] [--level N] [--difficulty N] [--then "ACTIONS"]
  --real     the server that the game uses by itself; otherwise netplay/server, started here
  --script   both players follow a script (tests), --length N for so many updates of each level; --log compares 16 values after every update
  --soak S  watch the first scene for S seconds and touch nothing  --mission N  the level, without the list  --characters 0,1  lines of the list of characters  --scenes S  the first scene is skipped after S seconds  --load S  how long a level may load
  --shots-fired  deadly shots, a checkpoint and a restart from it (online_scoreTest)
  --finish N the level is won after N updates
  --discs A,B --builds A,B   the discs in out/ of the two and the builds that are on them
  --route store|own|direct   how they find each other: own = a server at another port, direct = none (a needs exact_direct.toml, which forwards the port)
  --no-profile   the hard disk has no profile of this title yet: the menus begin differently
  --exact a|b|ab   that copy calculates as a real console does (hard_fpu = false: slower)
  --then     after SECONDS of play, for both: pressa:BUTTONS, pressb:BUTTONS, wait:N, shot, status, skip:SECONDS (the next scene), level:UPDATES, cutb (switches the second one off), poke (makes the games differ), report, hold or hold:a (BACK: the list of players), again:A,B (the characters of the next level, so many lines further down)"""
import json, os, struct, subprocess, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); from gdbmem import Gdb; from replay import compare
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); A = sys.argv; name, secs = A[1], int(A[2]); opt = lambda k, d: A[A.index(k) + 1] if k in A else d
# the first copy has the console's title ID and so other profiles than the second: as with a real console
t0 = time.time(); now = lambda: round(time.time() - t0, 1)
def say(*a): print(now(), *a, flush=True)
class Machine:
    def __init__(s, tag, n, iso):
        assert os.path.exists(os.path.join(HERE, "private", "xemu" + str(n or ""), "xemu.toml")), "no such xemu folder: it would open its first-run wizard"
        s.tag, s.port = tag, 12400 + (n or 1); s.S = json.load(open(os.path.join(HERE, "out", opt("--builds", "online,online").split(",")[tag == "b"], "symbols.json"))); s.x = subprocess.Popen(["D:/xemu/xemu.exe", "-dvd_path", os.path.join(HERE, "out", iso + ".iso"), "-config_path", os.path.join(HERE, "private", "xemu" + str(n or ""), ("exact_direct.toml" if tag == "a" and opt("--route", "store") == "direct" else "exact.toml") if tag in opt("--exact", "") else "xemu.toml"), "-gdb", f"tcp:127.0.0.1:{s.port}"], cwd="D:/xemu", stdout=open(os.path.join(HERE, "out", "logs", f"xemu-{tag}.txt"), "w"), stderr=subprocess.STDOUT)
    def read(s, at, n):
        g = Gdb(s.port)
        try: return b"".join(g.read(at + i, min(2048, n - i)) or b"" for i in range(0, n, 2048))
        finally: g.close()
    def write(s, at, d):
        g = Gdb(s.port); r = g.cmd(b"M%x,%x:" % (at, len(d)) + d.hex().encode()); g.close(); assert r == b"OK", r
    def ints(s, sym, n, off=0): return struct.unpack(f"<{n}i", s.read(s.S[sym] + off, 4 * n))
    def press(s, b): s.write(s.S["online_testPad"], struct.pack("<II", b, 4))
    def state(s): return s.ints("online_session", 12)
    def shot(s): subprocess.run(["powershell", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File", os.path.join(HERE, "tools", "grab.ps1"), "-Id", str(s.x.pid), "-Out", os.path.join(HERE, "out", "shots", f"{name}-{s.tag}_{int(now()):03}.png")])
    def text(s, sym): return s.read(s.S[sym], 200).split(b"\0")[0].decode("latin1")
def until(what, test, most, pause=1.5):                                     # each look stops the emulator for a moment, and its graphics do not always survive that
    end = time.time() + most
    while time.time() < end:
        if test(): say(what); return True
        time.sleep(pause)
    say("NOT:", what); return False
def ready(m):
    try: return m.read(0x79094C, 1)[0] == 101
    except Exception: return False
def calls(m, sp, at):                                                       # who called whom, from the words on the stack that follow a call
    import bisect, csv, json
    where = json.load(open(os.path.join(HERE, "config.json"))); d = open(where["xbe"], "rb").read(); f = [(int(r[0], 16), int(r[1] or 0), r[4]) for r in csv.reader(open(os.path.join(where.get("decomp") or os.path.expanduser("~/timesplitters-fp-xbox-decomp"), "config", "functions.csv"))) if r[0].startswith("0x")]; f.sort(); keys = [x[0] for x in f]
    st = b"".join((m.read(sp + i, 1024) or b"") for i in range(0, 8192, 1024)); w = struct.unpack(f"<{len(st) // 4}I", st); out = []
    for k, x in enumerate(w):
        i = bisect.bisect(keys, x) - 1
        if i < 0 or not f[i][0] < x < f[i][0] + f[i][1] or x > 0x380000: continue
        c = m.read(x - 6, 6)
        if c and (c[1] == 0xE8 or c[4] == 0xFF or c[0] == 0xFF or c[3] == 0xFF): out.append(f"{f[i][2]}+{x - f[i][0]:x} (" + " ".join(f"{y:x}" for y in w[k + 1:k + 5]) + ")")
    say(m.tag, f"stuck at {at:#x}, calls:\n     " + "\n     ".join(out[:22]))
def scene(m): return m.ints("online_session", 2, CHOOSING + 16)[0]
def skip(after, most=40):                                                   # a skips it, and with that for both
    if not until("a scene runs on both", lambda: all(scene(m) > 0 and m.read(0x70E164, 4) != b"\0\0\0\0" for m in both), most): return
    time.sleep(3 + after); [m.shot() for m in both]; a.press(0x80); until("it was skipped on both", lambda: all(scene(m) <= 0 for m in both), 10)
ROWS = "1234567890", "abcdefghij", "klmnopqrst", "uvwxyz,."
at = [0, -1]
def go(m, r, c, fresh=False):                                               # on the keyboard of the game; -1 is the column with Done
    if fresh: at[:] = [0, -1]
    def side():
        while at[1] != c: m.press(2 if c > at[1] else 1); at[1] += 1 if c > at[1] else -1; time.sleep(0.22)
    if at[0] < 3: side()                                                    # the last row has gaps
    while at[0] != r: m.press(8 if r > at[0] else 4); at[0] += 1 if r > at[0] else -1; time.sleep(0.22)
    side()
def typing(m, text):
    at[:] = [0, -1]
    for k in text: r = next(i for i, q in enumerate(ROWS) if k in q); go(m, r, ROWS[r].index(k)); m.press(0x80); time.sleep(0.22)
    m.shot(); go(m, 0, -1); m.press(0x80)
def main():
    if not until("both are in the menus", lambda: all(ready(m) for m in both), 40): return
    time.sleep(max(8, 8 + (now() - 14)))                                    # a slow start: the title takes longer as well
    for m in both: 
        if "--real" not in A: m.write(m.S["online_server"], b"\0" * 4); m.write(m.S["online_server"] + 0x24, bytes([10, 0, 2, 2]))
    for wait, key in ((0, 0x80), (3, 8), (1, 0x80), (4, 0x80), (1.5, 8), (0.6, 0x80)) + (((2, 0x80), (1.5, 8), (0.6, 0x80)) if "--no-profile" in A else ()):   # past the title and the profile; Story, Online Co-op
        time.sleep(wait); [m.press(key) for m in both]
    time.sleep(1.5); [m.shot() for m in both]
    if "--route" in A:                                                      # the choice itself is tested by hand (--menus --then)
        k = ["store", "own", "direct"].index(opt("--route", "")); where = b"10.0.2.2:7477" if k == 1 else b"10.0.2.2"
        for m in both: m.write(m.S["online_route"] + 4, struct.pack("<I40s40s", k, where, where))
    if "--menus" in A: actions(); return
    a.write(a.S["online_replay"] + 0x14, struct.pack("<I", 1))
    if not until("the room is open", lambda: a.state()[0] == 3, 15): return
    code = a.read(a.S["online_session"] + 0x30, 16); say("code", code.split(b"\0")[0].decode()); time.sleep(1); a.shot()
    if "--type" in A:                                                       # a wrong code first, then the right one; for direct play the address before each
        direct = opt("--route", "store") == "direct"; time.sleep(1); b.press(8); time.sleep(0.5)
        if direct: b.write(b.S["online_route"] + 48, b"\0" * 40)
        for typed in ("2222-2222-2222", code.split(b"\0")[0].decode()):
            b.press(0x80); time.sleep(1.5)
            if direct:
                if typed[0:9] == "2222-2222": typing(b, "10.0.2.2")
                else: b.shot(); go(b, 0, -1, True); b.press(0x80)          # it is still there
                time.sleep(1.5)
            typing(b, typed.replace("-", "").lower())
            if typed[0:9] == "2222-2222": until("the wrong code is refused", lambda: b.state()[0] == 6, 20); time.sleep(0.5); b.shot(); say(b.text("online_text")); b.press(0x80); time.sleep(1); b.press(8); time.sleep(0.5)
    else: b.write(b.S["online_session"] + 0x40, code); b.write(b.S["online_replay"] + 0x14, struct.pack("<I", 2))
    if not until("both are connected", lambda: a.state()[0] == b.state()[0] == 4, 15): return
    time.sleep(1.5); [m.shot() for m in both]
    o = (1 if "--script" in A else 0) | (2 if "--log" in A else 0) | (4 if "--shots-fired" in A else 0); [m.write(m.S["online_replay"], struct.pack("<I", o)) for m in both]; [m.write(m.S["online_replay"] + 0x28, struct.pack("<I", int(opt("--length", 0)))) for m in both]; [m.write(m.S["online_replay"] + 0x2C, struct.pack("<I", int(opt("--finish", 0)))) for m in both]
    a.press(0x80); time.sleep(2)
    for i in range(int(opt("--level", 0))): a.press(8); time.sleep(0.5)
    a.shot(); a.press(0x80); time.sleep(2)
    for i in range(int(opt("--difficulty", 0))): a.press(8); time.sleep(0.5)
    a.press(0x80)
    if not until("both choose a character", lambda: all(m.ints("online_session", 1, CHOOSING)[0] for m in both), 10): [m.shot() for m in both]; return
    time.sleep(1.5); want = [int(x) for x in opt("--characters", "0,1").split(",")]
    for m, w, n in zip(both, want, (0, 1)):
        for i in range(abs(w - n)): m.press(8 if w > n else 4); time.sleep(0.5)
    if "--mission" in A: [m.write(m.S["online_session"] + CHOOSING - 12 + 1, bytes([int(opt("--mission", 0))])) for m in both]     # one that this profile has not reached
    [m.shot() for m in both]; b.press(0x80); time.sleep(1.5); [m.shot() for m in both]; a.press(0x80)
    if "--soak" in A:                                                       # the scene without anybody looking: does it get through?
        time.sleep(float(opt("--soak", 30))); say("alive", *[m.x.poll() is None for m in both]); return
    if opt("--mission", "0") not in ("11", "12"): skip(float(opt("--scenes", 2)))                                        # the scene before the level
    if not until("both are in the level", lambda: all(m.ints("online_replay", 9)[8] > 5 for m in both), int(opt("--load", 35))):
        for m in both:
            m.shot(); g = Gdb(m.port); v = struct.unpack("<10I", bytes.fromhex(g.cmd(b"g").decode())[:40]); g.close(); calls(m, v[4], v[8])
        return
    for k in range(4 if "--shots" in A else 1): time.sleep(secs / (4 if "--shots" in A else 1)); [m.shot() for m in both]; say("updates", *[m.ints("online_replay", 9)[8] for m in both])
    actions()
def actions():
    for act in opt("--then", "").split():
        k, _, r = act.partition(":")
        if k == "wait": time.sleep(float(r))
        elif k == "shot": [m.shot() for m in both if m not in gone]
        elif k == "status": report()
        elif k == "players":
            for m in both:
                base = struct.unpack("<I", m.read(int(r, 16), 4))[0]
                for i in range(2): d = m.read(base + i * PSIZE + 0x70, 0x58); say(m.tag, i, " ".join(f"{0x70 + 4 * j:x}={v:.7g}" for j, v in enumerate(struct.unpack("<22f", d))))
        elif k == "poke": b.write(0x4E7950, b"\x01\x02\x03\x04"); say("the second game's random numbers were changed")
        elif k == "skip": skip(float(r or 2))
        elif k == "again":                                                    # the pages between two levels: other characters, lines A,B from where they are
            if not until("both choose again", lambda: all(m.ints("online_session", 1, CHOOSING)[0] and m.state()[0] == 4 for m in both), 60): [m.shot() for m in both]; return
            time.sleep(3); [m.shot() for m in both]
            for m, n in zip(both, r.split(",")):
                for i in range(int(n)): m.press(8); time.sleep(0.5)
            [m.shot() for m in both]; b.press(0x80); time.sleep(1.5); [m.shot() for m in both]; a.press(0x80)
        elif k == "hold":                                                     # BACK for four seconds, on both or only a
            for m in [a] if r == "a" else both: m.write(m.S["online_testPad"], struct.pack("<II", 0x100, 240))
            time.sleep(1.5); [m.shot() for m in both]; time.sleep(3)
        elif k == "level": until("both are in the next level", lambda: all(m.ints("online_replay", 9)[8] > int(r) for m in both), 60)
        elif k == "route":
            for m in both: say(m.tag, "connection", struct.unpack("<I40s40s", m.read(m.S["online_route"] + 4, 84)))
        elif k == "score":                                                    # kills and headshots of both players, what the game itself counted, who is ready, the mode
            for m in both:
                p = struct.unpack("<I", m.read(0x75CCC0, 4))[0]; own = [struct.unpack("<14f", m.read(p + i * 2508, 56)) if p else [0] * 14 for i in range(2)]
                say(m.tag, "kills, headshots", m.ints("online_scores", 4), "ready", m.ints("online_scoreReady", 2), "mode", struct.unpack("<i", m.read(0x7DE30C, 4))[0], "the game: kills, hits, head", [[int(o[j]) for j in (0, 9, 13)] for o in own])
        elif k == "trace":
            for m in both:
                n = m.ints("online_traced", 1)[0]; say(m.tag, "level changes:", n); d = m.read(m.S["online_trace"], 24 * 32)
                for i in range(max(0, n - 24), n): print("  ", " ".join(f"{v:08x}" for v in struct.unpack_from("<8I", d, i % 24 * 32)))
        elif k == "tests":                                                  # the last ones each copy calculated: here, there
            for m in both: d = m.read(m.S["online_session"] + 0x54, 2 * HELLO); say(m.tag, *[" ".join(f"{v:08x}" for v in struct.unpack_from("<14I", d, i * HELLO + HELLO - 56)) for i in range(2)])
        elif k == "report": print(a.read(a.S["online_reportText"], 8192).split(b"\0")[0].decode())
        elif k == "cutb": b.x.kill(); gone.append(b); say("the second console is switched off")
        else: {"pressa": a, "pressb": b}[k].press(int(r, 16)); say(act)
PSIZE = 5508
CHOOSING = 0x54 + 2 * (4 + 4 + 16 + 124 + 14 * 4) + 12                      # OnlineSession.choosing
HELLO = 4 + 4 + 16 + 124 + 14 * 4                                            # OnlineHello
def seen():                                                                 # which props differ in what was seen of them
    u = a.state()[10]
    for k in range(u - 1, u + 1):
        x, y = [struct.unpack("<2560I", m.read(m.ints("online_seenLog", 1)[0] % (1 << 32) + (k & 63) * 10240, 10240)) for m in both]
        for i in range(640):
            p, q = x[i * 4:i * 4 + 4], y[i * 4:i * 4 + 4]
            if p != q: print(f"  update {k} prop {i} model {p[0] & 0xFFFF} kind {p[0] >> 16:x}: unk00C {p[1]:x} / {q[1]:x}, room {p[2]:x} / {q[2]:x}, flags {p[3]:08x} / {q[3]:08x}")
def report():
    for m in both:
        if m in gone: continue
        say(m.tag, "memory left", m.ints("online_memoryFree", 1)[0] // 1024, "KB, models added", m.ints("online_modelsAdded", 1)[0], "characters", list(m.read(0x7DE414, 2)), "lengths", m.ints("online_lengths", 4))
        s = m.state(); r = m.ints("online_replay", 11); say(m.tag, f"state {s[0]} slot {s[2]} round {s[5]} lost {s[6]}; {r[8]} updates, {r[9]} slow, {s[8]} waited, longest {s[9]} ms, delay {s[11]}, differs {s[10]}, free pages {r[7]}, stage {m.read(0x79094C, 1)[0]}; {m.text('online_text')!r}")
        if s[10] and m is a and "--log" in A: seen()
        elif s[10] and m is a: print(a.read(a.S["online_reportText"], 8192).split(b"\0")[0].decode()[-2600:])
gone = []
PORT = "7477" if opt("--route", "store") == "own" else "7475"
server = None if "--real" in A or opt("--route", "store") == "direct" else subprocess.Popen(["node", os.path.join(HERE, "netplay/server/server.js")], env=dict(os.environ, NETPLAY_HOST="127.0.0.1", NETPLAY_PORT=PORT))
a, b = both = [Machine("a", int(opt("--a", 3)), opt("--discs", "online3c,online3").split(",")[0]), Machine("b", 2, opt("--discs", "online3c,online3").split(",")[1])]
try:
    main()
    if "--soak" not in A: report()
    if "--log" in A and not gone:
        for m in both:
            r = m.ints("online_replay", 11); d = m.read(r[4], r[3] * 64) if r[4] else b""; open(os.path.join(HERE, "out", "logs", f"{name}-{m.tag}.bin"), "wb").write(d)
        compare(name + "-a", name + "-b")
finally:
    for m in both:
        if m.x.poll() is None:
            subprocess.run(["powershell", "-NoProfile", "-Command", f"(Get-Process -Id {m.x.pid}).CloseMainWindow() | Out-Null"])
            try: m.x.wait(8)
            except subprocess.TimeoutExpired: m.x.kill()
        else: say(m.tag, "had ended by itself")
    if server: server.terminate()
