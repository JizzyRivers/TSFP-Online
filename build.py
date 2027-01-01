"""Builds a modified Xbox executable from your own default.xbe and our C code.

usage: python build.py NAME [--iso[=DISC]] [--check-only] [--console]
  NAME    a build of builds.json; out/NAME/default.xbe is written
  --console   for the hard disk of a console: own title ID, so that it has its own saves
  --as=1  it takes itself for build 1, to try the way to a newer one
  --iso   also put it on a test disc, out/test.iso or out/DISC.iso (a copy; your disc image is only read)

The original code and data stay at their addresses. Our code goes into a new section behind them, and each original function that
a source file defines gets a jump to the new one. Nothing is built when a source file defines something whose place is not certain:
see the rules in class Program.
"""
import csv, hashlib, json, os, re, shutil, struct, subprocess, sys, zlib
HERE = os.path.dirname(os.path.abspath(__file__))
C = json.load(open(os.path.join(HERE, "config.json")))
XBE_SHA = "3cfd001a84fc3e08175d6c4b2e42ebf49577a089b5d0bd87ac724f61a41816bc"
BASE, NEW_VA, SECTION, SECTOR = 0x10000, 0x8A0000, b"ONLINE", 2048
FLAGS = ["/nologo", "/c", "/O2", "/G6", "/arch:SSE", "/Gy", "/GF", "/MT", "/W3", "/D_XBOX", "/DNDEBUG"]
OURS = "online_"                                                            # names that are new and have no original
SDK_CONSTANTS = {"D3DPRIMITIVETOVERTEXCOUNT", "D3DTEXTUREDIRECTENCODE"}      # tables that D3D8.h puts into every file; never written, so a copy is as good
AUTO = re.compile(r"^(?:sub|dword|word|byte|flt|dbl|off|unk|data)_([0-9A-Fa-f]{5,6})$")
DATA, BSS, WRITE, LINK_REMOVE, LINK_INFO, CODE = 0x40, 0x80, 0x80000000, 0x800, 0x200, 0x20
up = lambda n, a: (n + a - 1) & ~(a - 1)
class Refused(Exception): pass

def original_names():
    names = {}; d = os.path.join(C["decomp"], "config")
    files = [os.path.join(d, "symbols.txt")] + sorted(os.path.join(d, "symbols", f) for f in os.listdir(os.path.join(d, "symbols")) if f.endswith(".txt"))
    for p in files:
        for line in open(p, encoding="latin1"):
            w = line.split("#")[0].split()
            if len(w) == 2: names.setdefault(w[1], int(w[0], 16))
    funcs = {int(r["address"], 16): r for r in csv.DictReader(open(os.path.join(d, "functions.csv")))}
    return names, funcs

class Obj:
    lib = False                                                             # from a library of the SDK
    net = False                                                             # uses the names of the library, not the game's functions of the same names

    def __init__(self, path, src, d=None):
        d = d or open(path, "rb").read(); self.src = src; self.secs = []; self.syms = {}
        _, ns, _, sp, n, opt, _ = struct.unpack_from("<HHIIIHH", d); st = sp + n * 18; i = 0
        name = lambda b: d[(o := st + struct.unpack("<I", b[4:])[0]):d.index(b"\0", o)].decode() if b[:4] == b"\0" * 4 else b.rstrip(b"\0").decode()
        while i < n:
            nm, v, s, ty, cl, ax = struct.unpack_from("<8sIhHBB", d, sp + i * 18)
            self.syms[i] = dict(name=name(nm), value=v, sec=s, func=ty == 0x20, cls=cl); i += 1 + ax
        for k in range(ns):
            nm, _, _, size, raw, rel, _, nr, _, ch = struct.unpack_from("<8s6IHHI", d, 20 + opt + k * 40)
            if ch & 0x01000000: raise Refused(f"{src}: too many relocations in one section")
            self.secs.append(dict(name=nm.rstrip(b"\0").decode(), size=size, ch=ch, data=b"\0" * size if ch & BSS or not raw else d[raw:raw + size],
                                  rels=[struct.unpack_from("<IIH", d, rel + r * 10) for r in range(nr)], align=1 << max(0, ((ch >> 20) & 15) - 1), va=None))

