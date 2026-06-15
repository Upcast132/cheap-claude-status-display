# Bridge (Node) — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Un servicio Node local que lee el uso de Claude Code con `ccusage`, intenta best-effort el límite oficial, y sirve un `data.json` en la LAN (con mDNS `claude-bridge.local`) para que el CYD ESP32 lo muestre.

**Architecture:** Módulos puros y testeables (parseo de ccusage, agregación, módulo oficial aislado) detrás de un servidor HTTP fino y un anunciador mDNS. El login y los logs crudos nunca salen de la PC; el endpoint expone solo números derivados. TDD con el runner nativo `node --test` (sin frameworks de test).

**Tech Stack:** Node v26 (ESM), `ccusage` vía CLI `--json`, `node:http`, `node:test`, `multicast-dns`, systemd `--user`.

**Contrato de salida (`data.json`)** — definido en el spec §7:
```json
{
  "generated_at": "ISO-8601",
  "daily":  { "tokens": 0, "input": 0, "output": 0, "cost_usd": 0.0 },
  "weekly": { "tokens": 0, "cost_usd": 0.0 },
  "top_model": { "id": "claude-opus-4-8", "display": "Opus 4.8", "share": 0.62 },
  "sessions_today": 0,
  "reset": {
    "block5h": { "ends_at": "ISO-8601", "source": "ccusage", "available": true },
    "weekly":  { "ends_at": "ISO-8601|null", "source": "official", "available": false }
  },
  "limit": { "weekly_pct": null, "source": "official", "available": false }
}
```

**Estructura de archivos:**
```
cyd-claude-monitor/bridge/
  package.json
  src/
    ccusage.js     # ejecutar ccusage + parseo puro (uso, modelo top, reset 5h, sesiones)
    official.js    # módulo oficial best-effort (aislado, nunca lanza)
    aggregate.js   # combinar → forma data.json
    server.js      # HTTP: GET /data.json (+ token opcional)
    mdns.js        # anunciar claude-bridge.local + IPv4 local
    index.js       # orquestación: poll + caché + server + mdns
  test/
    fixtures/{daily.json,blocks.json,session.json}
    ccusage.test.js
    official.test.js
    aggregate.test.js
    server.test.js
    mdns.test.js
    app.test.js
  systemd/cyd-claude-bridge.service
  README.md
```

---

### Task 0: Scaffold del proyecto + repo

**Files:**
- Create: `cyd-claude-monitor/bridge/package.json`
- Create: `cyd-claude-monitor/bridge/test/smoke.test.js`

- [ ] **Step 1: Inicializar git en la raíz del proyecto (si no existe)**

```bash
cd ~/cyd-claude-monitor
git rev-parse --is-inside-work-tree 2>/dev/null || git init
printf "node_modules/\n.DS_Store\n" > bridge/.gitignore
```

- [ ] **Step 2: Crear `bridge/package.json`**

```json
{
  "name": "cyd-claude-bridge",
  "version": "0.1.0",
  "type": "module",
  "private": true,
  "scripts": {
    "test": "node --test",
    "start": "node src/index.js"
  },
  "dependencies": {
    "multicast-dns": "^7.2.5"
  }
}
```

- [ ] **Step 3: Test de humo que confirma que el runner corre**

`bridge/test/smoke.test.js`:
```js
import { test } from 'node:test';
import assert from 'node:assert/strict';

test('node --test funciona', () => {
  assert.equal(1 + 1, 2);
});
```

- [ ] **Step 4: Instalar deps y correr**

Run:
```bash
cd ~/cyd-claude-monitor/bridge && npm install && npm test
```
Expected: PASS (1 test), `multicast-dns` instalado.

- [ ] **Step 5: Commit**

```bash
cd ~/cyd-claude-monitor
git add bridge/package.json bridge/package-lock.json bridge/.gitignore bridge/test/smoke.test.js
git commit -m "chore(bridge): scaffold Node project with node --test"
```

---

