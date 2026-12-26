"""Boots a disc in our xemu copy and follows a script while it runs.
usage: drive.py ISO NAME [--xemu N] ACTION ...
  @T            wait until T seconds after the start
  shot          picture out/shots/NAME_<seconds>.png
  press:BUTTONS hold buttons (hex, the game's own bits) for 4 updates: needs online_testPad in the build
  press2:BUTTONS the same for the second controller
  mem:A:N       print N bytes (hex) at A, a number or a symbol of the build
  set:A=V       write 4 bytes; A may be symbol+offset
  log           save the log of online_replay to out/logs/NAME.bin
  until:N       let the test wait in front of update N of the level
  dump:TAG      save the game's variables and its memory pool
  sounds        how well do the counted ends of the sounds agree with the hardware?
  str:A         print the text at A
  hit:A         does the game get to A within 3 seconds?
SYMBOLS=out/NAME/symbols.json gives the names."""
import json, os, re, struct, subprocess, sys, time
from gdbmem import Gdb
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); a = sys.argv[1:]; n = a.pop(a.index("--xemu") + 1) if "--xemu" in a else ""; a = [x for x in a if x != "--xemu"]
iso, name, acts = a[0], a[1], a[2:]; port = 12400 + int(n or 1); p = os.path.join(HERE, "out", re.sub(r"-.*", "", name), "symbols.json"); syms = json.load(open(p)) if os.path.exists(p) else {}
addr = lambda s: sum(syms[x] if x in syms else int(x, 16) for x in s.split("+"))
x = subprocess.Popen(["D:/xemu/xemu.exe", "-dvd_path", os.path.abspath(iso), "-config_path", os.path.join(HERE, "private", "xemu" + n, "xemu.toml"), "-gdb", f"tcp:127.0.0.1:{port}"], cwd="D:/xemu", stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
t0 = time.time(); now = lambda: round(time.time() - t0)
def grab():
    f = os.path.join(HERE, "out", "shots", f"{name}_{now()}.png"); subprocess.run(["powershell", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File", os.path.join(HERE, "tools", "grab.ps1"), "-Id", str(x.pid), "-Out", f]); print(now(), "picture", f, flush=True)
try:
    for act in acts:
        if x.poll() is not None: print("xemu has ended"); break
        k, _, r = act.partition(":")
        if k[0] == "@": time.sleep(max(0, float(k[1:]) - (time.time() - t0)))
        elif k == "shot": grab()
        else:
            g = Gdb(port)
            if k == "press2": g.cmd(b"M%x,8:" % (addr("online_testPad") + 8) + (int(r, 16).to_bytes(4, "little") + (4).to_bytes(4, "little")).hex().encode()); print(now(), act, flush=True)
            elif k == "press": print(now(), act, g.cmd(b"M%x,8:" % addr("online_testPad") + (int(r, 16).to_bytes(4, "little") + (4).to_bytes(4, "little")).hex().encode()).decode(), flush=True)
            elif k == "mem": s, c = r.split(":"); v = g.read(addr(s), int(c, 16)); print(now(), act, v.hex(" ", 4) if v else "not readable", flush=True)
            elif k == "set": s, v = r.split("="); print(now(), act, g.cmd(b"M%x,4:" % addr(s) + (int(v, 0) & 0xFFFFFFFF).to_bytes(4, "little").hex().encode()).decode(), flush=True)
            elif k == "log":
                h = struct.unpack("<11I", g.read(addr("online_replay"), 44)); f = os.path.join(HERE, "out", "logs", name + ".bin"); os.makedirs(os.path.dirname(f), exist_ok=True)
                d = b"".join(g.read(h[4] + i, min(2048, h[3] * 64 - i)) for i in range(0, h[3] * 64, 2048)) if h[4] else b""
                open(f, "wb").write(d); print(now(), f"log: {h[3]} updates, {h[9]} of them longer than a frame, fewest free pages {h[7]}", flush=True)
            elif k == "until":
                g.cmd(b"M%x,4:" % (addr("online_replay") + 0x14) + int(r).to_bytes(4, "little").hex().encode()); g.close(); end = time.time() + 50
                while time.time() < end:
                    time.sleep(2); g = Gdb(port); v = [struct.unpack("<I", g.read(addr("online_replay") + 0x20, 4))[0] == int(r)]
                    if v[0] or time.time() > end - 3: break
                    g.close()
                print(now(), act, "waiting there" if v[0] else "NOT reached", flush=True)
            elif k == "dump":
                m = struct.unpack("<I", g.read(0x6B7A24, 4))[0]; d = os.path.join(HERE, "out", "logs")
                for part, at, size in ((("data", 0x4B82C0, 0x333594), ("pool", m, 0x2CEC000))):
                    with open(os.path.join(d, f"{name}_{r}.{part}"), "wb") as f:
                        f.write(struct.pack("<I", at))
                        for i in range(0, size, 0x8000): f.write(g.read(at + i, min(0x8000, size - i)))
                print(now(), act, "saved", flush=True)
            elif k == "sounds":
                n = struct.unpack("<I", g.read(addr("online_measures"), 4))[0]; d = b"".join(g.read(addr("online_measure") + i, min(2048, n * 32 - i)) for i in range(0, n * 32, 2048)); m = [struct.unpack_from("<8I", d, i * 32) for i in range(n)]
                for mem in (0, 1):
                    q = [r for r in m if r[3] == mem and r[6] and r[4]]; e = sorted(r[5] - r[7] for r in q); f = sorted(r[4] - r[6] for r in q); w = max(q, key=lambda r: abs(r[5] - r[7]), default=None)
                    print(now(), f"sounds from {'memory' if mem else 'the disc'}: {len(q)} of {sum(r[3] == mem for r in m)} heard by both; frames our start is later: {f[:1]} median {f[len(f) // 2:][:1]} {f[-1:]}; our end is later: {e[:1]} median {e[len(e) // 2:][:1]} {e[-1:]}; worst {w}", flush=True)
            elif k == "str": v = g.read(addr(r), 256); print(now(), act, v.split(b"\0")[0] if v else None, flush=True)
            elif k == "hit":
                b = b"%x" % addr(r); g.cmd(b"Z1," + b + b",1"); g.s.sendall(b"$c#63"); g.s.settimeout(3)
                try: g.reply(); print(now(), act, "reached", flush=True)
                except TimeoutError: g.s.settimeout(10); g.s.sendall(b"\x03"); g.reply(); print(now(), act, "NOT reached", flush=True)
                g.cmd(b"z1," + b + b",1")
            g.close()
finally:
    if x.poll() is None:
        subprocess.run(["powershell", "-NoProfile", "-Command", f"(Get-Process -Id {x.pid}).CloseMainWindow() | Out-Null"]);
        try: x.wait(8)
        except subprocess.TimeoutExpired: x.kill()
