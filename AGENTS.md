# Repository Guidelines

## Estructura del proyecto

- `bridge/` contiene el servicio Node.js ESM que ejecuta `ccusage`, agrega métricas y sirve `GET /data.json`. El código está en `bridge/src/`, las pruebas en `bridge/test/` y los JSON reales de referencia en `bridge/test/fixtures/`.
- `firmware/firmware.ino` coordina WiFi, NTP, consulta al bridge, caché en LittleFS y render. En `firmware/src/`, `model`, `format`, `layout`, `netpick` y `snapshot` mantienen lógica portable; `display`, `widgets`, `wifimgr`, `bridge`, `timekeeper` y `store` integran hardware y servicios ESP32.
- `firmware/data/` forma el contenido de LittleFS: `config.example.json` define bridge, redes y widgets; JPG/GIF son assets de pantalla. Compilar el sketch no implica subir esta imagen de datos.
- `firmware/test/host/` contiene pruebas C++ sin placa. Las decisiones y planes viven en `docs/superpowers/`.

## Comandos de desarrollo

```bash
cd bridge && npm install             # instala dependencias
cd bridge && npm test                # ejecuta node --test
cd bridge && npm start               # inicia el bridge en :8787
firmware/test/host/run.sh             # compila y ejecuta test_*.cpp
arduino-cli compile --fqbn esp32:esp32:esp32 firmware
arduino-cli upload -p /dev/ttyUSB0 --fqbn esp32:esp32:esp32 firmware
arduino-cli monitor -p /dev/ttyUSB0 -c baudrate=115200
```

## Estilo y nombres

Usa dos espacios en JavaScript, módulos ESM y APIs nativas cuando alcancen. El C++ portable debe compilar con C++17 y evitar dependencias Arduino. Mantén identificadores en inglés y documentación, comentarios, logs y mensajes de prueba en español. Nombra módulos en minúsculas y empareja `src/foo.cpp` con `test/host/test_foo.cpp`. No hay formatter o linter obligatorio: conserva el estilo circundante.

## Pruebas

El bridge usa `node:test`; el firmware usa el framework mínimo (`CHECK`, `CHECK_EQ`, `RUN_DONE`) de `framework.h`. No existe un porcentaje de cobertura exigido, pero cada cambio portable requiere casos de éxito, error y defaults. Para display, WiFi, GIF/JPG, NTP o LittleFS, además compila y verifica en la placa.

## Commits y pull requests

Sigue Conventional Commits con scope: `feat(fw):`, `fix(bridge):`, `docs:`. Añade `(host-tested)` o `(verified on device)` cuando corresponda. Cada PR debe resumir el cambio, enlazar el issue, indicar pruebas ejecutadas y destacar cambios de esquema/configuración. Adjunta foto, video corto o salida serial para comportamiento visible o dependiente del hardware.

## Seguridad y configuración

No confirmes tokens, credenciales WiFi, logs crudos ni `config.json` personal. Mantén valores ficticios en `config.example.json`; el token del bridge es opcional y debe probarse tanto autorizado como rechazado. No expongas el servicio fuera de una LAN confiable.
