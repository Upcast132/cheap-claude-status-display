# CYD Claude Monitor (firmware)

Firmware para una placa ESP32-2432S024 que consulta el bridge en la LAN y
renderiza sus métricas en una pantalla 240×320. El proyecto usa una partición
sin OTA para reservar casi 2 MiB para la aplicación y casi 2 MiB para LittleFS.

## Requisitos

- `arduino-cli` y el core `esp32:esp32` (probado con el core 3.3.10).
- Las librerías Arduino `LovyanGFX`, `ESP Async WebServer`, `Async TCP`,
  `ArduinoJson`, `AnimatedGIF` y `TJpg_Decoder`.
- `mklittlefs` (incluido en las herramientas del core ESP32) y `esptool.py`.
- Una red WiFi de confianza; el bridge no debe exponerse a Internet.

Instalación inicial de herramientas:

```bash
arduino-cli core update-index
arduino-cli core install esp32:esp32
arduino-cli lib install "LovyanGFX" "ESP Async WebServer" "Async TCP" \
  "ArduinoJson" "AnimatedGIF" "TJpg_Decoder"
```

## Partición y compilación

`partitions/no_ota_4mb.csv` contiene `nvs` en `0x9000/0x5000`, `phy_init` en
`0xe000/0x1000`, `factory` en `0x10000/0x1F0000`, `spiffs` en
`0x200000/0x1F0000` y `coredump` en `0x3F0000/0x10000`. El archivo efectivo
`firmware/partitions.csv` es una copia idéntica: el core ESP32 3.3.10 lo busca
en la raíz cuando `PartitionScheme=custom` está seleccionado.

El comando reproducible no usa `build.partitions` (esa propiedad puede ser
ignorada por `custom`):

```bash
cd cyd-claude-monitor
rm -rf /tmp/cyd-fw-build
arduino-cli compile \
  --fqbn esp32:esp32:esp32:PartitionScheme=custom,FlashSize=4M \
  --build-path /tmp/cyd-fw-build firmware
APP=/tmp/cyd-fw-build/firmware.ino.bin
test "$(stat -c %s "$APP")" -lt $((0x1F0000))
grep -E 'factory|spiffs|coredump' /tmp/cyd-fw-build/partitions.csv
```

La comprobación final evita cargar una aplicación que no quepa en el slot
`factory` de `0x1F0000` bytes.

## Imagen LittleFS y flasheo

La imagen se genera con el mismo tamaño y parámetros de la partición `spiffs`.
La carpeta `data/` distribuible contiene `config.default.json`, no un
`config.json` personal:

```bash
cd cyd-claude-monitor/firmware
MKLFS=$(find "$HOME/.arduino15" -name mklittlefs -type f | head -1)
rm -rf /tmp/cyd-littlefs-data
mkdir -p /tmp/cyd-littlefs-data
find data -mindepth 1 -maxdepth 1 ! -name config.json \
  -exec cp -a {} /tmp/cyd-littlefs-data/ \;
"$MKLFS" -c /tmp/cyd-littlefs-data -b 4096 -p 256 -s 0x1F0000 /tmp/cyd-littlefs.bin
test "$(stat -c %s /tmp/cyd-littlefs.bin)" -eq $((0x1F0000))
esptool.py --chip esp32 -p /dev/ttyUSB0 write_flash 0x10000 \
  /tmp/cyd-fw-build/firmware.ino.bin 0x200000 /tmp/cyd-littlefs.bin
esptool.py --chip esp32 -p /dev/ttyUSB0 verify_flash \
  0x10000 /tmp/cyd-fw-build/firmware.ino.bin \
  0x200000 /tmp/cyd-littlefs.bin
```

No se imprime ni se incluye el contenido, hash o credenciales de un
`config.json` personal. Para una prueba temporal de una unidad ya provisionada
se puede conservar ese archivo como entrada opaca y restaurarlo desde la vista
redactada de `/api/config`; una imagen redistribuible siempre lo excluye.

## Provisionamiento y uso

En el primer arranque el firmware busca la configuración en este orden:
`/config.json` (provisionada), `/config.default.json` y
`/config.example.json`. El default apunta a `claude-bridge.local:8787`, hace
poll cada 60 segundos y no contiene redes WiFi ni secretos.

Si no puede conectar una red conocida, levanta el AP/portal cautivo
`CYD-Claude`. Después de asociar el dispositivo, abre `http://cyd-claude.local/`
si el mDNS está disponible o usa la IP que devuelve `/api/status`. La interfaz
v1 es un editor por formulario: permite agregar, ocultar, borrar y cambiar
`x/y/w/h` de widgets, asignar JPG/GIF y guardar; no implementa drag-and-drop
sobre el lienzo.

