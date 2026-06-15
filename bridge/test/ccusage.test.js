import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { parseUsage } from '../src/ccusage.js';

const daily = JSON.parse(readFileSync(new URL('./fixtures/daily.json', import.meta.url)));

test('parseUsage: día de hoy', () => {
  const u = parseUsage(daily, { today: '2026-06-14' });
  assert.deepEqual(u.daily, { tokens: 1200000, input: 1000000, output: 200000, cost_usd: 5.20 });
});

test('parseUsage: ventana semanal (últimos 7 días) suma ambas filas', () => {
  const u = parseUsage(daily, { today: '2026-06-14' });
  assert.equal(u.weekly.tokens, 1920000);
  assert.equal(u.weekly.cost_usd, 9.30);
});

test('parseUsage: modelo más usado por tokens', () => {
  const u = parseUsage(daily, { today: '2026-06-14' });
  assert.equal(u.top_model.id, 'claude-opus-4-8');
  assert.equal(u.top_model.display, 'Opus 4.8');
  // opus = (500k+100k)+(900k+180k)=1,680,000 ; total = 1,680,000+120,000+120,000 = 1,920,000
  assert.equal(Math.round(u.top_model.share * 10000) / 10000, 0.875);
});
