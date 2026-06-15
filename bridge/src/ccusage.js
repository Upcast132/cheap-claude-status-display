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
  return m ? `${m[1][0].toUpperCase()}${m[1].slice(1)} ${m[2]}.${m[3] ?? 0}` : String(id);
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

  const sum = (arr, f) => arr.reduce((a, r) => a + (Number(f(r)) || 0), 0);

  const modelTokens = new Map();
  for (const r of week) {
    for (const b of r.modelBreakdowns ?? []) {
      const t = (Number(b.inputTokens) || 0) + (Number(b.outputTokens) || 0);
      modelTokens.set(b.modelName, (modelTokens.get(b.modelName) || 0) + t);
    }
  }
  const totalModelTokens = [...modelTokens.values()].reduce((a, b) => a + b, 0) || 1;
  let topId = null, topVal = -1;
  for (const [id, val] of modelTokens) if (val > topVal) { topVal = val; topId = id; }

  return {
    daily: {
      tokens: Number(todayRow.totalTokens) || 0,
      input: Number(todayRow.inputTokens) || 0,
      output: Number(todayRow.outputTokens) || 0,
      cost_usd: Math.round((Number(todayRow.totalCost) || 0) * 100) / 100,
    },
    weekly: {
      tokens: sum(week, (r) => r.totalTokens),
      cost_usd: Math.round(sum(week, (r) => r.totalCost) * 100) / 100,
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
export function sessionsToday(sessionJson, today) {
  return (sessionJson.session ?? []).filter(
    (s) => (s.metadata?.lastActivity || '').slice(0, 10) === today
  ).length;
}