def members(path):
    """the files in a library"""
    d = open(path, "rb").read(); o = 8; longn = b""
    while o < len(d):
        n, size = d[o:o + 16].decode().rstrip(), int(d[o + 48:o + 58]); b = d[o + 60:o + 60 + size]; o += 60 + size + (size & 1)
        if n == "//": longn = b
        elif n != "/": yield (longn[int(n[1:]):].split(b"\0")[0].decode() if n[0] == "/" else n.rstrip("/")).split("\\")[-1], b

class Library:
    """a library of the SDK: its names, and the numbers of the kernel's functions"""
    def __init__(self, names):
        lib = os.path.join(C["xdk"], "lib"); self.defs = {}; self.kernel = {}
        for l in names:
            for n, b in members(os.path.join(lib, l)):
                if b[:4] == b"\0\0\xff\xff": continue
                o = Obj(None, n, b); o.lib = o.net = True
                for s in o.syms.values():
                    if s["cls"] == 2 and s["sec"] > 0: self.defs.setdefault(s["name"], (o, s))
        for n, b in members(os.path.join(lib, "xboxkrnl.lib")):
            if b[:4] == b"\0\0\xff\xff": ordinal, kind = struct.unpack_from("<HH", b, 16); self.kernel[b[20:].split(b"\0")[0].decode()] = ordinal, kind & 3

def is_literal(n): return n.startswith("??_C@") or n.startswith("__real@") or n.startswith("__xmm@")

