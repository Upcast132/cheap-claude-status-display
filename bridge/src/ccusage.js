import { execFile } from 'node:child_process';
import { promisify } from 'node:util';

const execFileP = promisify(execFile);

// Runner inyectable (los tests pasan fixtures; producción ejecuta ccusage).
export async function defaultRunner(args) {
  const { stdout } = await execFileP('npx', ['--yes', 'ccusage@latest', ...args],
    { maxBuffer: 32 * 1024 * 1024 });
  return JSON.parse(stdout);
}

const MODEL_DISPLAY = {
  'claude-opus-4-8': 'Opus 4.8',
  'claude-opus-4-7': 'Opus 4.7',
  'claude-sonnet-4-6': 'Sonnet 4.6',
  'claude-haiku-4-5': 'Haiku 4.5',
  'claude-fable-5': 'Fable 5',
};
function displayName(id) {
  if (MODEL_DISPLAY[id]) return MODEL_DISPLAY[id];
  const m = String(id).match(/claude-([a-z]+)-(\d)-?(\d)?/i);
  if (!m) return String(id);
  const family = `${m[1][0].toUpperCase()}${m[1].slice(1)}`;
  return m[3] != null ? `${family} ${m[2]}.${m[3]}` : `${family} ${m[2]}`;
}

// Monitor de Claude: se ignora el uso de otros proveedores (gpt-*, etc.) que
// ccusage agrega en la misma salida.
const isClaudeModel = (name) => /^claude/i.test(String(name));

// Tokens totales de un breakdown (incluye cache, igual que el totalTokens de ccusage).
function breakdownTokens(b) {
  return (Number(b.inputTokens) || 0) + (Number(b.outputTokens) || 0)
    + (Number(b.cacheCreationTokens) || 0) + (Number(b.cacheReadTokens) || 0);
}

// Agrega solo los breakdowns Claude de una fila daily.
function claudeAgg(row) {
  const acc = { tokens: 0, input: 0, output: 0, cost: 0 };
  for (const b of row.modelBreakdowns ?? []) {
    if (!isClaudeModel(b.modelName)) continue;
    acc.tokens += breakdownTokens(b);
    acc.input += Number(b.inputTokens) || 0;
    acc.output += Number(b.outputTokens) || 0;
    acc.cost += Number(b.cost) || 0;
  }
  return acc;
}

function withinDays(dateStr, today, days) {
  const d = new Date(`${dateStr}T00:00:00Z`).getTime();
  const t = new Date(`${today}T00:00:00Z`).getTime();
  const diff = (t - d) / 86400000;
  return diff >= 0 && diff <= days - 1;
}

// NOTA: ccusage usa `period` como campo de fecha en el reporte daily (no `date`).
export function parseUsage(dailyJson, { today, weekDays = 7 } = {}) {
  const rows = dailyJson.daily ?? [];
  const todayRow = rows.find((r) => r.period === today) ?? {};
  const week = rows.filter((r) => withinDays(r.period, today, weekDays));

  const dailyAgg = claudeAgg(todayRow);
  const weekAgg = week.reduce((acc, r) => {
    const a = claudeAgg(r);
    acc.tokens += a.tokens; acc.cost += a.cost;
    return acc;
  }, { tokens: 0, cost: 0 });

  const modelTokens = new Map();
  for (const r of week) {
    for (const b of r.modelBreakdowns ?? []) {
      if (!isClaudeModel(b.modelName)) continue;
      modelTokens.set(b.modelName, (modelTokens.get(b.modelName) || 0) + breakdownTokens(b));
    }
  }
  const totalModelTokens = [...modelTokens.values()].reduce((a, b) => a + b, 0) || 1;
  let topId = null, topVal = -1;
  for (const [id, val] of modelTokens) if (val > topVal) { topVal = val; topId = id; }

  return {
    daily: {
      tokens: dailyAgg.tokens,
      input: dailyAgg.input,
      output: dailyAgg.output,
      cost_usd: Math.round(dailyAgg.cost * 100) / 100,
    },
    weekly: {
      tokens: weekAgg.tokens,
      cost_usd: Math.round(weekAgg.cost * 100) / 100,
    },
    top_model: topId
      ? { id: topId, display: displayName(topId), share: topVal / totalModelTokens }
      : { id: null, display: '-', share: 0 },
  };
}

export function activeBlockReset(blocksJson) {
  const active = (blocksJson.blocks ?? []).find((b) => b.isActive && !b.isGap);
  if (!active || !active.endTime) return { available: false };
  return { ends_at: active.endTime, available: true };
}

// ccusage usa la clave `session` (singular) y la fecha en metadata.lastActivity (timestamp ISO).
// Solo cuentan sesiones de hoy que usaron algún modelo Claude (mismo criterio que parseUsage);
// las sesiones puro-gpt u otro proveedor que ccusage agrega no son parte de un monitor de Claude.
export function sessionsToday(sessionJson, today) {
  return (sessionJson.session ?? []).filter((s) => {
    if ((s.metadata?.lastActivity || '').slice(0, 10) !== today) return false;
    const models = s.modelsUsed ?? (s.modelBreakdowns ?? []).map((b) => b.modelName);
    return models.some(isClaudeModel);
  }).length;
}
