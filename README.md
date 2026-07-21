# Cheap Claude Status Display

Monitor de uso de **Claude Code** en una pantalla barata **CYD** (Cheap Yellow
Display, ESP32-2432S024 · 240×320 · touch capacitivo). Un servicio en tu PC lee
tu consumo con [`ccusage`](https://github.com/ryoppippi/ccusage), lo agrega y lo
sirve en la LAN; la placa lo consulta y lo dibuja.

> **100% local.** Tu login de Claude y tus logs crudos nunca salen de la PC.
> La placa solo recibe números derivados. Nada público, sin nube.

```
~/.claude logs → bridge (ccusage) → data.json en la LAN → CYD (poll + snapshot + render)
```

## Componentes

| Carpeta | Qué es |
| --- | --- |
| [`bridge/`](bridge/) | Servicio Node.js (ESM, sin frameworks) que corre en la PC. Ejecuta `ccusage`, agrega los números y sirve `GET /data.json` en el puerto `8787` (mDNS `claude-bridge.local`). Setup y detalles en [`bridge/README.md`](bridge/README.md). |
| [`firmware/`](firmware/) | Sketch Arduino para el ESP32: poll del bridge, caché del último snapshot en LittleFS y render de widgets configurables por web. Flasheo y detalles en [`firmware/README.md`](firmware/README.md). |
| [`docs/`](docs/) | Especificaciones de diseño y planes de implementación. |

## Qué muestra

- Tokens del día y de la semana, coste diario, sesiones de hoy.
- Countdown de reset: prioriza el reset semanal oficial y cae al bloque de 5 h
  de `ccusage` cuando no hay dato oficial (nunca inventa el semanal).
- LED RGB de actividad de Claude (`thinking` / `waiting` / `error` / `idle`),
  empujado por hooks del bridge.
- Fuera de la LAN, conserva el último snapshot y muestra "actualizado hace X".

Los widgets (posición, tamaño, JPG/GIF de fondo, redes WiFi) se editan desde un
formulario web servido por la propia placa.

## Arranque rápido

**Bridge** (PC, Node ≥18):

```bash
cd bridge
npm install
npm start          # http://<tu-ip>:8787/data.json  (mDNS: claude-bridge.local)
```

**Firmware** (placa ESP32 con `arduino-cli` + core `esp32:esp32`):

```bash
arduino-cli compile --fqbn esp32:esp32:esp32 firmware
arduino-cli upload -p /dev/ttyUSB0 --fqbn esp32:esp32:esp32 firmware
```

En el primer arranque, si no encuentra una red conocida, la placa levanta el
portal cautivo `CYD-Claude` para configurar WiFi y el host del bridge. Los pasos
completos de particiones, imagen LittleFS y flasheo verificado están en
[`firmware/README.md`](firmware/README.md).

## Desarrollo y tests

```bash
cd bridge && npm test          # node --test (bridge)
firmware/test/host/run.sh      # compila y corre los tests de host del firmware (sin placa)
```

La lógica pura del firmware (parseo, formato, layout, selección de red, frescura
del snapshot) vive en `firmware/src/` como C++ portable y se testea en host con
g++; el código que toca hardware vive en `display.*` y el `.ino`.

Convenciones del repo en [`AGENTS.md`](AGENTS.md) / [`CLAUDE.md`](CLAUDE.md):
docs, comentarios y mensajes en español; identificadores en inglés; Conventional
Commits con scope (`feat(fw):`, `fix(bridge):`).

## Hardware

Placa CYD ESP32-2432S024 (variante **capacitiva**: controlador LCD ILI9341
240×320 y touch CST820). El pinout efectivo y las notas de la unidad probada
están documentados en [`firmware/README.md`](firmware/README.md#hardware-observado).

## Licencia

[MIT](LICENSE).