class Program:
    """Rules. From a file of the decompilation only the chosen functions are used, with a jump at their original address; everything else
    in it stands for the original. Every variable such a file defines must have an original address, which is used in place of ours.
    New functions and variables, in our own files or added by a patch, are called online_... Anything else is refused."""
    def __init__(self, build):
        self.names, self.funcs = original_names(); self.jumps = {}; self.pinned = {}; self.where = {}; self.count = [0, 0]; self.audited = [0, 0]
        self.xbe = open(C["xbe"], "rb").read(); u = lambda o: struct.unpack_from("<I", self.xbe, o)[0]
        self.xsecs = [struct.unpack_from("<5I", self.xbe, u(0x120) - BASE + i * 56) for i in range(u(0x11C))]
        self.imports = {}; slot = 0x475780
        while self.read(slot, 4) != b"\0\0\0\0": self.imports[struct.unpack("<I", self.read(slot, 4))[0] & 0x7FFFFFFF] = slot; slot += 4
        self.objs = []; bad = []; roots = []
        for t in build.get("take", []):
            o = self.compile(self.prepare(t["file"], t.get("patch")), os.path.dirname(t["file"])); o.take = set(t["functions"]); self.objs.append(o)
        for f in build.get("ours", []):
            f = f if type(f) is dict else {"file": f}; o = self.compile(os.path.join(HERE, f["file"]), "src/b", f.get("flags"), f.get("outside")); o.take = None; o.net = f.get("net", False); self.objs.append(o)
        self.library = Library(build["libs"]) if "libs" in build else None; self.stubs = {}
        for o in self.objs:
            found = set()
            for s in o.syms.values():
                if s["cls"] not in (2, 3): continue
                n = s["name"]; common = s["cls"] == 2 and s["sec"] == 0 and s["value"] > 0
                if s["sec"] <= 0 and not common: continue
                sec = o.secs[s["sec"] - 1] if s["sec"] > 0 else None
                if sec and (n == sec["name"] or sec["ch"] & (LINK_REMOVE | LINK_INFO)) or is_literal(n): continue
                bare = n[1:] if n.startswith("_") else n; a = self.original(bare); new = bare.startswith((OURS, "?" + OURS))
                if s["func"]:
                    if o.take is None:
                        if s["cls"] == 2 and not new: bad.append(f"{o.src}: function {bare} is not called {OURS}...")
                        if s["cls"] == 3 and a is not None: bad.append(f"{o.src}: the game has a function {bare} of its own, which would be used instead")
                        roots.append((o, s["sec"] - 1))
                    elif bare in o.take:
                        found.add(bare); f = self.funcs.get(a)
                        if not f or int(f["size"] or 0) < 5: bad.append(f"{o.src}: {bare} has no known original of 5 bytes or more"); continue
                        if f["state"] != "matching": bad.append(f"{o.src}: the source of {bare} is not proven ({f['state']})")
                        if a in self.jumps: bad.append(f"{bare} is taken twice")
                        self.jumps[a] = (o, s, bare); roots.append((o, s["sec"] - 1))
                elif sec and sec["ch"] & CODE: continue                     # a label or a jump table in the code
                elif a is not None: self.pinned[bare] = a
                elif bare in SDK_CONSTANTS and sec and not sec["ch"] & WRITE: continue
                elif not new: bad.append(f"{o.src}: variable {bare} is not pinned to an original address and is not called {OURS}...")
                elif common: bad.append(f"{o.src}: give {bare} an initial value or make it static")
            for n in (o.take or set()) - found: bad.append(f"{o.src}: {n} is not defined there")
            if o.take is not None: bad += self.audit(o)
        if bad: raise Refused("\n".join(bad))
        for o in self.objs:                                                 # what is new and can be used from other files
            for s in o.syms.values():
                if s["cls"] == 2 and s["sec"] > 0 and s["name"][1:].startswith(OURS):
                    if s["name"] in self.where: raise Refused(f"{s['name']} is defined twice")
                    self.where[s["name"]] = (o, s)
        va = NEW_VA + 16; literal = {}; kept = []; todo = roots
        while todo:                                                         # places for the chosen functions and all they need
            o, i = todo.pop(0); sec = o.secs[i]
            if sec["va"] is not None: continue
            lit = next((s["name"] for s in o.syms.values() if s["sec"] == i + 1 and is_literal(s["name"])), None)
            if lit in literal: sec["va"] = literal[lit]; continue
            va = up(va, max(16 if sec["ch"] & CODE else 4, sec["align"])); sec["va"] = va; va += sec["size"]; kept.append((o, sec))
            if lit: literal[lit] = sec["va"]
            for _, si, _ in sec["rels"]:
                p = self.place(o, o.syms[si])
                if type(p) is tuple: todo.append((p[0], p[1]["sec"] - 1))
        for n in self.stubs: self.stubs[n] = va = up(va, 8); va += 6         # jumps to functions of the kernel
        image = bytearray(va - NEW_VA); image[:16] = b"TSFP-ONLINE\0\0\0\0\0"
        for n, at in self.stubs.items(): image[at - NEW_VA:at - NEW_VA + 6] = b"\xFF\x25" + struct.pack("<I", self.imports[self.library.kernel[n][0]])
        for o, sec in kept:
            body = bytearray(sec["data"])
            for off, si, t in sec["rels"]:
                if t not in (6, 0x14): raise Refused(f"{o.src}: relocation type {t:#x} for {o.syms[si]['name']}")
                p = self.place(o, o.syms[si]); tgt = self.at(p) if type(p) is tuple else p; old = struct.unpack_from("<I", body, off)[0]
                struct.pack_into("<I", body, off, (old + tgt - (sec["va"] + off + 4 if t == 0x14 else 0)) & 0xFFFFFFFF); self.count[t == 6] += 1
            image[sec["va"] - NEW_VA:sec["va"] - NEW_VA + sec["size"]] = body
        self.image = bytes(image); self.code = [(sec["va"], sec["size"]) for o, sec in kept if sec["ch"] & CODE]; self.edits = {}
        if build.get("steady"): steady(self, build["steady"] == "all", build.get("noise"))
        if "_online_build" in self.where: at = self.at(self.where["_online_build"]) - NEW_VA; self.image = self.image[:at] + struct.pack("<I", (0x7E57 if build.get("test") else zlib.crc32(self.image + repr(sorted(self.edits.items())).encode())) & 0x7FFFFFFF) + self.image[at + 4:]
        self.jump_to = {a: self.at((o, s)) for a, (o, s, _) in self.jumps.items()}

    @staticmethod
    def at(p): return p[0].secs[p[1]["sec"] - 1]["va"] + p[1]["value"]

    def original(self, bare):
        """address of a name of the original; online_kernel_N is the game's own import of kernel function N"""
        if bare in self.names: return self.names[bare]
        if bare.lstrip("_") in self.names: return self.names[bare.lstrip("_")]
        if bare.startswith(OURS + "kernel_"): return self.imports[int(bare.rsplit("_", 1)[1])]
        m = AUTO.match(bare); return int(m.group(1), 16) if m else None

    def place(self, o, s):
        """an original address, or (object, symbol) of ours"""
        n = s["name"]
        if n == "__fltused": return 0x9875
        if o.net:
            if s["sec"] > 0 and (o.lib or s["cls"] != 2): return o, s
            p = self.outside(n)
            if p is not None: return p
        bare = n[1:] if n.startswith("_") else n; a = self.original(bare)
        if a in self.jumps: return self.jumps[a][:2]
        if a is not None and not is_literal(n): return a
        if n in self.where: return self.where[n]
        if s["sec"] > 0:
            if n == o.secs[s["sec"] - 1]["name"] and o.secs[s["sec"] - 1]["ch"] & WRITE: raise Refused(f"{o.src}: a nameless reference into {n}")
            return o, s
        raise Refused(f"{o.src}: {n} is not known")

    def outside(self, n):
        """for a library and what is written for it: the library itself, what we supply to it, the kernel"""
        if n in self.library.defs: return self.library.defs[n]
        ours = "_" + OURS + n[1:]
        if ours in self.where: return self.where[ours]
        slot = n.startswith("__imp_"); k = n[6:] if slot else n; number, kind = self.library.kernel.get(k, (None, 0))
        if number is None: return None
        if number not in self.imports: raise Refused(f"the game does not import {k} ({number}) from the kernel")
        if slot or kind: return self.imports[number]                        # the address of a variable is used through its slot
        return self.stubs.setdefault(n, 0)

    def read(self, va, n):
        for _, v, _, ro, rs in self.xsecs:
            if v <= va and va + n <= v + rs: return self.xbe[ro + va - v:ro + va - v + n]

    def audit(self, o):
        """every function of the file whose bytes are the original's: each named reference must lead where the original's leads"""
        bad = []
        for s in o.syms.values():
            if not s["func"] or s["sec"] <= 0 or s["cls"] not in (2, 3): continue
            sec = o.secs[s["sec"] - 1]; bare = s["name"][1:]; a = self.original(bare)
            if a is None or s["value"]: continue
            holes = {off + k for off, _, _ in sec["rels"] for k in range(4)}; size = int((self.funcs.get(a) or {}).get("size") or 0); orig = self.read(a, min(size, sec["size"]))
            if not orig or size > sec["size"] or any(x != y for k, (x, y) in enumerate(zip(sec["data"], orig)) if k not in holes): continue
            self.audited[0] += 1
            for off, si, t in sec["rels"]:
                r = o.syms[si]
                if off + 4 > len(orig) or is_literal(r["name"]) or r["sec"] == s["sec"]: continue
                to = self.original(r["name"][1:] if r["name"].startswith("_") else r["name"])
                was = (struct.unpack_from("<I", orig, off)[0] - struct.unpack_from("<I", sec["data"], off)[0] + (a + off + 4 if t == 0x14 else 0)) & 0xFFFFFFFF
                if to != was: bad.append(f"{o.src}: {bare} uses {r['name']}, which the original has at {was:#x}, not {to and hex(to)}")
                else: self.audited[1] += 1
        return bad

    def prepare(self, file, patch):
        """a copy of a file of the decompilation, with our patch"""
        gen = os.path.join(HERE, "out", "gen"); dst = os.path.join(gen, file); os.makedirs(os.path.dirname(dst), exist_ok=True); shutil.copyfile(os.path.join(C["decomp"], file), dst)
        if patch:
            r = subprocess.run(["git", "apply", "--ignore-whitespace", "-p1", "--directory=out/gen", patch], cwd=HERE, capture_output=True, text=True)
            if r.returncode or open(dst, "rb").read() == open(os.path.join(C["decomp"], file), "rb").read(): raise Refused(f"{patch} does not fit {file}: {r.stderr}")
        return dst

    def compile(self, src, folder, flags=None, outside=False):
        x = C["xdk"]; b = os.path.join(x, "bin"); dst = os.path.join(HERE, "out", "obj"); os.makedirs(dst, exist_ok=True)
        obj = os.path.join(dst, os.path.basename(src) + ".obj"); env = dict(os.environ, INCLUDE=os.path.join(x, "include"), PATH=os.path.join(b, "vc71") + ";" + b + ";" + os.environ["PATH"])
        inc = [] if outside else [os.path.join(HERE, "src"), os.path.join(C["decomp"], "include")] + ([os.path.join(C["decomp"], folder)] if folder else [])
        first = re.match(r"/\* flags: (.*?) \*/", open(src, encoding="latin1").readline())
        r = subprocess.run([os.path.join(b, "vc71", "CL.Exe"), *FLAGS, *(flags or []), *(first.group(1).split() if first else []), "/we4013", *["/I" + os.path.normpath(i) for i in inc], "/Fo" + obj, src], env=env, capture_output=True, text=True)
        text = "\n".join(l for l in (r.stdout + r.stderr).splitlines() if ":" in l)
        if text: print(text)
        if r.returncode: raise Refused(f"{src} does not compile")
        return Obj(obj, os.path.basename(src))

