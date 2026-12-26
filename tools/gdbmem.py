"""reads guest memory from a running xemu started with -Gdb: gdbmem.py PORT ADDRESS LENGTH [ADDRESS LENGTH ...]  (hex); the game goes on afterwards"""
import socket, sys
class Gdb:
    def __init__(self, port):
        self.s = socket.create_connection(("127.0.0.1", port), 10); self.s.settimeout(10); self.b = b""; self.s.sendall(b"+")
        self.cmd(b"?")
    def reply(self):
        while True:
            while b"#" not in self.b or len(self.b) < self.b.index(b"#") + 3: self.b += self.s.recv(65536)
            i = self.b.index(b"$"); k = self.b.index(b"#", i); r = self.b[i + 1:k]; self.b = self.b[k + 3:]; self.s.sendall(b"+"); return r
    def cmd(self, c):
        self.s.sendall(b"$" + c + b"#%02x" % (sum(c) & 255)); return self.reply()
    def read(self, a, n):
        r = self.cmd(b"m%x,%x" % (a, n)); return None if r.startswith(b"E") else bytes.fromhex(r.decode())
    def close(self): self.cmd_noreply(b"D"); self.s.close()
    def cmd_noreply(self, c): self.s.sendall(b"$" + c + b"#%02x" % (sum(c) & 255))
if __name__ == "__main__":
    g = Gdb(int(sys.argv[1])); v = sys.argv[2:]
    for a, n in zip(v[::2], v[1::2]):
        r = g.read(int(a, 16), int(n, 16)); print(a, r.hex(" ", 4) if r else "not readable")
    g.close()
