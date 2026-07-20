import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { parseUsage, activeBlockReset, sessionsToday } from '../src/ccusage.js';

const daily = JSON.parse(readFileSync(new URL('./fixtures/daily.json', import.meta.url)));
const dailyMixed = JSON.parse(readFileSync(new URL('./fixtures/daily_mixed.json', import.meta.url)));
const blocks = JSON.parse(readFileSync(new URL('./fixtures/blocks.json', import.meta.url)));
const session = JSON.parse(readFileSync(new URL('./fixtures/session.json', import.meta.url)));
const sessionMixed = JSON.parse(readFileSync(new URL('./fixtures/session_mixed.json', import.meta.url)));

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

// Un monitor de Claude no debe contar uso de otros proveedores (gpt-*, etc.)
// que ccusage agrega. Se filtra a modelos Claude en daily, weekly y top_model,
// reconstruyendo los totales desde modelBreakdowns (incluyen tokens de cache).
test('parseUsage: excluye modelos no-Claude del día de hoy', () => {
  const u = parseUsage(dailyMixed, { today: '2026-07-20' });
  // sonnet: 200k+50k+100k(cacheC)+650k(cacheR)=1.0M ; opus: 50k+10k+40k=100k → 1.1M Claude
  // el gpt-5.6-sol (10.34M, mayormente cache) queda fuera.
  assert.deepEqual(u.daily, { tokens: 1100000, input: 250000, output: 60000, cost_usd: 3.00 });
});

test('parseUsage: semanal solo-Claude respeta la ventana y excluye no-Claude', () => {
  const u = parseUsage(dailyMixed, { today: '2026-07-20' });
  // hoy (1.1M) + 2026-07-19 opus (100k+20k+80k=200k) ; 2026-07-01 queda fuera de la ventana
  assert.equal(u.weekly.tokens, 1300000);
  assert.equal(u.weekly.cost_usd, 4.50);
});

test('parseUsage: top_model es el Claude más usado y muestra display correcto', () => {
  const u = parseUsage(dailyMixed, { today: '2026-07-20' });
  assert.equal(u.top_model.id, 'claude-sonnet-5');
  assert.equal(u.top_model.display, 'Sonnet 5');   // fallback sin ".0" espurio
  // sonnet 1.0M sobre 1.3M Claude de la semana
  assert.equal(Math.round(u.top_model.share * 10000) / 10000, 0.7692);
});

test('parseUsage: sin modelos Claude → top_model vacío y totales en cero', () => {
  const soloGpt = { daily: [{ period: '2026-07-20', modelBreakdowns: [
    { modelName: 'gpt-5.5', inputTokens: 100, outputTokens: 50, cacheReadTokens: 900, cost: 1 },
  ] }] };
  const u = parseUsage(soloGpt, { today: '2026-07-20' });
  assert.deepEqual(u.daily, { tokens: 0, input: 0, output: 0, cost_usd: 0 });
  assert.deepEqual(u.top_model, { id: null, display: '-', share: 0 });
});

test('activeBlockReset: toma el fin del bloque activo', () => {
  const r = activeBlockReset(blocks);
  assert.deepEqual(r, { ends_at: '2026-06-14T15:00:00.000Z', available: true });
});

test('activeBlockReset: sin bloque activo → no disponible', () => {
  assert.deepEqual(activeBlockReset({ blocks: [{ isActive: false }] }), { available: false });
});

test('sessionsToday: cuenta sesiones con actividad hoy (metadata.lastActivity)', () => {
  assert.equal(sessionsToday(session, '2026-06-14'), 2);
});

// Mismo criterio que el uso: solo cuentan sesiones que usaron algún modelo Claude,
// no las que son puro gpt-* u otro proveedor que ccusage agrega.
test('sessionsToday: excluye sesiones sin ningún modelo Claude', () => {
  // s2 (gpt+claude) y s3 (claude) cuentan; s1 y s4 (solo gpt) no; s5 es de otro día
  assert.equal(sessionsToday(sessionMixed, '2026-07-20'), 2);
});
