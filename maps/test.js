'use strict';
/* node maps/test.js [CHECKER]   CHECKER: maps/check.c built for the PC (see there); then both versions must agree on every file. */
const fs = require('fs'), os = require('os'), path = require('path'), { spawnSync } = require('child_process');
const { validate } = require('./validate'), { sample } = require('./sample'), bad = require('./bad');
let failed = 0;
const say = (good, text) => { if (!good) { failed++; console.log('FAILED', text); } };
const files = [], names = [];
const add = (name, map) => { files.push(Buffer.from(map)); names.push(name); };

for (const full of [true, false]) { const r = validate(sample(full)); say(r.ok, `sample ${full}: ${r.reason}`); add('sample', sample(full)); const w = Buffer.concat([sample(full), Buffer.alloc(0x8000 - sample(full).length)]); say(validate(w).ok, 'whole file ' + full); add('whole', w); }
for (const [name, reason, map] of bad) { const r = validate(map); say(!r.ok && r.reason === reason, `${name}: ${r.ok ? 'accepted' : r.reason}, expected ${reason}`); add(name, map); }

{ const m = sample(); m.write('a\nb\nc\x85\xe9', 16 + 0x62, 'latin1'); m[16 + 0x62 + 7] = 0; const r = validate(m); say(r.ok && r.name === 'a b c \xe9', 'control characters: ' + JSON.stringify(r.name)); }

{ const m = sample(), t = m.indexOf(Buffer.from([0x69, 0x76, 0xC7, 0])) + 8; m.writeFloatLE(1.01, t + 0x14); m.writeFloatLE(-0.01, t + 0x18); say(validate(m).ok, 'sliders'); add('sliders', m); }

// real maps, when somebody has some of their own: private/maps/*.raw is never committed
const own = path.join(__dirname, '..', 'private', 'maps'), bases = [sample(true), sample(false)];
if (fs.existsSync(own)) for (const f of fs.readdirSync(own).filter(f => f.endsWith('.raw'))) {
  const b = fs.readFileSync(path.join(own, f)), map = b.subarray(0, b.readInt32LE(16 + 0x248)), r = validate(map);
  say(r.ok, `${f}: ${r.reason}`); add(f, map); if (map.length < 9000) bases.push(map);
}

// damaged files: always the same ones, so that a failure can be repeated
let seed = 20261227; const rnd = n => { seed = (Math.imul(seed, 1103515245) + 12345) >>> 0; return (seed >>> 8) % n; };
const odd = [0, 1, -1, 2, 3, 7, 8, 9, 10, 15, 16, 32, 45, 50, 64, 80, 100, 127, 128, 200, 255, 256, 500, 1024, 32767, -32768, 65535, 0x7FFFFFFF, -0x80000000];
const whole = files.length;
for (let i = 0; i < 6000; i++) {
  const m = Buffer.from(bases[rnd(bases.length)]);
  for (let k = 1 + rnd(3); k; k--) {
    const v = odd[rnd(odd.length)], size = [1, 2, 4][rnd(3)], at = Math.min(rnd(8) ? 1012 + rnd(m.length - 1012) : rnd(1004), m.length - size);
    size === 1 ? m.writeUInt8(v & 255, at) : size === 2 ? m.writeInt16LE((v << 16) >> 16, at & ~1) : m.writeInt32LE(v | 0, Math.min(at & ~3, m.length - 4));
  }
  add(`damaged ${i}`, !rnd(20) ? m.subarray(0, rnd(m.length)) : rnd(20) ? m : Buffer.concat([m, Buffer.alloc(0x8000 - m.length)]));
}
const js = files.map(f => validate(f)), good = js.slice(whole).filter(r => r.ok).length;
say(js.every(r => r.reason !== 'unreadable'), 'a file was unreadable: a read outside it: ' + names[js.findIndex(r => r.reason === 'unreadable')]);
console.log(`${bad.length} bad files, ${whole - bad.length} good ones, ${files.length - whole} damaged ones (${good} still fine)`);

if (process.argv[2]) {
  const tmp = path.join(fs.mkdtempSync(path.join(os.tmpdir(), 'maps-')), 'all.bin');
  fs.writeFileSync(tmp, Buffer.concat(files.flatMap(f => { const n = Buffer.alloc(4); n.writeInt32LE(f.length); return [n, f]; })));
  const r = spawnSync(process.argv[2], [tmp], { encoding: 'utf8', maxBuffer: 1 << 26 }), lines = r.stdout.trim().split(/\r?\n/);
  fs.rmSync(path.dirname(tmp), { recursive: true });
  say(r.status === 0 && lines.length === files.length, `the C version stopped: ${r.status} ${r.stderr.slice(0, 2000)}`);
  let other = 0;
  js.forEach((j, i) => { const c = lines[i], want = j.ok ? 'ok' : j.reason; if (c !== want) { if ((c === 'ok') !== j.ok) say(false, `${names[i]}: JS ${want}, C ${c}`); else other++; } });
  console.log(`C version: ${lines.length} files, same verdicts${failed ? ' NOT' : ''}; ${other} refused for another reason`);
}
console.log(failed ? `${failed} FAILED` : 'all passed'); process.exit(failed ? 1 : 0);