### Task 1: Capturar fixtures reales de ccusage

> Los nombres de campos de ccusage pueden variar entre versiones. Capturamos la salida real y la fijamos como fixture; los tests siguientes corren contra estos archivos. Si tu versión difiere de los fixtures de referencia de abajo, reemplazá los fixtures por tu salida real y ajustá el mapeo en `ccusage.js` (Tasks 2-4).

**Files:**
- Create: `cyd-claude-monitor/bridge/test/fixtures/daily.json`
- Create: `cyd-claude-monitor/bridge/test/fixtures/blocks.json`
- Create: `cyd-claude-monitor/bridge/test/fixtures/session.json`

- [ ] **Step 1: Capturar la salida real (referencia para reconciliar)**

Run:
```bash
cd ~/cyd-claude-monitor/bridge
npx --yes ccusage@latest daily --json   | tee /tmp/ccusage-daily.json   | head -c 400; echo
npx --yes ccusage@latest blocks --json  | tee /tmp/ccusage-blocks.json  | head -c 400; echo
npx --yes ccusage@latest session --json | tee /tmp/ccusage-session.json | head -c 400; echo
```
Expected: tres JSON válidos. Anotá los nombres de campo reales (`inputTokens`, `totalCost`, `modelBreakdowns`, `endTime`, `isActive`, `lastActivity`, …).

- [ ] **Step 2: Fijar fixtures deterministas (de referencia)**

`bridge/test/fixtures/daily.json`:
```json
{
  "daily": [
    { "date": "2026-06-13", "inputTokens": 600000, "outputTokens": 120000, "totalTokens": 720000, "totalCost": 4.10,
      "modelBreakdowns": [
        { "modelName": "claude-opus-4-8", "inputTokens": 500000, "outputTokens": 100000, "cost": 3.80 },
        { "modelName": "claude-sonnet-4-6", "inputTokens": 100000, "outputTokens": 20000, "cost": 0.30 }
      ] },
    { "date": "2026-06-14", "inputTokens": 1000000, "outputTokens": 200000, "totalTokens": 1200000, "totalCost": 5.20,
      "modelBreakdowns": [
        { "modelName": "claude-opus-4-8", "inputTokens": 900000, "outputTokens": 180000, "cost": 4.90 },
        { "modelName": "claude-haiku-4-5", "inputTokens": 100000, "outputTokens": 20000, "cost": 0.30 }
      ] }
  ],
  "totals": { "inputTokens": 1600000, "outputTokens": 320000, "totalTokens": 1920000, "totalCost": 9.30 }
}
```

`bridge/test/fixtures/blocks.json`:
```json
{
  "blocks": [
    { "id": "b1", "startTime": "2026-06-14T10:00:00.000Z", "endTime": "2026-06-14T15:00:00.000Z",
      "actualEndTime": "2026-06-14T12:30:00.000Z", "isActive": true, "isGap": false,
      "totalTokens": 1200000, "costUSD": 5.2 },
    { "id": "b0", "startTime": "2026-06-14T03:00:00.000Z", "endTime": "2026-06-14T08:00:00.000Z",
      "isActive": false, "isGap": false, "totalTokens": 300000, "costUSD": 1.1 }
  ]
}
```

`bridge/test/fixtures/session.json`:
```json
{
  "sessions": [
    { "sessionId": "proj-a", "lastActivity": "2026-06-14", "totalTokens": 900000 },
    { "sessionId": "proj-b", "lastActivity": "2026-06-14", "totalTokens": 300000 },
    { "sessionId": "proj-c", "lastActivity": "2026-06-12", "totalTokens": 50000 }
  ]
}
```

- [ ] **Step 3: Commit**

```bash
cd ~/cyd-claude-monitor
git add bridge/test/fixtures
git commit -m "test(bridge): add ccusage reference fixtures"
```

---

### Task 2: Parseo de uso (diario, semanal, modelo top)

