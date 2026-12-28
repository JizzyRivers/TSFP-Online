'use strict';
/* A stand-in for the map store, for tests on this PC: the same API as docs/TSFP-MAPS.md of the store, everything in memory, only for this computer.
   usage: node maps/server.js [PORT] [FOLDER WITH .raw MAPS] [START OF THEIR NAMES]
   It also goes wrong on purpose: the maps called "Test: ..." answer in ways that the game must survive. GET /log shows what was asked. */
const http = require('http'), fs = require('fs'), path = require('path'), crypto = require('crypto');
const { validate } = require('./validate');
const port = +process.argv[2] || 7480, folder = process.argv[3], BASE = '/api/tsfp/v1/maps', LETTERS = '23456789ABCDEFGHJKLMNPQRSTUVWXYZ';
const maps = [], log = [], failures = { upload: 0, vote: 0 };
const sum = b => crypto.createHash('sha256').update(b).digest('hex');
const code = b => { const h = crypto.createHash('sha256').update(b).digest(); return [...h.subarray(0, 6)].map(x => LETTERS[x % 32]).join(''); };
const whole = b => Buffer.concat([b.subarray(0, b.readInt32LE(16 + 0x248)), Buffer.alloc(0x8000)]).subarray(0, 0x8000);

function put(data, author, more = {}) {
  const v = validate(data);
  if (!v.ok) return v;
  const map = { code: code(data), name: v.name, text: v.text, author, data, up: new Map(), down: 0, downloads: 0, state: 'listed', at: maps.length, story: v.story ? 1 : 0, modes: v.modes, tileset: v.tileSet, owner: '', ...more };
  maps.push(map);
  return map;
}
if (folder) for (const f of fs.readdirSync(folder).filter(f => f.endsWith('.raw') && f.startsWith(process.argv[4] || '')).sort()) { const m = put(whole(fs.readFileSync(path.join(folder, f))), 'Jos\u00e9 \u4e2d'); if (!m.code) console.log(f, m.reason); }
/* the one console that is linked here: the key of LINKING.md in xboxgames-online */
const LINKED = { PFNY: { secret: '766L9Q2GVDZGJXHJ', user: 'JizzyRivers' } };
const signed = (id, data) => crypto.createHash('blake2b512').update(`tsfp upload\n${LINKED[id].secret}\n${sum(data)}`).digest('hex').slice(0, 64);
const good = maps[0] && maps[0].data;
if (good) for (const trouble of ['cut off', 'too long', 'bad map', 'silent', 'busy once', 'busy', 'not http'])
  maps.push({ ...maps[0], code: code(Buffer.from(trouble)), name: 'Test: ' + trouble, text: 'A long text about this map. '.repeat(8).slice(0, 224), trouble, up: new Map(), tries: 0 });

const votes = (m, v) => [...m.up.values()].filter(x => x === v).length;
const line = m => [m.code, m.name, m.author, 32768, sum(m.data), votes(m, 1), votes(m, -1), m.downloads, 1790000000, 0, m.story, m.modes, m.tileset];
http.createServer((q, a) => {
  const parts = [];
  q.on('data', d => parts.push(d)).on('end', () => {
    const body = Buffer.concat(parts), url = new URL(q.url, 'http://x'), say = (status, text, head = {}) => { a.writeHead(status, { 'Content-Type': 'text/plain; charset=utf-8', 'Content-Length': Buffer.byteLength(text), Connection: 'close', ...head }); a.end(text); };
    const no = (status, word, text) => say(status, `error\t${word}\t${text}\n`);
    if (url.pathname === '/log') return say(200, log.join('\n') + '\n');
    log.push(`${q.method} ${q.url} ${body.length} ${JSON.stringify(q.headers)}`);
    if (url.pathname === BASE && q.method === 'GET') {
      const word = (url.searchParams.get('q') || '').toLowerCase(), sort = url.searchParams.get('sort'), page = +url.searchParams.get('page') || 1;
      let list = maps.filter(m => m.state === 'listed' && (m.name + m.author + m.text).toLowerCase().includes(word));
      list = sort === 'name' ? list.sort((x, y) => x.name < y.name ? -1 : 1) : sort === 'top' ? list.sort((x, y) => votes(y, 1) - votes(x, 1)) : list.reverse();
      return say(200, '# code\tname\tauthor\n' + list.slice(page * 20 - 20, page * 20).map(m => line(m).join('\t') + '\n').join(''), { 'X-Total': list.length });
    }
    if (url.pathname === BASE && q.method === 'POST') {
      if (failures.upload++ === 0) return a.writeHead(503).end();           // the first one always: the game has to try again
      if (body.length !== 32768) return no(400, 'size', 'The file has the wrong size');
      const id = q.headers['x-tsfp-key'];
      if (id !== undefined && (!LINKED[id] || q.headers['x-tsfp-sign'] !== signed(id, body))) return no(401, 'account', 'This console is not linked');
      if (id) log.push('signed by ' + LINKED[id].user);
      const old = maps.find(m => m.data.equals(body) && !m.trouble);
      if (old) return say(200, `${old.code}\t${old.state}\n`);
      const m = put(body, decodeURIComponent(escape(q.headers['x-tsfp-author'] || '')), { state: 'pending', owner: q.headers['x-tsfp-owner'] });
      return m.code ? say(201, `${m.code}\tpending\n`) : no(422, 'invalid', m.reason);
    }
    const [, id, what = ''] = url.pathname.match(/^\/api\/tsfp\/v1\/maps\/([^/]+)(?:\/(\w+))?$/) || [], m = maps.find(m => m.code === id);
    if (!m) return no(404, 'code', 'There is no such map');
    if (what === 'info') return say(200, [...line(m), m.text.replace(/\s/g, ' ')].join('\t') + '\n');
    if (what === 'vote') { m.up.set(q.headers['x-tsfp-voter'], +body.toString()); return say(200, `${votes(m, 1)}\t${votes(m, -1)}\n`); }
    if (what === 'report') return no(429, 'slow', 'Too many');
    if (what === 'delete') { if (!m.owner || m.owner !== q.headers['x-tsfp-owner']) return no(403, 'key', 'This is not your map'); maps.splice(maps.indexOf(m), 1); return say(200, 'ok\n'); }
    const send = (data, length = data.length) => { a.writeHead(200, { 'Content-Type': 'application/octet-stream', 'Content-Length': length, Connection: 'close' }); a.write(data); };
    switch (m.trouble) {
      case 'cut off': send(m.data.subarray(0, 20000), 32768); return setTimeout(() => a.destroy(), 200);
      case 'too long': return send(Buffer.concat([m.data, m.data]));
      case 'bad map': { const bad = Buffer.from(m.data); bad.writeInt32LE(100000, 16 + 4); send(bad); return a.end(); }
      case 'silent': return;
      case 'busy once': if (m.tries++ === 0) return a.writeHead(502).end(); break;
      case 'busy': return a.writeHead(502).end();
      case 'not http': return q.socket.end('\0\xff nonsense '.repeat(1000));
    }
    m.downloads++;
    send(m.data); a.end();
  });
}).listen(port, '127.0.0.1', () => console.log(`${maps.length} maps on port ${port}\n` + maps.map(m => m.code + ' ' + m.name).join('\n')));
