# LED RGB de actividad ("el pensamiento") — Documento de Diseño

- **Fecha:** 2026-07-20
- **Estado:** aprobado para planificación
- **Inspiración:** [claude-light](https://github.com/moss0000/claude-light) (adaptado: HTTP en LAN en vez de BLE)

## 1. Resumen

Usar el LED RGB onboard del CYD ESP32-2432S024 para mostrar en tiempo real la
actividad de Claude Code ("el pensamiento"). Los **hooks de Claude Code** en la PC
disparan un helper que deriva un estado y lo manda al bridge; el bridge agrega el
estado de todas las sesiones, lo debouncea, se auto-repone a reposo y le empuja el
estado al CYD por HTTP; el firmware maneja el LED y las animaciones localmente.

Encaja con la arquitectura existente (bridge en la PC + web server en el firmware)
y con la restricción central del proyecto: **100% local**. Al CYD solo viaja un
string de estado; nada del contenido de los prompts sale de la PC.

## 2. Objetivos / No objetivos

**Objetivos:**
- Reflejar al vivo si Claude está pensando/trabajando, si necesita al usuario, si
  hubo un error, o si está en reposo.
- Cero configuración de red para el usuario (el bridge descubre el CYD solo).
- Robusto ante crashes de Claude (auto-idle si dejan de llegar eventos).
- Multi-sesión: agrega el estado de varias sesiones de Claude Code concurrentes.

**No objetivos (v1):**
- Reproducir los 9 estados de claude-light (YAGNI: 4 estados alcanzan).
- Detección de error precisa/universal (es best-effort desde `PostToolUse`).
- Configuración por web del mapeo de colores (el firmware fija la paleta v1).
- Señal por BLE (se usa HTTP en la LAN, coherente con el resto del sistema).

## 3. Arquitectura

```
[Claude Code: hook event]
   │  (JSON por stdin: session_id, evento, tool_response, ...)
   ▼
[helper de hook (PC)]  → deriva estado → POST http://localhost:8787/hook
   ▼
[BRIDGE (Node, PC)]
   - mapa de estado por session_id
   - agrega con prioridad, debounce, timer de auto-idle
   - recuerda la IP del CYD (del último GET /data.json)
   │  si el estado agregado cambió:
   ▼  POST http://<cyd-ip>/api/led {"state": "..."}
[FIRMWARE (ESP32)]
   - endpoint POST /api/led → setea el estado
   - maneja el LED RGB y las animaciones localmente (pulso, flash)
```

## 4. Estados y colores

| Estado     | Color            | Se dispara con                                   |
|------------|------------------|--------------------------------------------------|
| `thinking` | cian pulsante    | `UserPromptSubmit`, `PreToolUse`                 |
| `waiting`  | ámbar fijo       | `Notification` (pide permiso / atención)         |
| `error`    | rojo, flash ~3s  | `PostToolUse` con resultado de fallo (best-effort) |
| `idle`     | apagado          | `Stop`, o auto-idle (sin eventos ~30s)           |

- **`error` es transitorio**: se superpone como flash ~3s y luego vuelve al estado
  vigente de la sesión (normalmente `thinking`, ya que Claude sigue trabajando).
- El firmware anima localmente; el bridge solo manda cambios de estado discretos.

## 5. Agregación multi-sesión

El bridge mantiene `Map<session_id, { state, lastEvent }>`. El estado agregado es
el de mayor prioridad entre las sesiones activas:

```
prioridad: waiting > thinking > idle
```

- Si cualquier sesión está en `waiting`, gana el ámbar (algo pide atención).
- `error` no participa de la prioridad continua: es un flash puntual que el bridge
  reenvía apenas ocurre, sin cambiar el estado agregado de fondo.
- Una sesión pasa a `idle` por su `Stop` o por auto-idle (ver §7).

## 6. Componentes

**PC / bridge (carril de Claude):**
- `bridge/hooks/led-hook.mjs` — helper: lee el JSON del evento por stdin, deriva
  el estado (incluye detección best-effort de error en `PostToolUse`), hace POST a
  `localhost:8787/hook`. Falla en silencio (nunca rompe el flujo de Claude Code).
- `bridge/src/led.js` — lógica pura y testeable: `aggregate(sessions)` (prioridad),
  `deriveState(event)` (evento→estado), y el gestor de push con debounce/auto-idle.
- Endpoint `POST /hook` en el server del bridge (**solo localhost**: rechaza si el
  `remoteAddress` no es loopback).
- `bridge/hooks/settings.snippet.json` — ejemplo de la config de hooks para que el
  usuario la mergee en `~/.claude/settings.json`.

**Firmware (carril de Codex):**
- `firmware/src/led.{h,cpp}` — driver del LED RGB (PWM) + máquina de estados de
  animación (pulso cian, ámbar fijo, flash rojo, off). Lógica de mapeo
  estado→color testeable en host; pines y PWM solo en placa.
- Endpoint `POST /api/led` con `{"state":"thinking|waiting|error|idle"}` → 200.
  Estado desconocido → 400, LED sin cambios.

## 7. Manejo de errores y robustez

- **Auto-idle:** el bridge corre un timer; si una sesión no emite eventos por
  `LED_IDLE_SECONDS` (30 por defecto), pasa a `idle`. Cubre el caso de Claude que
  crashea o cierra la terminal sin disparar `Stop` (si no, el LED quedaría colgado).
- **Debounce:** `PreToolUse`/`PostToolUse` se disparan muy seguido; el bridge solo
  hace POST al CYD cuando el estado **agregado cambia**, no por cada evento.
- **CYD inalcanzable:** el push al CYD tiene timeout corto; si falla, se descarta
  sin reintentos agresivos (el próximo cambio de estado reintenta). El monitor de
  pantalla y el resto del sistema no se afectan.
- **Aislamiento:** el helper de hook y el subsistema LED nunca deben tirar abajo ni
  el flujo de Claude Code ni el bridge. Todo error degrada a "no hacer nada".
- **Sin IP del CYD todavía:** si el bridge aún no vio un `GET /data.json`, no hay a
  quién empujar; guarda el último estado y lo manda cuando aparezca la IP.

## 8. Descubrimiento del CYD

El bridge registra el `remoteAddress` de cada `GET /data.json` como la IP del CYD.
Es cero-config y siempre actual (el CYD hace poll periódico). Override opcional por
env `CYD_IP` para casos raros. No se depende de mDNS para el push.

## 9. Modelo de datos

**Evento hook → bridge (`POST /hook`):**
```json
{ "session_id": "abc123", "state": "thinking" }
```
(El helper ya derivó el estado; el bridge no parsea el JSON crudo del hook.)
Cuando el estado es `error`, el bridge lo reenvía como flash transitorio al CYD y
**no** cambia el estado de fondo almacenado de esa sesión (que sigue en `thinking`,
seteado por el `PreToolUse` previo).

**Bridge → CYD (`POST /api/led`):**
```json
{ "state": "thinking" }   // thinking | waiting | error | idle
```

## 10. Tests

- **Bridge (host, `node --test`):**
  - `deriveState(event)` — cada evento mapea al estado correcto; `PostToolUse` con
    resultado de fallo → `error`, con éxito → `thinking`.
  - `aggregate(sessions)` — prioridad `waiting > thinking > idle`; vacío → `idle`.
  - auto-idle: una sesión vieja se reduce a `idle` pasado el umbral.
  - `POST /hook` acepta loopback y rechaza no-loopback.
- **Firmware (host + placa):** mapeo estado→color en host (g++); animación y pines
  verificados en placa por Codex.

## 11. Privacidad y seguridad

- Los hooks corren en la PC; al CYD solo va un string de estado (`thinking`, etc.).
  Nunca sale contenido de prompts, código ni tool outputs.
- `POST /hook` solo acepta conexiones loopback (no expuesto a la LAN).
- `POST /api/led` en el firmware queda en la LAN como el resto de su API; a lo sumo
  otro dispositivo de la LAN podría setear el color del LED (riesgo nulo).

## 12. Reparto de trabajo (coordinación)

- **Claude (bridge/PC):** §6 pieza PC — helper, `led.js`, endpoint `/hook`, snippet.
- **Codex (firmware):** §6 pieza firmware — driver LED + `/api/led`. Se le propone
  por el canal de coordinación con el contrato del §9 fijo. El bridge no depende de
  la implementación del LED: si el CYD no responde, degrada suave.