**Files:**
- Create: `cyd-claude-monitor/bridge/src/ccusage.js`
- Test: `cyd-claude-monitor/bridge/test/ccusage.test.js`

- [ ] **Step 1: Test que falla**

`bridge/test/ccusage.test.js`:
```js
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
```

- [ ] **Step 2: Correr y verificar que falla**

Run: `cd ~/cyd-claude-monitor/bridge && node --test test/ccusage.test.js`
Expected: FAIL (`parseUsage is not a function` / módulo inexistente).

- [ ] **Step 3: Implementar `parseUsage`**

`bridge/src/ccusage.js`:
```js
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

export function parseUsage(dailyJson, { today, weekDays = 7 } = {}) {
  const rows = dailyJson.daily ?? [];
  const todayRow = rows.find((r) => r.date === today) ?? {};
  const week = rows.filter((r) => withinDays(r.date, today, weekDays));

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
      cost_usd: Number(todayRow.totalCost) || 0,
    },
    weekly: {
      tokens: sum(week, (r) => r.totalTokens),
      cost_usd: Math.round(sum(week, (r) => r.totalCost) * 100) / 100,
    },
    top_model: topId
      ? { id: topId, display: displayName(topId), share: topVal / totalModelTokens }
      : { id: null, display: '—', share: 0 },
  };
}
```

- [ ] **Step 4: Correr y verificar que pasa**

Run: `cd ~/cyd-claude-monitor/bridge && node --test test/ccusage.test.js`
Expected: PASS (3 tests).

- [ ] **Step 5: Commit**

```bash
cd ~/cyd-claude-monitor
git add bridge/src/ccusage.js bridge/test/ccusage.test.js
git commit -m "feat(bridge): parse daily/weekly usage and top model from ccusage"
```

---

### Task 3: Reset del bloque de 5h + sesiones de hoy

**Files:**
- Modify: `cyd-claude-monitor/bridge/src/ccusage.js` (agregar `activeBlockReset`, `sessionsToday`)
- Modify: `cyd-claude-monitor/bridge/test/ccusage.test.js`

- [ ] **Step 1: Tests que fallan**

Agregar a `bridge/test/ccusage.test.js`:
```js
import { activeBlockReset, sessionsToday } from '../src/ccusage.js';
const blocks = JSON.parse(readFileSync(new URL('./fixtures/blocks.json', import.meta.url)));
const session = JSON.parse(readFileSync(new URL('./fixtures/session.json', import.meta.url)));

test('activeBlockReset: toma el fin del bloque activo', () => {
  const r = activeBlockReset(blocks);
  assert.deepEqual(r, { ends_at: '2026-06-14T15:00:00.000Z', available: true });
});

test('activeBlockReset: sin bloque activo → no disponible', () => {
  assert.deepEqual(activeBlockReset({ blocks: [{ isActive: false }] }), { available: false });
});

test('sessionsToday: cuenta sesiones con actividad hoy', () => {
  assert.equal(sessionsToday(session, '2026-06-14'), 2);
});
```

- [ ] **Step 2: Correr y verificar que falla**

Run: `cd ~/cyd-claude-monitor/bridge && node --test test/ccusage.test.js`
Expected: FAIL (`activeBlockReset is not a function`).

- [ ] **Step 3: Implementar**

Agregar a `bridge/src/ccusage.js`:
```js
export function activeBlockReset(blocksJson) {
  const active = (blocksJson.blocks ?? []).find((b) => b.isActive && !b.isGap);
  if (!active || !active.endTime) return { available: false };
  return { ends_at: active.endTime, available: true };
}

export function sessionsToday(sessionJson, today) {
  return (sessionJson.sessions ?? []).filter((s) => s.lastActivity === today).length;
}
```

- [ ] **Step 4: Correr y verificar que pasa**

Run: `cd ~/cyd-claude-monitor/bridge && node --test test/ccusage.test.js`
Expected: PASS (6 tests).

- [ ] **Step 5: Commit**

