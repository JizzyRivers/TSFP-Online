"""what do online_net.c and the netplay library need, with xnet.lib linked in, and what of it has the game? """
import os, struct, sys, tempfile
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); sys.path.insert(0, HERE); import build as B
def archive(p):
    d = open(p, "rb").read(); o = 8; longn = b""; out = []
    while o < len(d):
        n, size = d[o:o + 16].decode().rstrip(), int(d[o + 48:o + 58]); b = d[o + 60:o + 60 + size]; o += 60 + size + (size & 1)
        if n == "//": longn = b
        elif n != "/": out.append((longn[int(n[1:]):].split(b"\0")[0].decode() if n[0] == "/" else n.rstrip("/"), b))
    return out
def objs(p):
    r = []
    for n, b in archive(p):
        if b[:4] == b"\0\0\xff\xff": r.append((n, None, b)); continue
        t = os.path.join(HERE, "out", "obj", "member.obj"); open(t, "wb").write(b)
        try: r.append((n, B.Obj(t, n), b))
        except Exception as e: r.append((n, None, b)); print("odd member", n, e)
    return r
if __name__ == "__main__":
    lib = os.path.join(B.C["xdk"], "lib"); names, funcs = B.original_names()
    krnl = {}
    for n, o, b in objs(os.path.join(lib, "xboxkrnl.lib")):
        if o is None and b[:4] == b"\0\0\xff\xff": ordinal, ty = struct.unpack_from("<HH", b, 16); krnl[b[20:].split(b"\0")[0].decode()] = ordinal
    print("kernel names", len(krnl))
    libs = {l: objs(os.path.join(lib, l)) for l in ("xnet.lib",)}
    defs = {s["name"]: (l, n, o) for l, m in libs.items() for n, o, _ in m if o for s in o.syms.values() if s["cls"] == 2 and (s["sec"] > 0 or s["value"] > 0)}
    todo = [("ours", "online_net.c", B.Obj("out/obj/online_net.c.obj", "online_net.c")), ("ours", "online_netplay.cpp", B.Obj("out/obj/online_netplay.cpp.obj", "np"))]; seen = set(); ext = {}
    while todo:
        l, n, o = todo.pop()
        if id(o) in seen: continue
        seen.add(id(o)); print(l, n, "code", sum(s["size"] for s in o.secs if s["ch"] & 0x20), "data", sum(s["size"] for s in o.secs if s["ch"] & 0xC0 and not s["ch"] & 0x2000000), sorted({s["name"] for s in o.secs if not s["name"].startswith((".text", ".debug"))}), "relocs", sorted({r[2] for s in o.secs if not s["ch"] & 0x2000000 for r in s["rels"]}))
        for s in o.syms.values():
            if s["cls"] in (2, 105) and s["sec"] == 0 and s["value"] == 0:
                if s["name"] in defs: todo.append(defs[s["name"]])
                else: ext.setdefault(s["name"], n)
    have, kern, miss = [], [], []
    prog = B.Program.__new__(B.Program); xbe = B.open_xbe() if hasattr(B, "open_xbe") else None
    for e, who in sorted(ext.items()):
        bare = e[1:] if e[0] == "_" else e; imp = e.replace("__imp__", "_")
        if imp in krnl or bare in krnl or imp.lstrip("_") in krnl: kern.append((e, krnl.get(imp) or krnl.get(bare) or krnl.get(imp.lstrip("_"))))
        elif bare in names or bare.lstrip("_") in names or bare.split("@")[0] in names or e in names: have.append(e)
        else: miss.append((e, who))
    print("GAME HAS", len(have), have); print("KERNEL", len(kern), kern); print("MISSING", len(miss), miss)