CURVES = {"fsin", "fcos", "fpatan", "fptan", "f2xm1", "fyl2x"}
ROUND = b"\x8D\x64\x24\xFC\xD9\x1C\x24\xD9\x04\x24\x8D\x64\x24\x04"                # st(0) as a float and back
SHORT = b"\xD9\xE8\xDE\xC9"                                                           # st(0) times 1: as short as the arithmetic is set to
NOISE = b"\x8D\x64\x24\xF4\xDB\x3C\x24\xF6\x14\x24\xDB\x2C\x24\x8D\x64\x24\x0C"    # the last 8 of its 64 bits turned over

def steady(p, exact, noise=False):
    """the console calculates sines and the like to 64 bits, xemu to the 24 that the game sets for its arithmetic, and a product of two is then
    another one: rounded to those 24 bits, in the library to what is set there (its powers need more). noise: a copy for tests that is wrong in the last bits.
    rsqrtss gives a rough value on the console's processor and an exact one in xemu. Every one in the game becomes 1 / sqrtss, which is
    the same everywhere: a jump to a piece of code behind ours, which also holds the instructions that the jump covers"""
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32); ours = bytearray(p.image); base = NEW_VA; tail = bytearray(); one = up(NEW_VA + len(ours), 16); ours += b"\0" * (one - NEW_VA - len(ours)); tail += struct.pack("<f", 1.0) + b"\0" * 12
    library = {a for a, f in p.funcs.items() if f["kind"] == "library"}; curves = [0, 0]; skipped = []; places = [(a, int(f["size"] or 0), None) for a, f in sorted(p.funcs.items()) if int(f["size"] or 0) and a not in p.jumps and p.read(a, 1)] + [(a, n, 1) for a, n in p.code]; done, sites = set(), 0
    for start, size, mine in places:
        code = bytes(ours[start - base:start - base + size]) if mine else p.read(start, size)
        if not code: continue
        wanted = (CURVES if noise or exact else set()) | {"rsqrtss"}
        if not any(b in code for b in (b"\xF3\x0F\x52", b"\xD9\xFE", b"\xD9\xFF", b"\xD9\xF3", b"\xD9\xF2", b"\xD9\xF0", b"\xD9\xF1")): continue
        ins = [(i.address, i.size, i.bytes, i.mnemonic, i.op_str) for i in md.disasm(code, start)]; targets = {int(t, 16) for _, _, _, m, t in ins if (m[0] == "j" or m == "call") and t.startswith("0x")}
        targets |= {v for k in range(0, len(code) - 3) for v in struct.unpack_from("<I", code, k) if start <= v < start + size}      # tables of jumps
        k = 0
        while k < len(ins):
            if ins[k][3] not in wanted: k += 1; continue
            def fits(i, j): return sum(x[1] for x in ins[i:j]) >= 5 and not any(x[0] in targets for x in ins[i + 1:j]) and not any(x[3][0] == "j" or x[3] in ("call", "ret", "int3") for x in ins[i:j]) and all(x[0] not in done for x in ins[i:j])
            pick = next(((i, j) for n in range(1, 5) for i in range(k, k - n, -1) for j in [i + n] if 0 <= i and j <= len(ins) and fits(i, j)), None)
            if not pick and start in library: skipped.append(f"{ins[k][0]:#x} {ins[k][3]}"); k += 1; continue
            if not pick: raise Refused(f"no room for a jump at {ins[k][0]:#x}: " + "; ".join(f"{x[0]:#x} {x[3]} {x[4]}" for x in ins[max(0, k - 3):k + 4]))
            i, j = pick; here = one + len(tail); out = bytearray()
            for a, n, b, m, _ in ins[i:j]:
                done.add(a)
                if m in CURVES and m in wanted:
                    more = (NOISE if noise else b"") + (b"" if not exact else SHORT if start in library else ROUND); out += b + (b"\xD9\xC9" + more + b"\xD9\xC9" if m == "fptan" else more); curves[start in library] += 1; continue
                if m != "rsqrtss": out += b; continue
                assert b[:3] == b"\xF3\x0F\x52"; x = b[3] & 0x38; sites += 1
                out += b"\xF3\x0F\x51" + b[3:] + b"\x8D\x64\x24\xFC" + bytes([0xF3, 0x0F, 0x11, 4 | x, 0x24]) + bytes([0xF3, 0x0F, 0x10, 5 | x]) + struct.pack("<I", one) + bytes([0xF3, 0x0F, 0x5E, 4 | x, 0x24]) + b"\x8D\x64\x24\x04"
            a, n = ins[i][0], sum(x[1] for x in ins[i:j]); out += b"\xE9" + struct.pack("<i", a + n - (here + len(out) + 5)); tail += out; jump = b"\xE9" + struct.pack("<i", here - a - 5) + b"\x90" * (n - 5)
            if mine: ours[a - base:a - base + n] = jump
            else: p.edits[a] = jump
            k = j
    p.image = bytes(ours + tail); left = p.image.count(b"\xF3\x0F\x52")
    for a, size, mine in places:
        if not mine: b = bytearray(p.read(a, size)); [b.__setitem__(slice(e - a, e - a + len(v)), v) for e, v in p.edits.items() if a <= e < a + size]; left += b.count(b"\xF3\x0F\x52")
    print(f"steady: {sites} rsqrtss replaced, {left} left; {curves[0]} sines and the like in the game, {curves[1]} in the library; no room at " + (", ".join(skipped) or "none"))