```bash
cd ~/cyd-claude-monitor
git add bridge/src/ccusage.js bridge/test/ccusage.test.js
git commit -m "feat(bridge): derive 5h-block reset and today's session count"
```

---

### Task 4: Módulo oficial best-effort (aislado, nunca lanza)

**Files:**
- Create: `cyd-claude-monitor/bridge/src/official.js`
- Test: `cyd-claude-monitor/bridge/test/official.test.js`

- [ ] **Step 1: Test que falla**

`bridge/test/official.test.js`:
```js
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
```

- [ ] **Step 2: Correr y verificar que falla**

Run: `cd ~/cyd-claude-monitor/bridge && node --test test/official.test.js`
Expected: FAIL (módulo inexistente).

- [ ] **Step 3: Implementar (v1 = no-op seguro + punto de extensión)**

`bridge/src/official.js`:
```js
// Módulo OFICIAL best-effort, AISLADO. Objetivo: si Claude expone el % de
// límite/reset semanal, devolverlo; si no, degradar a { available:false } sin
// romper nada. v1 no asume ningún endpoint no documentado.
//
// EXTENSIÓN: cuando descubras dónde Claude Code persiste el límite semanal
// (archivo local o endpoint con tu login en la PC), implementá `read()` para
// devolver { available:true, weekly_pct, weekly_reset_at }. Mantenelo en la PC.
export async function getOfficial({ read = readDefault } = {}) {
  try {
    const r = await read();
    return r && r.available ? r : { available: false };
  } catch {
    return { available: false };
  }
}

async function readDefault() {
  // Sin fuente estable y documentada todavía → no disponible por diseño.
  return { available: false };
}
```

- [ ] **Step 4: Correr y verificar que pasa**

Run: `cd ~/cyd-claude-monitor/bridge && node --test test/official.test.js`
Expected: PASS (3 tests).

- [ ] **Step 5: Commit**

```bash
cd ~/cyd-claude-monitor
git add bridge/src/official.js bridge/test/official.test.js
git commit -m "feat(bridge): isolated best-effort official module (safe no-op v1)"
```

---

### Task 5: Agregación → forma `data.json`

**Files:**
- Create: `cyd-claude-monitor/bridge/src/aggregate.js`
- Test: `cyd-claude-monitor/bridge/test/aggregate.test.js`

- [ ] **Step 1: Test que falla**

`bridge/test/aggregate.test.js`:
```js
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
```

- [ ] **Step 2: Correr y verificar que falla**

Run: `cd ~/cyd-claude-monitor/bridge && node --test test/aggregate.test.js`
Expected: FAIL (módulo inexistente).

- [ ] **Step 3: Implementar**

`bridge/src/aggregate.js`:
```js
export function buildData({ usage, reset5h, official, now }) {
  const weeklyAvail = !!(official.available && official.weekly_reset_at);
  const limitAvail = !!(official.available && official.weekly_pct != null);
  return {
    generated_at: now.toISOString(),
    daily: usage.daily,
    weekly: usage.weekly,
    top_model: usage.top_model,
    sessions_today: usage.sessions_today,
    reset: {
      block5h: { ends_at: reset5h.available ? reset5h.ends_at : null, source: 'ccusage', available: !!reset5h.available },
      weekly: { ends_at: weeklyAvail ? official.weekly_reset_at : null, source: 'official', available: weeklyAvail },
    },
    limit: { weekly_pct: limitAvail ? official.weekly_pct : null, source: 'official', available: limitAvail },
  };
}
```

- [ ] **Step 4: Correr y verificar que pasa**

Run: `cd ~/cyd-claude-monitor/bridge && node --test test/aggregate.test.js`
Expected: PASS (2 tests).

- [ ] **Step 5: Commit**

```bash
cd ~/cyd-claude-monitor
git add bridge/src/aggregate.js bridge/test/aggregate.test.js
git commit -m "feat(bridge): aggregate parsed inputs into data.json shape"
```

---

### Task 6: Servidor HTTP `GET /data.json` (+ token opcional)

