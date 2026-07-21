// Módulo OFICIAL best-effort, AISLADO. Lee el % de límite semanal desde los
// headers de rate-limit de la API de Anthropic, usando el login local de Claude
// Code (token OAuth en ~/.claude/.credentials.json). Si algo falla (sin token,
// token vencido, red, endpoint/headers cambiados), degrada a { available:false }
// sin romper nada. El token NUNCA sale de la PC; al ESP32 solo va el % derivado.
//
// Fuente: header `anthropic-ratelimit-unified-7d-utilization` (0..1) y su
// `...-7d-reset` (epoch). Endpoint no documentado formalmente → best-effort.
import { readFileSync } from 'node:fs';
import { homedir } from 'node:os';
import { join } from 'node:path';

const CREDS_PATH = join(homedir(), '.claude', '.credentials.json');
const API_URL = 'https://api.anthropic.com/v1/messages';
const PROBE_MODEL = 'claude-haiku-4-5-20251001';   // request mínima: 1 token

export async function getOfficial({ read = readDefault } = {}) {
  try {
    const r = await read();
    return r && r.available ? r : { available: false };
  } catch {
    return { available: false };
  }
}

// PURA: extrae { available, weekly_pct, weekly_reset_at } de los headers de
// rate-limit. `get(name)` devuelve el valor del header (o null). Testeable sin red.
export function parseRateLimitHeaders(get) {
  const util = get('anthropic-ratelimit-unified-7d-utilization');
  if (util == null || util === '') return { available: false };
  const raw = Math.round(Number(util) * 100);
  if (!Number.isFinite(raw)) return { available: false };
  const out = { available: true, weekly_pct: Math.min(100, Math.max(0, raw)) };
  const weeklyReset = Number(get('anthropic-ratelimit-unified-7d-reset'));
  if (Number.isFinite(weeklyReset) && weeklyReset > 0)
    out.weekly_reset_at = new Date(weeklyReset * 1000).toISOString();
  // Reset oficial de la ventana corta/5h (el de ccusage no representa la cuota real).
  const block5hReset = Number(get('anthropic-ratelimit-unified-5h-reset'));
  if (Number.isFinite(block5hReset) && block5hReset > 0)
    out.block5h_reset_at = new Date(block5hReset * 1000).toISOString();
  return out;
}

function readToken() {
  const creds = JSON.parse(readFileSync(CREDS_PATH, 'utf8'));
  return creds?.claudeAiOauth?.accessToken ?? creds?.accessToken ?? null;
}

async function readDefault() {
  const token = readToken();
  if (!token) return { available: false };
  const res = await fetch(API_URL, {
    method: 'POST',
    headers: {
      authorization: `Bearer ${token}`,
      'anthropic-version': '2023-06-01',
      'anthropic-beta': 'oauth-2025-04-20',
      'content-type': 'application/json',
    },
    body: JSON.stringify({
      model: PROBE_MODEL,
      max_tokens: 1,
      messages: [{ role: 'user', content: 'Hi' }],
    }),
    signal: AbortSignal.timeout(8000),
  });
  // Parsear los headers aunque el status no sea 2xx: en 429 (semana al tope) el
  // header 7d-utilization sigue viniendo y es justo el dato que querés mostrar.
  // Si el token venció (401), el header no está y parseRateLimitHeaders devuelve
  // { available:false } igual.
  await res.arrayBuffer().catch(() => {});   // drenar el body mínimo
  return parseRateLimitHeaders((name) => res.headers.get(name));
}
