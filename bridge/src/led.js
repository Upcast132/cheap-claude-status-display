// Subsistema LED de actividad ("el pensamiento"). Ver spec:
// docs/superpowers/specs/2026-07-20-led-actividad-design.md
//
// Piezas puras (testeables) + un controlador con estado que agrega el estado de
// varias sesiones, se auto-repone a idle y empuja los cambios al CYD.

const PRIORITY = { waiting: 3, thinking: 2, idle: 1 };

// Deriva el estado LED a partir del JSON de un hook de Claude Code.
// Devuelve 'thinking' | 'waiting' | 'error' | 'idle' | null (evento ignorado).
export function deriveState(event) {
  const name = event?.hook_event_name || event?.hookEventName || event?.event;
  switch (name) {
    case 'UserPromptSubmit':
    case 'PreToolUse':
      return 'thinking';
    case 'Notification':
      return 'waiting';
    case 'Stop':
    case 'SubagentStop':
      return 'idle';
    case 'PostToolUse':
      return toolFailed(event?.tool_response ?? event?.toolResponse) ? 'error' : 'thinking';
    default:
      return null;
  }
}

// Detección best-effort de fallo de tool desde tool_response. Conservadora: solo
// marca error ante una señal clara, para no encender rojo por falsos positivos.
function toolFailed(resp) {
  if (resp == null) return false;
  if (typeof resp === 'object') {
    if (resp.is_error === true || resp.isError === true) return true;
    if (resp.error) return true;
    if (resp.status === 'error') return true;
    if (typeof resp.interrupted === 'boolean' && resp.interrupted) return true;
  }
  return false;
}

// Estado agregado de todas las sesiones, por prioridad. Sin sesiones → 'idle'.
// 'error' no se almacena por sesión (es un flash transitorio, se reenvía aparte).
export function aggregate(sessions) {
  let best = 'idle';
  for (const s of sessions.values()) {
    if ((PRIORITY[s.state] || 0) > (PRIORITY[best] || 0)) best = s.state;
  }
  return best;
}

// Controlador con estado. `push(state)` se inyecta (HTTP real en producción, fake
// en tests). `now()` inyectable para testear el auto-idle. `idleMs`: sin eventos
// de una sesión por este tiempo → esa sesión pasa a idle.
export function createLedController({ push, idleMs = 30000, now = () => Date.now() } = {}) {
  const sessions = new Map();      // session_id → { state, lastEvent }
  let lastPushed = null;

  function pushIfChanged() {
    const agg = aggregate(sessions);
    if (agg !== lastPushed) {
      lastPushed = agg;
      push(agg);
    }
  }

  return {
    // Recibe un estado ya derivado (del helper de hook).
    onEvent(sessionId, state) {
      if (state === 'error') {
        push('error');            // flash one-shot; el firmware vuelve solo al fondo vigente
        return;
      }
      if (!(state in PRIORITY) || !sessionId) return;
      sessions.set(sessionId, { state, lastEvent: now() });
      pushIfChanged();
    },
    // Llamar periódicamente: reduce a idle las sesiones sin actividad reciente.
    tick() {
      const t = now();
      for (const [id, s] of sessions) {
        if (s.state !== 'idle' && t - s.lastEvent >= idleMs) {
          sessions.set(id, { state: 'idle', lastEvent: s.lastEvent });
        }
      }
      pushIfChanged();
    },
    currentState: () => lastPushed,
  };
}
