"""extract.py FOLDER: the files of your disc image, for the hard disk of a console; the image is only read. Prints the number of files and bytes"""
import json, os, struct, sys
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); f = open(json.load(open(os.path.join(HERE, "config.json")))["iso"], "rb"); n = [0, 0]
def folder(sector, size, out):
    os.makedirs(out, exist_ok=True); f.seek(sector * 2048); t = f.read(size); todo = [0]; seen = set()
    while todo:
        o = todo.pop()
        if o in seen or o + 14 > len(t): continue
        seen.add(o); l, r, s, z, a, k = struct.unpack_from("<HHIIBB", t, o)
        if l == 0xFFFF: continue
        todo += [x * 4 for x in (l, r) if x]; name = t[o + 14:o + 14 + k].decode("latin1")
        if not name or name in (".", "..") or "/" in name or "\\" in name: raise SystemExit(f"odd name {name!r}")
        p = os.path.join(out, name)
        if a & 0x10:
            if z: folder(s, z, p)
            else: os.makedirs(p, exist_ok=True)
            continue
        n[0] += 1; n[1] += z
        if os.path.exists(p) and os.path.getsize(p) == z: continue
        f.seek(s * 2048)
        with open(p, "wb") as g:
            while z: b = f.read(min(z, 1 << 22)); g.write(b); z -= len(b)
f.seek(0x10000); h = f.read(28); assert h[:20] == b"MICROSOFT*XBOX*MEDIA"; folder(*struct.unpack("<II", h[20:28]), sys.argv[1]); print(n[0], "files,", n[1], "bytes")
