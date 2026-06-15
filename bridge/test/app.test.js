import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createApp } from '../src/index.js';

test('createApp: refresh actualiza la caché; getData la devuelve', async () => {
  let n = 0;
  const app = createApp({ collect: async () => ({ n: ++n }), intervalMs: 1e9 });
  assert.equal(app.getData(), null);
  await app.refresh();
  assert.deepEqual(app.getData(), { n: 1 });
  app.stop();
});

test('createApp: si collect lanza, conserva el último valor', async () => {
  let fail = false;
  const app = createApp({ collect: async () => { if (fail) throw new Error('x'); return { ok: 1 }; }, intervalMs: 1e9 });
  await app.refresh();
  fail = true;
  await app.refresh();
  assert.deepEqual(app.getData(), { ok: 1 });
  app.stop();
});
