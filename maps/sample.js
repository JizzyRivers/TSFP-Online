'use strict';
/* Makes map files for the tests. All numbers and texts are our own; nothing comes from the game's disc. */
const STEP = { 1: 56, 7: 136, 34: 72 };                                   // bytes of the tile shapes used here
const chunk = (tag, data) => { const h = Buffer.alloc(8); h.writeUInt32LE(tag, 0); h.writeInt32LE(data.length, 4); return Buffer.concat([h, data]); };
const put = (size, fields) => {
  const b = Buffer.alloc(size);
  for (const [at, kind, v] of fields) kind === 's' ? b.write(v, at, 'latin1') : b['write' + { b: 'Int8', w: 'Int16LE', i: 'Int32LE', f: 'FloatLE' }[kind]](v, at);
  return b;
};

function item(type, fields = []) { return put(28, [[0x0E, 'w', type], [0x12, 'w', -1], [0x14, 'b', 1], [0x18, 'i', 1001], ...fields]); }
function tile(type, x, y, z, rot, items = []) {
  return Buffer.concat([put(STEP[type], [[0, 'i', type], [4, 'b', x], [5, 'b', y], [6, 'b', z], [7, 'b', rot], [0x1E, 'w', items.length], [0x24, 'w', STEP[type]]]), ...items]);
}

/* small: a header, four tiles and a place to start. full: every kind of chunk */
function sample(full = true) {
  const tiles = [
    tile(1, 0, 0, 0, 0, [item(0)]), tile(1, 39, 39, 3, 1), tile(34, 38, 10, -2, 3),
    tile(7, 5, 5, 0, 2, full ? [item(53, [[0, 'f', 0.5], [4, 'f', 0.25], [8, 'w', 42], [0x12, 'w', 0], [0x18, 'i', 9001]]), item(17, [[4, 'i', 20]]), item(5, [[0, 'i', 1]])] : [item(17)]),
  ];
  const body = [];
  if (full) {
    const texts = Buffer.alloc(4 * 64);
    ['checkpoint', 'you got there', 'well done', 'message'].forEach((t, i) => texts.write(t, i * 64));
    const group = (kind, index, count, more = []) => chunk(0xC7766F, put(144, [[0, 's', 'group ' + kind], [0x74, 'w', index], [0x76, 'b', count], [0x80, 'i', kind], [0x84, 'i', -1], ...more]));
    const action = (kind, type, verb, more = []) => chunk(0xC7766D, put(192, [[0, 'i', kind], [4, 'i', type], [8, 'i', verb], [0x0C, 'w', -1], [0x0E, 'w', -1], [0x20, 's', 'action'], [0xA4, 'i', -1], [0xAC, 'i', -1], ...more]));
    body.push(chunk(0xC77673, texts), chunk(0xC77674, Buffer.alloc(32)), chunk(0xC77675, Buffer.alloc(16)), chunk(0xC77669, Buffer.concat(tiles)),
      chunk(0xC7766B, put(32, [[0, 'b', 1], [2, 'b', 1], [3, 'b', 2], [8, 'w', -1], [12, 'i', 1]])),
      chunk(0xC7766C, put(80, [[0, 's', 'guard'], [0x24, 'w', 3], [0x26, 'w', -1], [0x2A, 'w', -1], [0x2C, 'w', 2], [0x44, 'w', 1001], [0x46, 'b', 0], [0x48, 'w', 1002], [0x4A, 'b', 3]])),
      action(0, 0, 0, [[0xA4, 'i', 0]]), action(1, 2, 11, [[0x0E, 'w', 0]]), action(2, 7, 12, [[0x0C, 'w', 1]]),
      chunk(0xC7766E, put(544, [[0x50, 'i', 1], [0x54, 'i', 1], [0x88, 'i', 1], [0x8C, 'i', 2]])),
      group(0, -1, 0), group(7, 0, 1), group(14, 64, 3), group(10, 0, 1, [[0x24, 'i', 4], [0x70, 'i', 1]]), group(3, 0, 1, [[0x20, 'i', 2], [0x24, 'i', 0], [0x2C, 'i', 3]]), group(15, -1, 0, [[0x7C, 'i', 1]]));
  } else body.push(chunk(0xC77669, Buffer.concat(tiles)));
  const header = put(988, [[4, 'i', tiles.length], [0x0A, 'w', 3], [0x0E, 'w', -1], [0x10, 'w', -1], [0x14, 'w', 11], [0x16, 'b', 10], [0x40, 'w', 9], [0x42, 'b', 6],
    [0x62, 's', full ? 'Test map' : 'Small'], [0x82, 's', 'made by maps/sample.js'], [0x244, 'i', full ? 0x7FFF : 0x7FFE]]);
  const start = Buffer.alloc(8); start.writeUInt32LE(0xC77667, 0); start.writeInt32LE(301, 4);
  const map = Buffer.concat([start, chunk(0xC77668, header), chunk(0xC77672, Buffer.alloc(256, 0x40)), ...body, chunk(0xC77670, Buffer.alloc(8)), chunk(0xC77671, Buffer.alloc(16)), Buffer.alloc(8)]);
  map.writeUInt32LE(0xC7766A, map.length - 8); map.writeInt32LE(map.length - 8, map.length - 4);
  map.writeInt32LE(map.length, 16 + 0x248);
  return map;
}

/* where the data of the n-th chunk of a kind starts */
function find(map, tag, n = 0) {
  for (let at = 8; at < map.length; at += 8 + map.readInt32LE(at + 4)) if (map.readUInt32LE(at) === tag && n-- === 0) return at + 8;
  throw new Error('no such chunk');
}
module.exports = { sample, find };
