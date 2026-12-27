"""pc.py: makes the xemu machines for the tests, without copies of the hard disk. Run it again when the hard disk image has changed.
usage: pc.py [XEMU_FOLDER]     D:/xemu if nothing is given; xemu.exe and hdd.img are there, the BIOS paths come from xemu's own settings
private/xemu, xemu2, xemu3 each get an hdd.qcow2 that holds only what that machine writes; everything else is read from hdd.img, which stays
as it is. play_exact.toml is for playing yourself and uses hdd.img directly, so that your saves are kept."""
import os, re, shutil, struct, sys
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); X = (sys.argv[1] if len(sys.argv) > 1 else "D:/xemu").replace("\\", "/")
own = open(os.path.join(os.environ["APPDATA"], "xemu", "xemu", "xemu.toml"), encoding="utf8").read()
value = lambda k: re.search(rf"^{k} = '(.*)'", own, re.M)[1]
hdd = X + "/hdd.img"; size = os.path.getsize(hdd)

def overlay(path):
    """an empty qcow2 on top of the image: header, table of counters, counters, table of contents, 64 KB each"""
    c = 65536; entries = -(-size // (c * c // 8)); name = hdd.encode()
    ext = struct.pack(">II8s", 0xE2792ACA, 3, b"raw") + bytes(8); at = 72 + len(ext)
    h = struct.pack(">4sIQIIQIIQQIIQ", b"QFI\xfb", 2, at, len(name), 16, size, 0, entries, 3 * c, c, 1, 0, 0) + ext + name
    with open(path, "wb") as f:
        for part in (h, struct.pack(">Q", 2 * c), struct.pack(">4H", 1, 1, 1, 1), b""): f.write(part.ljust(c, b"\0"))

def settings(path, folder, disk, pad, exact, forward):
    t = f"""[general]
show_welcome = false

[general.updates]
check = false

{pad}
[net]
enable = true
backend = 'nat'
"""
    if forward: t += "\n[net.nat]\nforward_ports = [\n    { host = 7475, guest = 7475, protocol = 'udp' }\n    ]\n"
    if exact: t += "\n[perf]\nhard_fpu = false\n"
    t += f"\n[sys.files]\nbootrom_path = '{value('bootrom_path')}'\nflashrom_path = '{value('flashrom_path')}'\neeprom_path = '{folder}/eeprom.bin'\nhdd_path = '{disk}'\n"
    open(path, "w", encoding="utf8", newline="\n").write(t)

keys = "[input.bindings]\nport1_driver = 'usb-xbox-gamepad'\nport1 = 'keyboard'\n"
mine = own[own.index("[input]"):own.index("[display")] if "[input]" in own and "[display" in own else keys
for n in ("", "2", "3"):
    d = os.path.realpath(os.path.join(HERE, "private", "xemu" + n)).replace("\\", "/"); os.makedirs(d, exist_ok=True)
    shutil.copyfile(value("eeprom_path"), d + "/eeprom.bin"); overlay(d + "/hdd.qcow2")
    for name, exact, forward in (("xemu", 0, 0), ("exact", 1, 0), ("exact_direct", 1, 1)): settings(f"{d}/{name}.toml", d, d + "/hdd.qcow2", keys, exact, forward)
    if not n: settings(d + "/play_exact.toml", d, hdd, mine, 1, 1)
    print(d, os.path.getsize(d + "/hdd.qcow2") >> 10, "KB")
