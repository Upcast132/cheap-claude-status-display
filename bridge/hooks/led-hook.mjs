#!/usr/bin/env node
// Helper de hook de Claude Code para el LED de actividad.
// Lee el JSON del evento por stdin, deriva el estado y lo manda al bridge (localhost).
// Falla SIEMPRE en silencio: nunca debe romper ni frenar el flujo de Claude Code.
import { deriveState } from '../src/led.js';

const PORT = process.env.PORT || 8787;

let raw = '';
process.stdin.on('data', (c) => { raw += c; });
process.stdin.on('end', async () => {
  try {
    const event = JSON.parse(raw || '{}');
    const state = deriveState(event);
    if (!state) return;
    const session_id = event.session_id || event.sessionId || 'default';
    await fetch(`http://127.0.0.1:${PORT}/hook`, {
      method: 'POST',
      headers: { 'content-type': 'application/json' },
      body: JSON.stringify({ session_id, state }),
      signal: AbortSignal.timeout(1500),
    }).catch(() => {});
  } catch { /* nunca romper el hook */ }
});