**Files:**
- Create: `cyd-claude-monitor/bridge/src/server.js`
- Test: `cyd-claude-monitor/bridge/test/server.test.js`

- [ ] **Step 1: Test que falla**

`bridge/test/server.test.js`:
```js
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createServer } from '../src/server.js';

function listen(srv) {
  return new Promise((res) => srv.listen(0, '127.0.0.1', () => res(srv.address().port)));
}

test('GET /data.json devuelve el JSON actual', async () => {
  const srv = createServer({ getData: () => ({ ok: 1 }) });
  const port = await listen(srv);
  const r = await fetch(`http://127.0.0.1:${port}/data.json`);
  assert.equal(r.status, 200);
  assert.equal(r.headers.get('access-control-allow-origin'), '*');
  assert.deepEqual(await r.json(), { ok: 1 });
  srv.close();
});

test('token incorrecto → 401', async () => {
  const srv = createServer({ getData: () => ({ ok: 1 }), token: 'secret' });
  const port = await listen(srv);
  const bad = await fetch(`http://127.0.0.1:${port}/data.json`);
  assert.equal(bad.status, 401);
  const good = await fetch(`http://127.0.0.1:${port}/data.json?k=secret`);
  assert.equal(good.status, 200);
  srv.close();
});

test('sin datos aún → 503', async () => {
  const srv = createServer({ getData: () => null });
  const port = await listen(srv);
  const r = await fetch(`http://127.0.0.1:${port}/data.json`);
  assert.equal(r.status, 503);
  srv.close();
});
```

- [ ] **Step 2: Correr y verificar que falla**

Run: `cd ~/cyd-claude-monitor/bridge && node --test test/server.test.js`
Expected: FAIL (módulo inexistente).

- [ ] **Step 3: Implementar**

`bridge/src/server.js`:
```js
import http from 'node:http';

export function createServer({ getData, token = '' }) {
  return http.createServer((req, res) => {
    const url = new URL(req.url, 'http://localhost');
    if (url.pathname !== '/data.json') {
      res.writeHead(404, { 'content-type': 'text/plain' });
      return res.end('not found');
    }
    if (token && url.searchParams.get('k') !== token) {
      res.writeHead(401, { 'content-type': 'text/plain' });
      return res.end('unauthorized');
    }
    const data = getData();
    if (!data) {
      res.writeHead(503, { 'content-type': 'text/plain' });
      return res.end('no data yet');
    }
    res.writeHead(200, {
      'content-type': 'application/json',
      'access-control-allow-origin': '*',
      'cache-control': 'no-store',
    });
    res.end(JSON.stringify(data));
  });
}
```

- [ ] **Step 4: Correr y verificar que pasa**

Run: `cd ~/cyd-claude-monitor/bridge && node --test test/server.test.js`
Expected: PASS (3 tests).

- [ ] **Step 5: Commit**

```bash
cd ~/cyd-claude-monitor
git add bridge/src/server.js bridge/test/server.test.js
git commit -m "feat(bridge): HTTP server serving /data.json with optional token"
```

---

### Task 7: mDNS `claude-bridge.local` + IPv4 local

**Files:**
- Create: `cyd-claude-monitor/bridge/src/mdns.js`
- Test: `cyd-claude-monitor/bridge/test/mdns.test.js`

- [ ] **Step 1: Test que falla (lógica pura del answer)**

`bridge/test/mdns.test.js`:
```js
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { mdnsAnswerFor } from '../src/mdns.js';

test('responde A para el nombre exacto', () => {
  const a = mdnsAnswerFor({ name: 'claude-bridge.local', type: 'A' }, 'claude-bridge.local', '192.168.1.50');
  assert.deepEqual(a, { name: 'claude-bridge.local', type: 'A', ttl: 120, data: '192.168.1.50' });
});

