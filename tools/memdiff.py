"""memdiff.py RUNA RUNB TAG: where the memory of two runs differs, with the names of the variables and the objects it lies in"""
import bisect, collections, json, os, re, struct, sys
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); D = json.load(open(os.path.join(HERE, "config.json")))["decomp"]
L = lambda n, p: open(os.path.join(HERE, "out", "logs", f"{n}_{sys.argv[3]}.{p}"), "rb").read()
names = {}
sys.path.insert(0, HERE); import build
for n, a in build.original_names()[0].items(): names.setdefault(a, n)
for dp, _, fs in os.walk(D):
    if os.sep + "src" in dp or dp.endswith("include"):
        for f in fs:
            for m in re.finditer(r"\b(?:dword|word|byte|flt|unk|off|data)_([0-9A-F]{6})\b", open(os.path.join(dp, f), encoding="latin1").read()): names.setdefault(int(m.group(1), 16), m.group(0))
keys = sorted(names); near = lambda a: (lambda k: f"{names[k]}+{a - k:#x}")(keys[bisect.bisect_right(keys, a) - 1])
da, db = L(sys.argv[1], "data"), L(sys.argv[2], "data"); at = struct.unpack("<I", da[:4])[0]; u = lambda a: struct.unpack_from("<I", da, 4 + a - at)[0]
pa, pb = L(sys.argv[1], "pool"), L(sys.argv[2], "pool"); pool = struct.unpack("<I", pa[:4])[0]
print("pool at", hex(pool), hex(struct.unpack("<I", pb[:4])[0]))
import array
def diff(a, b): x, y = array.array("I", a), array.array("I", b); return [i * 4 for i in range(1, len(x)) if x[i] != y[i]]
c = collections.OrderedDict()
for o in diff(da, db): c.setdefault(near(at + o - 4).split("+")[0], []).append((at + o - 4, struct.unpack_from("<I", da, o)[0], struct.unpack_from("<I", db, o)[0]))
print("VARIABLES"); [print(f"  {n}: {len(v)} words", " ".join(f"{a:#x}:{x:#x}/{y:#x}" for a, x, y in v[:3])) for n, v in c.items()]
objs = [(u(0x72F5E8), 744, "prop", u(0x7B4FAC)), (u(0x7356D8), 3744, "chr", 32), (u(0x7B0C48), 5508, "player", 4), (u(0x7B0CE4), 4092, "view", 4)]
c = collections.OrderedDict()
for o in diff(pa, pb):
    a = pool + o - 4; k = next((f"{n}[{(a - b) // s}]" for b, s, n, m in objs if b <= a < b + s * m), None); off = next(((a - b) % s for b, s, n, m in objs if b <= a < b + s * m), 0)
    c.setdefault(k or f"pool {a & ~0xFFFF:#x}", []).append((off or a, struct.unpack_from("<I", pa, o)[0], struct.unpack_from("<I", pb, o)[0]))
print("POOL"); [print(f"  {n}: {len(v)} words", " ".join(f"{a:#x}:{x:#x}/{y:#x}" for a, x, y in v[:6])) for n, v in list(c.items())[:int(os.environ.get("MAX", 60))]]
