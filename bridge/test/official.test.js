import { test } from 'node:test';
import assert from 'node:assert/strict';
import { getOfficial, parseRateLimitHeaders } from '../src/official.js';

// helper: headers-like a partir de un objeto { nombre: valor }
const headers = (map) => (name) => (name in map ? map[name] : null);

test('parseRateLimitHeaders: mapea 7d-utilization/reset a weekly_pct + weekly_reset_at', () => {
  const r = parseRateLimitHeaders(headers({
    'anthropic-ratelimit-unified-7d-utilization': '0.52',
    'anthropic-ratelimit-unified-7d-reset': '1784851200',
  }));
  assert.deepEqual(r, {
    available: true, weekly_pct: 52, weekly_reset_at: '2026-07-24T00:00:00.000Z',
  });
});

test('parseRateLimitHeaders: incluye el reset 5h oficial cuando está', () => {
  const r = parseRateLimitHeaders(headers({
    'anthropic-ratelimit-unified-7d-utilization': '0.52',
    'anthropic-ratelimit-unified-7d-reset': '1784851200',
    'anthropic-ratelimit-unified-5h-reset': '1784595000',
  }));
  assert.equal(r.block5h_reset_at, '2026-07-21T00:50:00.000Z');   // 19:50 Ecuador (UTC-5)
});

test('parseRateLimitHeaders: 0% es dato válido (no lo confunde con ausente)', () => {
  const r = parseRateLimitHeaders(headers({ 'anthropic-ratelimit-unified-7d-utilization': '0' }));
  assert.equal(r.available, true);
  assert.equal(r.weekly_pct, 0);
  assert.equal(r.weekly_reset_at, undefined);   // sin header de reset
});

test('parseRateLimitHeaders: overage (>1) se recorta a 100', () => {
  const r = parseRateLimitHeaders(headers({ 'anthropic-ratelimit-unified-7d-utilization': '1.05' }));
  assert.equal(r.weekly_pct, 100);
});

test('parseRateLimitHeaders: sin header o valor no numérico → no disponible', () => {
  assert.deepEqual(parseRateLimitHeaders(headers({})), { available: false });
  assert.deepEqual(parseRateLimitHeaders(headers({ 'anthropic-ratelimit-unified-7d-utilization': '' })), { available: false });
  assert.deepEqual(parseRateLimitHeaders(headers({ 'anthropic-ratelimit-unified-7d-utilization': 'x' })), { available: false });
});

// El `read` por defecto ahora hace una llamada real a la API (no se testea acá
// para no depender de la red); se prueba el wrapper con lecturas inyectadas.
test('getOfficial: normaliza lecturas vacías o no-disponibles a { available:false }', async () => {
  assert.deepEqual(await getOfficial({ read: async () => null }), { available: false });
  assert.deepEqual(await getOfficial({ read: async () => ({ available: false }) }), { available: false });
  assert.deepEqual(await getOfficial({ read: async () => undefined }), { available: false });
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
