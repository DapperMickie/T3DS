// Check the actual assets shipped in the single-file gallery, offline.
// Run with node sim/check-demo.mjs after pack.py.
import { readFileSync } from 'node:fs';
import { gunzipSync } from 'node:zlib';
import { randomFillSync } from 'node:crypto';
import assert from 'node:assert/strict';

const page = readFileSync(new URL('./out/T3DS.html', import.meta.url), 'utf8');
const scenes = JSON.parse(readFileSync(new URL('./scenes.json', import.meta.url), 'utf8'));
const decode = value => gunzipSync(Buffer.from(value, 'base64'));
const [moduleBytes, font] = [...page.matchAll(/uncompress\("([A-Za-z0-9+/=]+)"\)/g)].map(m => decode(m[1]));
assert(moduleBytes.includes(readFileSync(new URL('../assets/ui.bin', import.meta.url))), 'Demo has a stale UI atlas');
assert.deepEqual(JSON.parse(page.match(/const scenes=(\{.*\}), explore=/)[1]), scenes, 'Repack the demo after changing scenes');
const compiled = new WebAssembly.Module(moduleBytes);
const encoder = new TextEncoder();
const decoder = new TextDecoder();
let app;
const wasi = {
  clock_time_get: (_, prec, p) => {
    new DataView(app.memory.buffer).setBigUint64(p, BigInt(Date.now()) * 1000000n, true);
    return 0;
  },
  random_get: (p, n) => { randomFillSync(new Uint8Array(app.memory.buffer, p, n)); return 0; },
  fd_prestat_get: () => 8,
  fd_close: () => 8,
  fd_seek: () => 8,
  fd_write: () => 8,
  fd_prestat_dir_name: () => 8,
  proc_exit: code => { throw Error('Simulator exited with code ' + code); }
};
function send(key, x = 0, y = 0) {
  const b = new Uint8Array(app.memory.buffer, app.keyBuffer(), 64);
  encoder.encodeInto(key, b.fill(0));
  app.dispatch(x, y, 16);
}
function tap(x, y) { send('hold', x, y); send('release'); }
function cstring(ptr) {
  const data = new Uint8Array(app.memory.buffer, ptr);
  return decoder.decode(data.subarray(0, data.indexOf(0)));
}
function frame(screen) {
  const data = new Uint16Array(app.memory.buffer, app.pixels(screen), (screen ? 320 : 400) * 240);
  assert(data.some(v => v !== data[0]), 'Empty display');
  return data.slice();
}
function differs(a, b) { return a.some((v, i) => v !== b[i]); }
function start(id) {
  app = new WebAssembly.Instance(compiled, { wasi_snapshot_preview1: wasi }).exports;
  app._initialize();
  new Uint8Array(app.memory.buffer, app.fontSheet(), font.length).set(font);
  app.boot();
  for (const step of scenes[id][1].split(' ').filter(Boolean)) {
    const t = /^tap(\d+),(\d+)$/.exec(step);
    if (t) { tap(+t[1], +t[2]); continue; }
    const [, key, count] = /^([a-z]+)(\d*)$/.exec(step);
    for (let i = 0; i < Number(count || 1); ++i) send(key);
  }
  assert(!app.promptTitle(), id + ' is blocked on the keyboard');
  return cstring(app.pageName());
}
for (const id of Object.keys(scenes)) {
  const name = start(id);
  assert(name.length, id);
  const a = frame(0), b = frame(1);
  if (id === 'pairing') {
    assert.equal(name, 'QR viewfinder');
    tap(201, 188);
    assert.equal(cstring(app.pageName()), 'Review pairing');
    assert(differs(a, frame(0)) && differs(b, frame(1)));
  }
  if (id === 'camera') {
    assert.equal(name, 'Camera');
    send('a'); assert.equal(cstring(app.pageName()), 'Review photo');
    send('b'); assert.equal(cstring(app.pageName()), 'Camera');
    tap(218, 183); assert.equal(cstring(app.pageName()), 'Review photo');
    send('a'); assert.notEqual(cstring(app.pageName()), 'Review photo');
  }
  if (id === 'previews') {
    assert.equal(name, 'Actions');
    send('a'); assert.equal(cstring(app.pageName()), 'Emulator previews');
    send('b'); send('up'); send('a'); assert.equal(cstring(app.pageName()), 'Browser previews');
  }
  if (id === 'emulators') assert.equal(name, 'Emulator previews');
  if (id === 'device') assert.equal(name, 'Device screen');
  if (id === 'touch') assert.equal(name, 'Control device');
  if (id === 'workspace') assert.equal(name, 'Workspace');
  if (id === 'hub') assert.equal(name, 'Thread activity');
  if (id === 'goal') assert.equal(name, 'Thread goal');
  if (id === 'handoff') assert.equal(name, 'Hand off thread');
  if (id === 'guest') assert.equal(name, 'Guest sharing');
  if (id === 'agent') assert.equal(name, 'Agent details');
  if (id === 'reader') assert.equal(name, 'T3 Code');
  if (id === 'app') assert.equal(name, 'Embedded app');
  if (id === 'image') assert.equal(name, 'ridge.png');
  if (id === 'keys' || id === 'zoom') {
    assert.equal(name, 'Terminal keys');
    send('select'); assert(differs(a, frame(0)));
    send('b'); assert.equal(cstring(app.pageName()), 'Terminal output');
  }
  if (id === 'snooze') assert.equal(name, 'Snooze until');
  if (id === 'arrange') assert.equal(name, 'Arrange thread');
  if (id === 'live' || id === 'stream') {
    assert(app.streaming());
    for (let i = 0; i < 10; ++i) app.nextChunk();
    assert(differs(a, frame(0)));
    if (id === 'live') {
      assert(differs(b, frame(1)));
      const tool = frame(0);
      for (let i = 0; i < 15; ++i) app.nextChunk();
      const writing = frame(0);
      assert(differs(tool, writing));
      for (let i = 0; i < 4; ++i) app.nextChunk();
      assert(differs(writing, frame(0)));
    }
    for (let i = 0; i < 70 && app.streaming(); ++i) app.nextChunk();
    assert(!app.streaming() && differs(a, frame(0)));
  }
  if (id === 'browser') {
    tap(32, 130);
    assert(differs(a, frame(0)) && differs(b, frame(1)));
    send('x'); assert(app.promptTitle()); send('cancel');
    send('b'); assert.notEqual(cstring(app.pageName()), name);
  }
  console.log(id, name);
}
console.log('PASS', Object.keys(scenes).length, 'offline scenes, both displays, updates and touch input');