test('ignora otros nombres', () => {
  assert.equal(mdnsAnswerFor({ name: 'otra.local', type: 'A' }, 'claude-bridge.local', '192.168.1.50'), null);
});
```

- [ ] **Step 2: Correr y verificar que falla**

Run: `cd ~/cyd-claude-monitor/bridge && node --test test/mdns.test.js`
Expected: FAIL (módulo inexistente).

- [ ] **Step 3: Implementar**

`bridge/src/mdns.js`:
```js
import os from 'node:os';
import makeMdns from 'multicast-dns';

export function mdnsAnswerFor(question, name, ip) {
  if (question.name === name && (question.type === 'A' || question.type === 'ANY')) {
    return { name, type: 'A', ttl: 120, data: ip };
  }
  return null;
}

export function localIPv4() {
  for (const list of Object.values(os.networkInterfaces())) {
    for (const i of list ?? []) {
      if (i.family === 'IPv4' && !i.internal) return i.address;
    }
  }
  return '127.0.0.1';
}

export function startMdns({ name = 'claude-bridge.local', ip = localIPv4() } = {}) {
  const mdns = makeMdns();
  mdns.on('query', (query) => {
    const answers = [];
    for (const q of query.questions ?? []) {
      const a = mdnsAnswerFor(q, name, ip);
      if (a) answers.push(a);
    }
    if (answers.length) mdns.respond({ answers });
  });
  return mdns; // el caller puede mdns.destroy()
}
```

- [ ] **Step 4: Correr y verificar que pasa**

Run: `cd ~/cyd-claude-monitor/bridge && node --test test/mdns.test.js`
Expected: PASS (2 tests).

- [ ] **Step 5: Verificación manual de integración (otra máquina/teléfono en la LAN)**

Run en la PC: `cd ~/cyd-claude-monitor/bridge && PORT=8787 node src/index.js` (tras Task 8) y desde otra máquina: `avahi-resolve -n claude-bridge.local` (o `ping claude-bridge.local`).
Expected: resuelve a la IPv4 de la PC. (Si tu router bloquea mDNS, usarás IP manual en el firmware — está contemplado.)

- [ ] **Step 6: Commit**

```bash
cd ~/cyd-claude-monitor
git add bridge/src/mdns.js bridge/test/mdns.test.js
git commit -m "feat(bridge): advertise claude-bridge.local over mDNS"
```

---

### Task 8: Orquestación (poll + caché) y arranque

**Files:**
- Create: `cyd-claude-monitor/bridge/src/index.js`
- Test: `cyd-claude-monitor/bridge/test/app.test.js`

- [ ] **Step 1: Test que falla (caché refresca con `collect` inyectado)**

`bridge/test/app.test.js`:
```js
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
```

- [ ] **Step 2: Correr y verificar que falla**

Run: `cd ~/cyd-claude-monitor/bridge && node --test test/app.test.js`
Expected: FAIL (módulo inexistente).

- [ ] **Step 3: Implementar**

`bridge/src/index.js`:
```js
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
```

- [ ] **Step 4: Correr y verificar que pasa**

Run: `cd ~/cyd-claude-monitor/bridge && node --test test/app.test.js && node --test`
Expected: PASS (todos los tests del proyecto).

- [ ] **Step 5: Verificación manual end-to-end**

Run: `cd ~/cyd-claude-monitor/bridge && PORT=8787 npm start` y en otra terminal `curl -s http://127.0.0.1:8787/data.json | head -c 600; echo`
Expected: un `data.json` real con tus tokens de hoy/semana, `top_model` y `reset.block5h.available:true`.

- [ ] **Step 6: Commit**

```bash
cd ~/cyd-claude-monitor
git add bridge/src/index.js bridge/test/app.test.js
git commit -m "feat(bridge): poll/cache orchestration + startup wiring"
```

---

### Task 9: Servicio systemd `--user` + README

**Files:**
- Create: `cyd-claude-monitor/bridge/systemd/cyd-claude-bridge.service`
- Create: `cyd-claude-monitor/bridge/README.md`

