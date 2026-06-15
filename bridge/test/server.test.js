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
