import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createServer } from '../src/server.js';

function listen(srv) {
  return new Promise((res) => srv.listen(0, '127.0.0.1', () => res(srv.address().port)));
}

test('GET /data.json devuelve el JSON actual', async () => {
  const srv = createServer({ getData: () => ({ ok: 1 }) });
  const port = await listen(srv);
  const r = await fetch(`http://127.0.0.1:${port}/data.json`);
  assert.equal(r.status, 200);
  assert.equal(r.headers.get('access-control-allow-origin'), '*');
  assert.deepEqual(await r.json(), { ok: 1 });
  srv.close();
});

test('token incorrecto → 401', async () => {
  const srv = createServer({ getData: () => ({ ok: 1 }), token: 'secret' });
  const port = await listen(srv);
  const bad = await fetch(`http://127.0.0.1:${port}/data.json`);
  assert.equal(bad.status, 401);
  const good = await fetch(`http://127.0.0.1:${port}/data.json?k=secret`);
  assert.equal(good.status, 200);
  srv.close();
});

test('sin datos aún → 503', async () => {
  const srv = createServer({ getData: () => null });
  const port = await listen(srv);
  const r = await fetch(`http://127.0.0.1:${port}/data.json`);
  assert.equal(r.status, 503);
  srv.close();
});

test('OPTIONS /data.json → 204 con CORS preflight', async () => {
  const srv = createServer({ getData: () => ({ ok: 1 }) });
  const port = await listen(srv);
  const r = await fetch(`http://127.0.0.1:${port}/data.json`, { method: 'OPTIONS' });
  assert.equal(r.status, 204);
  assert.equal(r.headers.get('access-control-allow-origin'), '*');
  assert.equal(r.headers.get('access-control-allow-methods'), 'GET, OPTIONS');
  srv.close();
});

test('método no-GET → 405', async () => {
  const srv = createServer({ getData: () => ({ ok: 1 }) });
  const port = await listen(srv);
  const r = await fetch(`http://127.0.0.1:${port}/data.json`, { method: 'POST' });
  assert.equal(r.status, 405);
  srv.close();
});

test('POST /hook (loopback) → 204 e invoca onHook', async () => {
  let got = null;
  const srv = createServer({ getData: () => ({ ok: 1 }), onHook: (sid, state) => { got = { sid, state }; } });
  const port = await listen(srv);
  const r = await fetch(`http://127.0.0.1:${port}/hook`, {
    method: 'POST', headers: { 'content-type': 'application/json' },
    body: JSON.stringify({ session_id: 's1', state: 'thinking' }),
  });
  assert.equal(r.status, 204);
  assert.deepEqual(got, { sid: 's1', state: 'thinking' });
  srv.close();
});

test('POST /hook con JSON inválido → 400', async () => {
  const srv = createServer({ getData: () => ({ ok: 1 }) });
  const port = await listen(srv);
  const r = await fetch(`http://127.0.0.1:${port}/hook`, { method: 'POST', body: 'no-json' });
  assert.equal(r.status, 400);
  srv.close();
});

test('GET /hook (no-POST) → 405', async () => {
  const srv = createServer({ getData: () => ({ ok: 1 }) });
  const port = await listen(srv);
  const r = await fetch(`http://127.0.0.1:${port}/hook`);
  assert.equal(r.status, 405);
  srv.close();
});

test('GET /data.json invoca onClient con la IP', async () => {
  let seen = null;
  const srv = createServer({ getData: () => ({ ok: 1 }), onClient: (addr) => { seen = addr; } });
  const port = await listen(srv);
  await fetch(`http://127.0.0.1:${port}/data.json`);
  assert.ok(seen === '127.0.0.1' || seen === '::ffff:127.0.0.1' || seen === '::1');
  srv.close();
});
