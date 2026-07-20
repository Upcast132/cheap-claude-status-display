# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Qué es

Monitor de uso de Claude Code en una pantalla CYD ESP32-2432S024 (ST7789 320×240, touch CST820). Dos componentes:

- **`bridge/`** — servicio Node (sin frameworks) que corre en la PC: ejecuta `ccusage` CLI (`daily`/`blocks`/`session --json`), agrega los números y sirve `GET /data.json` en la LAN (puerto 8787, mDNS `claude-bridge.local`).
- **`firmware/`** — sketch Arduino para el ESP32: poll de `data.json`, caché del último snapshot en LittleFS, render de widgets configurables por web.

Restricción central de diseño: **100% local**. El login de Claude y los logs crudos nunca salen de la PC; el ESP32 solo recibe números derivados. Nada público, sin nube.

Diseño y planes completos en `docs/superpowers/specs/` y `docs/superpowers/plans/`.

## Comandos

### Bridge (Node ≥18, ESM, sin deps salvo `multicast-dns`)

```bash
cd bridge
npm test                          # node --test (todos)
node --test test/aggregate.test.js   # un solo archivo de test
npm start                         # sirve http://<ip>:8787/data.json
```

Env vars: `PORT`, `POLL_SECONDS`, `TOKEN` (auth opcional vía `?k=TOKEN`). Los fixtures en `bridge/test/fixtures/` son salidas reales de `ccusage`; si ccusage cambia campos, regenerarlos con `npx ccusage@latest <cmd> --json` y ajustar el mapeo en `src/ccusage.js`.

### Firmware — tests de host (sin hardware)

```bash
firmware/test/host/run.sh         # compila con g++ y corre todos los test_*.cpp
```

`run.sh` empareja cada `test/host/test_X.cpp` con `firmware/src/X.cpp` automáticamente. Para correr uno solo, compilar a mano con el mismo patrón del script (`g++ -I ../../src -I lib -std=c++17 test_X.cpp ../../src/X.cpp`). `test/host/lib/ArduinoJson.h` es el ArduinoJson real (single-header) para que el parseo en host sea idéntico al del ESP32. Framework de asserts mínimo en `framework.h` (`CHECK`, `CHECK_EQ`, `RUN_DONE`).

### Firmware — compilar/flashear (hardware real)

```bash
arduino-cli compile --fqbn esp32:esp32:esp32 firmware
arduino-cli upload -p /dev/ttyUSB0 --fqbn esp32:esp32:esp32 firmware
arduino-cli monitor -p /dev/ttyUSB0 -c baudrate=115200
```

## Arquitectura

### Flujo de datos

```
~/.claude logs → bridge (ccusage + official best-effort) → data.json en LAN → ESP32 (poll + snapshot en LittleFS + render)
```

### Bridge (`bridge/src/`)

- `index.js` — `collect()` corre los 3 subcomandos de ccusage en paralelo y arma el JSON; `createApp()` mantiene la caché con refresh periódico (si un refresh falla, conserva el último valor).
- `ccusage.js` — mapeo de la salida JSON de ccusage a números derivados.
- `official.js` — módulo **best-effort aislado** para el límite/reset semanal (endpoint no documentado de Anthropic). Por defecto devuelve `{available:false}`; todo el sistema debe seguir funcionando cuando falla. No romper ese aislamiento.
- `aggregate.js` — construye el esquema final de `data.json` (esquema en §7 del design doc).
- `server.js` / `mdns.js` — HTTP nativo + anuncio mDNS.

### Firmware (`firmware/`)

Patrón clave: **lógica pura en `firmware/src/` como .cpp/.h portables (sin dependencias de Arduino), testeada en host con g++**; el código que toca hardware (LovyanGFX, WiFi, LittleFS) vive en `display.*` y el `.ino`. Al agregar lógica nueva (parseo, formato, layout, selección de red, frescura de snapshot), va en `src/` con su `test/host/test_*.cpp` — los commits marcan esto como "(host-tested)".

- `model.*` — `ClaudeData` + parseo de `data.json` (ArduinoJson).
- `format.*` — formato de tokens, countdowns, tiempos relativos ("hace X").
- `layout.*` — parseo de la config de widgets + validación de bounds (pantalla 320×240).
- `netpick.*` — elección de la mejor red conocida por RSSI en un escaneo.
- `snapshot.*` — edad/frescura del snapshot cacheado.
- `display.*` — init de LovyanGFX para ST7789 + touch CST820 (solo hardware, no testeable en host).

Decisiones que el firmware debe respetar (del design doc): sin OTA ni SD (solo LittleFS), renderer propio de widgets (no LVGL), reset countdown automático con preferencia semanal → fallback al bloque de 5h de ccusage (nunca inventar el semanal si `available:false`), fuera de la LAN se muestra el último snapshot con "actualizado hace X".

## Convenciones

- Docs, comentarios, strings de log y mensajes de test en español; identificadores de código en inglés.
- Commits: conventional commits con scope (`feat(fw):`, `feat(bridge):`); sufijo "(host-tested)" cuando la lógica tiene test de host.