CONSOLE_TITLE = 0x4541F066                                                  # not the game's own 0x45410066: a save folder of its own

def write_xbe(program, console=False):
    d = bytearray(open(C["xbe"], "rb").read())
    if hashlib.sha256(d).hexdigest() != XBE_SHA: raise Refused("default.xbe is not the supported one")
    u = lambda o: struct.unpack_from("<I", d, o)[0]; n, table = u(0x11C), u(0x120) - BASE
    heads = [list(struct.unpack_from("<9I20s", d, table + i * 56)) for i in range(n)]
    if max(h[1] + h[2] for h in heads) > NEW_VA: raise Refused("the image reaches into the new section")
    free = 0xD00; size = (n + 1) * 56; end = free + size + 16
    if any(d[free:end]): raise Refused("no room in the header")
    raw = up(len(d), 0x1000); image = program.image; d += b"\0" * (raw - len(d)) + image; d += b"\0" * (up(len(d), 0x1000) - len(d))
    name = free + size; d[name:name + len(SECTION) + 1] = SECTION + b"\0"; refs = name + 12
    heads.append([0x7, NEW_VA, len(image), raw, len(image), BASE + name, 0, BASE + refs, BASE + refs + 2, b""])
    for a, to in program.jump_to.items():
        h = next(h for h in heads if h[1] <= a < h[1] + h[4]); o = h[3] + a - h[1]
        d[o:o + 5] = b"\xE9" + struct.pack("<I", (to - a - 5) & 0xFFFFFFFF)
    for a, b in program.edits.items():
        h = next(h for h in heads if h[1] <= a < h[1] + h[4]); d[h[3] + a - h[1]:h[3] + a - h[1] + len(b)] = b
    for i, h in enumerate(heads):
        h[9] = hashlib.sha1(struct.pack("<I", h[4]) + d[h[3]:h[3] + h[4]]).digest(); struct.pack_into("<9I20s", d, free + i * 56, *h)
    if console:
        cert = u(0x118) - BASE; struct.pack_into("<I", d, cert + 8, CONSOLE_TITLE); d[cert + 0xC:cert + 0x5C] = "TimeSplitters DX".encode("utf-16le").ljust(80, b"\0")
        struct.pack_into("<I", d, cert + 0x9C, u(cert + 0x9C) | 0xC00001FF)     # may run from the hard disk
    struct.pack_into("<I", d, 0x11C, n + 1); struct.pack_into("<I", d, 0x120, BASE + free); struct.pack_into("<I", d, 0x10C, up(NEW_VA + len(image), 0x20) - BASE)
    return bytes(d)

