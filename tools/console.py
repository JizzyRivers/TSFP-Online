"""console.py HOST [--data] [--xbe BUILD]: puts the game on the hard disk of your console over FTP, into its own folder F:\\Homebrew\\TSFP-Online.
--data: the files of the game (private/console, made by extract.py), those that are missing or have another size; --xbe: out/BUILD/default.xbe
Never writes anywhere else, never deletes. Login of the console: XBOX_FTP=user:password, or xbox:xbox"""
import ftplib, os, sys, time
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); ROOT = "/F/Homebrew/TSFP-Online"; SKIP = {"default.xbe", "dashupdate.xbe"}
sizes = {}
def connect():
    global f
    f = ftplib.FTP(sys.argv[1], timeout=30, encoding="latin1"); f.login(*os.environ.get("XBOX_FTP", "xbox:xbox").split(":"))
connect()
def sizesIn(d):
    if d not in sizes:
        out = []; f.cwd("/"); 
        try: f.cwd(d); f.retrlines("LIST", out.append)
        except ftplib.error_perm: f.cwd("/"); f.cwd(d.rsplit("/", 1)[0]); f.mkd(d.rsplit("/", 1)[1])
        sizes[d] = {w[8]: int(w[4]) for w in (l.split(None, 8) for l in out) if len(w) == 9}
    return sizes[d]
def put(src, d, name):
    for k in range(4):                          # the console stops answering now and then: a new connection, and the file once more
        try:
            f.cwd("/"); f.cwd(d)
            with open(src, "rb") as g: f.storbinary("STOR " + name, g, 1 << 18)
            return
        except (OSError, EOFError, ftplib.error_temp) as e:
            print("again:", name, repr(e), flush=True); f.close(); time.sleep(3); connect()
    sys.exit(f"{name} cannot be written")
def there(d, name): sizes.pop(d, None); return sizesIn(d).get(name)
sizesIn(ROOT); t0 = time.time(); sent = 0
if "--data" in sys.argv:
    top = os.path.join(HERE, "private", "console"); bad = []; dirs = []
    for dp, ds, fs in os.walk(top):
        rel = os.path.relpath(dp, top).replace(os.sep, "/"); d = ROOT if rel == "." else ROOT + "/" + rel; have = sizesIn(d); dirs.append((d, dp, fs))
        for n in fs:
            z = os.path.getsize(os.path.join(dp, n))
            if n in SKIP or have.get(n) == z: continue
            put(os.path.join(dp, n), d, n); sent += z; print(f"{time.time() - t0:.0f} s, {sent / 1e6:.0f} MB  {d}/{n}", flush=True)
    sizes.clear()
    for d, dp, fs in dirs: bad += [d + "/" + n for n in fs if n not in SKIP and sizesIn(d).get(n) != os.path.getsize(os.path.join(dp, n))]
    print("all files are there with the right size" if not bad else f"WRONG SIZE: {bad}")
if "--xbe" in sys.argv:
    src = os.path.join(HERE, "out", sys.argv[sys.argv.index("--xbe") + 1], "default.xbe"); put(src, ROOT, "default.xbe")
    print("default.xbe", there(ROOT, "default.xbe"), "of", os.path.getsize(src), "bytes")
