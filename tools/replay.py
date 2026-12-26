"""plays the first story level for two twice, side by side in our two xemu copies, with the same scripted controllers, and compares the logs
usage: replay.py NAME SECONDS [--shots] [--then "ACTIONS"] [--a "ACTIONS"] [--b "ACTIONS"]     extra actions of drive.py for the first and the second run, before the level
       replay.py --compare LOG LOG"""
import os, struct, subprocess, sys
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); PY = sys.executable
FIELDS = "update ticks gameTick clock sync syncCalls local pads players props health seen chrs views mode streaming".split()
MENUS = "@20 press:8 @21 press:80 @23 press:200 @24 press2:200 @26 press:8 press2:8 @27 press:80 press2:8 @28 press2:80 @33 press:80 @35 press:80 @37 press:80 @39 press:80".split()
def load(n): d = open(n if os.path.exists(n) else os.path.join(HERE, "out", "logs", n + ".bin"), "rb").read(); return [struct.unpack_from("<16I", d, i) for i in range(0, len(d) - 63, 64)]
def compare(a, b):
    x, y = load(a), load(b); n = min(len(x), len(y)); print(f"{a}: {len(x)} updates, {b}: {len(y)}; {n} compared"); same = True
    if not n: return
    for i, f in enumerate(FIELDS):
        d = [k for k in range(n) if x[k][i] != y[k][i]]
        print(f"  {f:10} " + (f"differs in {len(d)}, first at update {d[0]}: {x[d[0]][i]:#x} / {y[d[0]][i]:#x}" if d else "the same") + f"   ({len(set(r[i] for r in x[:n]))} different values)")
if __name__ == "__main__":
    if sys.argv[1] == "--compare": compare(*sys.argv[2:4]); sys.exit()
    name, secs = sys.argv[1], int(sys.argv[2]); opt = lambda k: sys.argv[sys.argv.index(k) + 1].split() if k in sys.argv else []
    ps = []; disc = name.split("-")[0]; disc = disc if os.path.exists(os.path.join(HERE, "out", disc + ".iso")) else "test"      # out/BUILD.iso, or else out/test.iso
    for v, x in (("a", []), ("b", ["--xemu", "2"])):
        acts = ["@18", *opt("--" + v), *MENUS, "@50", "press:200"]; t = 50
        if "--shots" in sys.argv:
            for k in range(1, 7): acts += [f"@{t + secs * k // 6}", "shot"]
        acts += opt("--then")
        acts += [f"@{t + secs}", "log", "mem:online_replay:40"]
        ps.append((v, subprocess.Popen([PY, "drive.py", os.path.join(HERE, "out", disc + ".iso"), f"{name}-{v}", *x, *acts], cwd=os.path.join(HERE, "tools"), stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)))
    for v, p in ps: o = p.communicate()[0]; print(v, "\n  ".join(l for l in o.splitlines() if "press" not in l and "picture" not in l))
    compare(f"{name}-a", f"{name}-b")
