import { test } from 'node:test';
import assert from 'node:assert/strict';
import { getOfficial } from '../src/official.js';

test('getOfficial: por defecto no disponible y nunca lanza', async () => {
  const r = await getOfficial();
  assert.equal(r.available, false);
});

test('getOfficial: si la lectura interna lanza, degrada a no disponible', async () => {
  const r = await getOfficial({ read: async () => { throw new Error('boom'); } });
  assert.deepEqual(r, { available: false });
});

test('getOfficial: si hay datos, los pasa', async () => {
  const r = await getOfficial({
    read: async () => ({ available: true, weekly_pct: 63, weekly_reset_at: '2026-06-19T03:00:00.000Z' }),
  });
  assert.equal(r.available, true);
  assert.equal(r.weekly_pct, 63);
});