def write_iso(xbe, disc):
    """the test disc is a copy; the executable goes behind its end, and the directory entry is pointed at it"""
    iso = os.path.join(HERE, "out", disc + ".iso"); end = os.path.getsize(C["iso"])
    if os.path.abspath(iso) == os.path.abspath(C["iso"]): raise Refused("the test disc would be your own image")
    if not os.path.exists(iso): shutil.copyfile(C["iso"], iso + ".tmp"); os.replace(iso + ".tmp", iso)
    with open(iso, "r+b") as f:
        f.seek(0x10000 + 20); root, size = struct.unpack("<II", f.read(8)); f.seek(root * SECTOR); t = f.read(size); o = t.lower().index(b"default.xbe") - 14
        f.seek(end); f.write(xbe); f.truncate(up(end + len(xbe), 0x8000)); f.seek(root * SECTOR + o + 4); f.write(struct.pack("<II", end // SECTOR, len(xbe)))
    return iso

def main():
    for a in sys.argv:
        if a.startswith("--as="): FLAGS.append('/DONLINE_BUILD="%d"' % int(a[5:]))
    args = [a for a in sys.argv[1:] if not a.startswith("--")]; builds = json.load(open(os.path.join(HERE, "builds.json")))
    for b in list(builds.values()):             # "like": another build, with flags for some of our files and with more of them
        if "like" in b: b.update({k: v + b.get("take", []) if k == "take" else v for k, v in builds[b["like"]].items() if k != "ours"}); b["ours"] = [{"file": f, "flags": b["flags"][f]} if type(f) is str and f in b["flags"] else f for f in builds[b["like"]]["ours"]] + b["more"]
    if len(args) != 1 or args[0] not in builds: sys.exit(__doc__ + "\nbuilds: " + ", ".join(builds))
    p = Program(builds[args[0]]); print(f"new section {len(p.image)} bytes; {p.count[0]} calls and {p.count[1]} addresses resolved")
    print(f"checked against the original: {p.audited[1]} references in {p.audited[0]} functions of the files used, all lead to the same place; {len(p.pinned)} variables pinned")
    symbols = {n: p.jump_to[a] for a, (o, s, n) in p.jumps.items()}
    for a, (o, s, n) in sorted(p.jumps.items()): print(f"  {n} {a:#x} -> {p.jump_to[a]:#x}  ({o.src})")
    for n, (o, s) in p.where.items():
        if o.secs[s["sec"] - 1]["va"]: symbols[n[1:]] = p.at((o, s)); print(f"  new {n[1:]} at {symbols[n[1:]]:#x}")
    if "--check-only" in sys.argv: return
    xbe = write_xbe(p, "--console" in sys.argv); out = os.path.join(HERE, "out", args[0]); os.makedirs(out, exist_ok=True); json.dump(symbols, open(os.path.join(out, "symbols.json"), "w"), indent=1)
    open(os.path.join(out, "default.xbe"), "wb").write(xbe); print(os.path.join(out, "default.xbe"), len(xbe), "bytes")
    for a in sys.argv:
        if a.startswith("--iso"): print(write_iso(xbe, a[6:] or "test"))
if __name__ == "__main__":
    try: main()
    except Refused as e: sys.exit("REFUSED:\n" + str(e))
