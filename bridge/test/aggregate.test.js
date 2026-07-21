import { test } from 'node:test';
import assert from 'node:assert/strict';
import { buildData } from '../src/aggregate.js';

const usage = {
  daily: { tokens: 1200000, input: 1000000, output: 200000, cost_usd: 5.2 },
  weekly: { tokens: 1920000, cost_usd: 9.3 },
  top_model: { id: 'claude-opus-4-8', display: 'Opus 4.8', share: 0.875 },
  sessions_today: 2,
};
const reset5h = { ends_at: '2026-06-14T15:00:00.000Z', available: true };
const now = new Date('2026-06-14T13:00:00.000Z');

test('buildData: con oficial NO disponible usa solo 5h', () => {
  const d = buildData({ usage, reset5h, official: { available: false }, now });
  assert.equal(d.generated_at, '2026-06-14T13:00:00.000Z');
  assert.deepEqual(d.daily, usage.daily);
  assert.deepEqual(d.reset.block5h, { ends_at: '2026-06-14T15:00:00.000Z', source: 'ccusage', available: true });
  assert.deepEqual(d.reset.weekly, { ends_at: null, source: 'official', available: false });
  assert.deepEqual(d.limit, { weekly_pct: null, source: 'official', available: false });
});

test('buildData: con oficial disponible completa semanal y límite', () => {
  const official = { available: true, weekly_pct: 63, weekly_reset_at: '2026-06-19T03:00:00.000Z' };
  const d = buildData({ usage, reset5h, official, now });
  assert.deepEqual(d.reset.weekly, { ends_at: '2026-06-19T03:00:00.000Z', source: 'official', available: true });
  assert.deepEqual(d.limit, { weekly_pct: 63, source: 'official', available: true });
});

test('buildData: el reset 5h oficial tiene prioridad sobre ccusage', () => {
  const official = { available: true, weekly_pct: 63, weekly_reset_at: '2026-06-19T03:00:00.000Z',
    block5h_reset_at: '2026-06-14T14:50:00.000Z' };
  const d = buildData({ usage, reset5h, official, now });
  assert.deepEqual(d.reset.block5h, { ends_at: '2026-06-14T14:50:00.000Z', source: 'official', available: true });
});

test('buildData: sin block5h oficial cae al 5h de ccusage', () => {
  const official = { available: true, weekly_pct: 63, weekly_reset_at: '2026-06-19T03:00:00.000Z' };
  const d = buildData({ usage, reset5h, official, now });
  assert.deepEqual(d.reset.block5h, { ends_at: '2026-06-14T15:00:00.000Z', source: 'ccusage', available: true });
});