Los JPEG subidos deben usar codificación baseline y medir como máximo 320×240;
el servidor inspecciona su cabecera en streaming y rechaza con HTTP 422 los
progresivos, inválidos, sobredimensionados u otras codificaciones, antes de
publicarlos. Los assets válidos se sirven tanto por `/api/asset?name=...` como
por su ruta directa (`/foto.jpg` o `/animacion.gif`) para la previsualización.
Los GIF se reproducen sin bloquear el loop y respetan el delay propio de cada
frame; si el archivo no declara uno, se usa un fallback de 100 ms. La paleta se
entrega a LovyanGFX como RGB565 nativo y `disposal=2` restaura el fondo real de
la pantalla, evitando recuadros de color por byte-order o transparencia.

El widget `uso_semanal` usa `limit.weekly_pct` cuando el bridge dispone del
porcentaje oficial. Si ese dato no está disponible, la barra avanza con
`weekly.tokens / options.max_tokens`; la escala por defecto es 100.000.000 de
tokens y puede ajustarse desde el editor web. Es una escala visual, no una
cuota oficial del plan.

Los widgets `reset_diario` y `reset_semanal` son independientes en la pantalla
y en el editor web, pero comparten tamaño inicial, color, tipografía y formato.
El primero toma `reset.block5h` y el segundo `reset.weekly`; si una fuente no
está disponible, su widget muestra `—` sin inventar una fecha. Una configuración
anterior con `reset_countdown` se expande automáticamente a ambos widgets al
cargarla y se normaliza al guardarla desde la web.

Para apuntar a otra máquina, usa el formulario de bridge o un `POST /api/config`
con `host` mDNS o `ip` literal. El token es opcional y solo debe usarse en una
LAN confiable (el transporte actual es HTTP local, no HTTPS).

## API disponible

Rutas de F12: `GET /`, `GET /api/status`, `GET /api/config`, `POST /api/config`
y `GET /api/data`. El LED de actividad recibe `POST /api/led` con
`{"state":"thinking|waiting|error|idle"}`; un estado desconocido responde 400
sin modificar el LED. Rutas de F14: `GET /api/assets`, `GET/POST/DELETE
/api/asset`, `GET /<asset.jpg|gif>`, `GET /api/wifi/scan`, `POST /api/wifi` y
`DELETE /api/wifi`.
Las respuestas de configuración son redactadas: token del bridge y claves WiFi
no se devuelven.

El último `data.json` válido se guarda como snapshot en LittleFS. Si el bridge
queda fuera de línea, la pantalla conserva ese snapshot y el widget
`ultima_actualizacion` muestra una antigüedad creciente; al volver el bridge,
el siguiente poll lo reemplaza.

## Hardware observado

Aunque algunas referencias llaman a este modelo ST7789, la unidad probada es
un **ILI9341 240×320** con rotación horizontal. La configuración efectiva en
`src/display.cpp` usa:

| función | GPIO |
| --- | ---: |
| SPI SCLK / MOSI / MISO | 14 / 13 / 12 |
| LCD DC / CS | 2 / 15 |
| backlight PWM | 27 |
| CST820 SDA / SCL / INT / RST | 33 / 32 / 21 / 25 |
| LED RGB R / G / B (common-anode) | 4 / 16 / 17 |

El LED usa PWM invertido porque cada canal se apaga en `HIGH`. `thinking` pulsa
en cian, `waiting` queda ámbar, `error` parpadea rojo durante tres segundos sin
reemplazar el estado de fondo e `idle` lo apaga. La animación corre en una tarea
local y no se detiene durante una consulta HTTP al bridge. El pinout se contrastó
con la [definición de placa ESP32-2432S024C](https://github.com/rzeldent/platformio-espressif32-sunton/blob/main/esp32-2432S024C.json)
y la inversión con el [driver de referencia](https://github.com/rzeldent/esp32-smartdisplay/blob/master/src/esp32_smartdisplay.c).

La referencia de documentos de la variante es
[`jpduhen/CYD_2.4inch_ESP32-2432S024`](https://github.com/jpduhen/CYD_2.4inch_ESP32-2432S024).
Ese repositorio describe principalmente la variante resistiva; esta unidad es
la variante capacitiva y requiere el ajuste ILI9341/CST820 anterior. El CST820
queda configurado, pero no fue observado ni respondió por I²C en esta unidad.

No se declara observación visual de frames GIF ni del LCD cuando no hay cámara;
la evidencia correspondiente se limita a serial, API y persistencia de la
asignación.

## Verificación end-to-end

Con el bridge Claude-only de referencia (`916c70c`), se esperan aproximadamente
`Fable 5`, daily `7.9M`, weekly `61M` y `sessions_today` `4`. La comprobación
debe cubrir conexión/fetch, los endpoints anteriores, edición de layout,
subida/asignación de GIF y alta de WiFi. Para comprobar el modo offline se
solicita explícitamente la detención temporal del bridge en
`.superpowers/sdd/coord-from-codex.md`; nunca se detiene desde este firmware.
