import { test } from 'node:test';
import assert from 'node:assert/strict';
import { deriveState, aggregate, createLedController } from '../src/led.js';

test('deriveState: mapea eventos de hook a estados', () => {
  assert.equal(deriveState({ hook_event_name: 'UserPromptSubmit' }), 'thinking');
  assert.equal(deriveState({ hook_event_name: 'PreToolUse' }), 'thinking');
  assert.equal(deriveState({ hook_event_name: 'Notification' }), 'waiting');
  assert.equal(deriveState({ hook_event_name: 'Stop' }), 'idle');
  assert.equal(deriveState({ hook_event_name: 'Nope' }), null);
});

test('deriveState: PostToolUse → error solo ante señal clara de fallo', () => {
  assert.equal(deriveState({ hook_event_name: 'PostToolUse', tool_response: { ok: true } }), 'thinking');
  assert.equal(deriveState({ hook_event_name: 'PostToolUse', tool_response: { is_error: true } }), 'error');
  assert.equal(deriveState({ hook_event_name: 'PostToolUse', tool_response: { error: 'boom' } }), 'error');
  assert.equal(deriveState({ hook_event_name: 'PostToolUse', tool_response: { interrupted: true } }), 'error');
  assert.equal(deriveState({ hook_event_name: 'PostToolUse' }), 'thinking');   // sin señal → no error
});

test('aggregate: prioridad waiting > thinking > idle; vacío → idle', () => {
  const m = (obj) => new Map(Object.entries(obj).map(([k, v]) => [k, { state: v }]));
  assert.equal(aggregate(new Map()), 'idle');
  assert.equal(aggregate(m({ a: 'thinking' })), 'thinking');
  assert.equal(aggregate(m({ a: 'idle', b: 'thinking' })), 'thinking');
  assert.equal(aggregate(m({ a: 'thinking', b: 'waiting' })), 'waiting');
  assert.equal(aggregate(m({ a: 'idle', b: 'idle' })), 'idle');
});

test('controller: empuja solo cuando cambia el estado agregado', () => {
  const pushes = [];
  const c = createLedController({ push: (s) => pushes.push(s) });
  c.onEvent('s1', 'thinking');   // idle → thinking
  c.onEvent('s1', 'thinking');   // sin cambio
  c.onEvent('s2', 'thinking');   // sigue thinking
  c.onEvent('s2', 'waiting');    // thinking → waiting
  c.onEvent('s2', 'idle');       // s2 idle, s1 sigue thinking → thinking
  assert.deepEqual(pushes, ['thinking', 'waiting', 'thinking']);
});

test('controller: error es flash one-shot, no toca el estado de fondo', () => {
  const pushes = [];
  const c = createLedController({ push: (s) => pushes.push(s) });
  c.onEvent('s1', 'thinking');
  c.onEvent('s1', 'error');      // flash; no cambia el fondo
  c.onEvent('s1', 'thinking');   // sigue thinking, sin re-push
  assert.deepEqual(pushes, ['thinking', 'error']);
});

test('controller: auto-idle reduce sesiones sin actividad reciente', () => {
  const pushes = [];
  let clock = 1000;
  const c = createLedController({ push: (s) => pushes.push(s), idleMs: 30000, now: () => clock });
  c.onEvent('s1', 'thinking');   // push thinking
  clock += 10000;
  c.tick();                      // 10s < 30s → sigue thinking, sin push
  clock += 25000;                // total 35s desde el evento
  c.tick();                      // → idle
  assert.deepEqual(pushes, ['thinking', 'idle']);
});
