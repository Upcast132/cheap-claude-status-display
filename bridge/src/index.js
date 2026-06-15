import { defaultRunner, parseUsage, activeBlockReset, sessionsToday } from './ccusage.js';
import { getOfficial } from './official.js';
import { buildData } from './aggregate.js';
import { createServer } from './server.js';
import { startMdns, localIPv4 } from './mdns.js';

export function createApp({ collect, intervalMs }) {
  let current = null;
  async function refresh() {
    try { current = await collect(); }
    catch (e) { console.error('[bridge] refresh falló, conservo último valor:', e.message); }
  }
  const timer = setInterval(refresh, intervalMs);
  if (timer.unref) timer.unref();
  return { refresh, getData: () => current, stop: () => clearInterval(timer) };
}

export async function collect(runner = defaultRunner) {
  const [daily, blocks, session] = await Promise.all([
    runner(['daily', '--json']),
    runner(['blocks', '--json']),
    runner(['session', '--json']),
  ]);
  const today = new Date().toLocaleDateString('en-CA'); // YYYY-MM-DD local
  const usage = { ...parseUsage(daily, { today }), sessions_today: sessionsToday(session, today) };
  const reset5h = activeBlockReset(blocks);
  const official = await getOfficial();
  return buildData({ usage, reset5h, official, now: new Date() });
}

// Arranque sólo al ejecutar el archivo directamente
if (process.argv[1] && import.meta.url === `file://${process.argv[1]}`) {
  const port = Number(process.env.PORT ?? 8787);
  const token = process.env.TOKEN ?? '';
  const intervalMs = Number(process.env.POLL_SECONDS ?? 60) * 1000;
  const app = createApp({ collect, intervalMs });
  await app.refresh();
  createServer({ getData: app.getData, token }).listen(port, '0.0.0.0', () => {
    const ip = localIPv4();
    startMdns({ ip });
    console.log(`[bridge] http://${ip}:${port}/data.json  (mDNS: claude-bridge.local)`);
  });
}