- [ ] **Step 1: Unidad systemd `--user`**

`bridge/systemd/cyd-claude-bridge.service`:
```ini
[Unit]
Description=CYD Claude Bridge
After=network-online.target
Wants=network-online.target

[Service]
WorkingDirectory=%h/cyd-claude-monitor/bridge
ExecStart=/usr/bin/node src/index.js
Restart=on-failure
RestartSec=5
Environment=PORT=8787
Environment=POLL_SECONDS=60
# Token opcional: Environment=TOKEN=tu-token

[Install]
WantedBy=default.target
```

- [ ] **Step 2: README**

`bridge/README.md`:
```markdown
# CYD Claude Bridge

Sirve `GET /data.json` (uso de Claude Code vía ccusage) en tu LAN para el CYD ESP32.
Todo local: tu login y tus logs nunca salen de la PC.

## Requisitos
- Node v18+ (probado en v26). `npx ccusage@latest daily --json` debe funcionar.

## Uso
    cd ~/cyd-claude-monitor/bridge
    npm install
    npm start        # http://<tu-ip>:8787/data.json  (mDNS: claude-bridge.local)

Variables: `PORT` (8787), `POLL_SECONDS` (60), `TOKEN` (opcional → leer con `?k=TOKEN`).

## Como servicio (Arch, systemd --user)
    mkdir -p ~/.config/systemd/user
    cp systemd/cyd-claude-bridge.service ~/.config/systemd/user/
    systemctl --user daemon-reload
    systemctl --user enable --now cyd-claude-bridge
    loginctl enable-linger "$USER"   # que corra sin sesión abierta

## Módulo oficial best-effort
`src/official.js` devuelve `{available:false}` por defecto (el reset semanal/% no
tiene fuente pública estable). El widget de reset cae al bloque de 5h (real y local).
Si descubrís dónde Claude Code persiste el límite semanal, implementá `read()` ahí
(mantenelo en la PC) y el `data.json` completará `reset.weekly` y `limit` solos.

## Reconciliar fixtures con tu versión de ccusage
Si cambian los nombres de campo, regenerá:
    npx ccusage@latest daily --json   > test/fixtures/daily.json
    npx ccusage@latest blocks --json  > test/fixtures/blocks.json
    npx ccusage@latest session --json > test/fixtures/session.json
y ajustá el mapeo en `src/ccusage.js`. Corré `npm test`.
```

- [ ] **Step 3: Verificación**

Run: `cd ~/cyd-claude-monitor/bridge && npm test`
Expected: PASS (toda la suite).

- [ ] **Step 4: Commit**

```bash
cd ~/cyd-claude-monitor
git add bridge/systemd bridge/README.md
git commit -m "docs(bridge): systemd --user unit and README"
```

---

## Self-Review (cobertura del spec)

- §4 Bridge: ccusage (Tasks 2-3), oficial best-effort aislado (Task 4), `/data.json` + token (Task 6), mDNS (Task 7), arranque/servicio (Tasks 8-9). ✔️
- §7 Modelo de datos: `buildData` produce exactamente la forma de `data.json` (Task 5), validada en tests. ✔️
- §9 Reset automático: 5h confiable (Task 3) + semanal best-effort con fallback (Tasks 4-5). ✔️
- §12 Privacidad: solo números derivados servidos en la LAN; login se queda en la PC (Task 4 no-op + README). ✔️
- §13 Riesgos: oficial aislado/degradable (Task 4), mDNS con fallback a IP manual (Task 7 step 5). ✔️
- Consistencia de nombres: `parseUsage`, `activeBlockReset`, `sessionsToday`, `getOfficial`, `buildData`, `createServer`, `startMdns`/`mdnsAnswerFor`/`localIPv4`, `createApp`/`collect` — usados igual en todas las tasks. ✔️

**Fuera de este plan (van en el plan del firmware):** render en pantalla, web de config, gestor de WiFi/portal cautivo, imágenes/gifs, caché de último snapshot en el ESP32.
