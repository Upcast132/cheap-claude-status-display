# CYD Claude Monitor — Documento de Diseño

- **Fecha:** 2026-06-14
- **Estado:** aprobado para planificación
- **Hardware:** CYD ESP32-2432S024 (2.4", ST7789 240×320, touch capacitivo **CST820**, sin SD → solo LittleFS)

## 1. Resumen

Monitor de uso de Claude en una pantalla CYD ESP32-2432S024. Muestra uso diario/semanal, modelo más usado y otros datos, con una pantalla **totalmente configurable por web** (mostrar/ocultar/posicionar widgets, subir imágenes/gifs, cuenta regresiva de reset) y un **gestor de WiFi** para usarlo en cualquier red. Arquitectura **100% local**: el login y los logs crudos nunca salen de la PC; el ESP32 solo recibe números derivados.

## 2. Objetivos / No objetivos

**Objetivos:**
- Mostrar en pantalla: uso diario y semanal (tokens), modelo más usado, sesiones, costo equivalente, cuenta regresiva de reset, reloj, "última actualización".
- Configuración por web: agregar/quitar/mover/redimensionar widgets; subir gifs/imágenes a una zona de la pantalla; ajustes (brillo, tema, dirección del bridge).
- Gestor de WiFi: varias redes + portal cautivo para elegir/añadir red fuera de casa.
- Reset **automático** (sin configurar a mano), tomado de los datos de Claude Code.
- 100% local: sin nube, sin exponer nada público; login y datos crudos solo en la PC.

**No objetivos (fuera de alcance v1):**
- OTA (se flashea por USB con arduino-cli).
- Tarjeta SD (solo LittleFS).
- Edición del layout desde el touch (la config es por web; el touch queda para interacciones simples).
- Factura real de la suscripción (el costo es equivalente-API, no la facturación real).
- Uso de claude.ai web/app (solo Claude Code de esta PC).
- Datos en vivo fuera de casa (fuera de la LAN se muestra el último snapshot).

## 3. Arquitectura

```
[PC: ~/.claude logs + login]
        │
        ▼
[Bridge (Node): ccusage + oficial best-effort]
        │  sirve JSON en la LAN, mDNS: claude-bridge.local
        ▼
[ESP32 CYD: poll + caché último snapshot + render widgets + web config + gestor wifi]
        ▼
   pantalla 320×240
```

**Modo de red (decisión: 100% LAN + último snapshot):**
- En casa / en una LAN donde está la PC: el ESP32 descubre el bridge por mDNS (o IP manual), hace poll y refresca en vivo.
- Fuera de esa LAN: muestra el último snapshot cacheado con "actualizado hace X". No actualiza hasta volver a una red con el bridge.
- Justificación: mantiene el sistema 100% local (nada público, login y datos crudos solo en la PC). Para un monitor de uso, los números solo cambian cuando usás Claude en la PC, así que el último snapshot es suficiente fuera de casa.

## 4. Componente: Bridge (Node)

- **Runtime:** Node (v26 ya instalado). Sin frameworks pesados.
- **Fuente rica (confiable):** ejecuta `ccusage` con salida `--json` para derivar de los logs locales: tokens hoy/semana, desglose por modelo (→ modelo más usado), nº de sesiones, costo equivalente. También `ccusage blocks --json` para el bloque de 5h activo y su hora de fin (reset de bloque).
- **Módulo "oficial best-effort" (aislado):** reutiliza el login ya presente en la PC (token OAuth que usa Claude Code) para intentar leer el % de límite semanal y su hora de reset. Es un endpoint **no documentado** → puede dejar de funcionar con updates de Claude. Está aislado tras una interfaz: si falla, devuelve `available:false` y el resto del sistema sigue.
- **Salida:** `GET /data.json` (esquema en §7) servido en la LAN. Se anuncia por **mDNS** como `claude-bridge.local`. Opcional: token simple `?k=...` para que solo tu ESP32 lea.
- **Privacidad:** nunca expone el token ni los logs crudos; solo números derivados. Nada sale de la PC ni se publica.
- **Arranque:** corre como servicio del usuario; se documenta cómo dejarlo activo (p.ej. unidad `systemd --user` en Arch).

## 5. Componente: Firmware ESP32 (CYD)

- **Gráficos:** LovyanGFX configurado para ST7789 240×320 + touch capacitivo CST820 (I2C).
- **Render por widgets dirigido por JSON:** lee `config.json` de LittleFS; para cada widget `{tipo,x,y,w,h,opciones}` dibuja el dato correspondiente del último `data.json`. Renderer propio liviano (no LVGL) — más simple para un dashboard configurado por web.
- **Ciclo:** conecta WiFi → resuelve bridge (mDNS o IP) → `GET /data.json` cada `poll_seconds` → guarda snapshot en LittleFS → re-render. Si el GET falla, mantiene el último snapshot y marca "hace X".
- **Hora:** NTP (cuando hay internet) para reloj y cuenta regresiva. Sin NTP, usa la última hora conocida + `millis()`.
- **Web server:** ESPAsyncWebServer sirve la web de config (archivos en LittleFS) + endpoints API.
- **WiFi:** ver §8.

## 6. Componente: Web de configuración

Servida por el ESP32 desde LittleFS (página única liviana, JS/CSS inline, gzip para ahorrar flash).

**Secciones:**
- **Layout:** lienzo 320×240; arrastrar/posicionar/redimensionar/ocultar widgets; agregar widgets desde una paleta.
- **Imágenes:** subir imagen/gif a LittleFS; muestra espacio libre y rechaza si no entra; asigna a un widget imagen/gif.
- **WiFi:** lista de redes guardadas; escanear; añadir/eliminar; elegir.
- **Ajustes:** brillo, tema, rotación, dirección del bridge (mDNS o IP + puerto + token), `poll_seconds`, preferencia de reset.

**Endpoints (API):**
- `GET /api/config`, `POST /api/config` (guarda `config.json`)
- `GET /api/data` (última caché para previsualizar)
- `POST /api/asset` (subir imagen/gif), `GET /api/assets`, `DELETE /api/asset`
- `GET /api/wifi/scan`, `POST /api/wifi` (añadir), `DELETE /api/wifi`, `POST /api/wifi/select`
- `GET /api/status` (espacio libre, versión, IP, etc.)

Tras guardar, el firmware re-renderiza al instante.

## 7. Modelo de datos

**`data.json` (bridge → ESP32):**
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

**`config.json` (en el ESP32, editable por web):**
```json
{
  "bridge": { "host": "claude-bridge.local", "ip": "", "port": 8787, "token": "", "poll_seconds": 60 },
  "display": { "brightness": 80, "theme": "dark", "rotation": 1 },
  "reset_widget": { "prefer": "weekly", "fallback": "block5h" },
  "widgets": [ { "id": "w1", "type": "uso_semanal", "x": 0, "y": 24, "w": 220, "h": 20, "options": {} } ],
  "wifi": [ { "ssid": "...", "pass": "..." } ],
  "assets": [ { "name": "gato.gif", "type": "gif", "w": 80, "h": 80, "bytes": 24000 } ]
}
```

**Tipos de widget:** `uso_diario`, `uso_semanal` (barra), `modelo_top`, `sesiones`, `costo`, `reset_countdown`, `reloj`, `texto`, `imagen`, `gif`, `ultima_actualizacion`.

## 8. WiFi y "fuera de casa"

- **Multi-red:** guarda varias `{ssid,pass}` en config. Al arrancar, escanea y conecta a la conocida con mejor señal.
- **Fallback portal cautivo:** si ninguna conecta en N seg, levanta AP `CYD-Claude` + DNS cautivo → el teléfono entra a la web completa para elegir/añadir red. Cubre "elegir a qué red conectarse fuera de casa".
- **Descubrimiento del bridge:** mDNS `claude-bridge.local`; si mDNS falla en algún router, fallback a IP manual (config).
- **Offline (decisión Opción 1):** si el bridge no está en la red actual, muestra el último snapshot con "actualizado hace X"; el reloj sigue por NTP/millis.

## 9. Reset automático

Decisión: el countdown es **automático**, derivado de los datos de Claude Code por el bridge. No se configura a mano.
- **Bloque de 5h:** lo da `ccusage` (`blocks`) de forma local y confiable → **siempre disponible**.
- **Límite semanal:** lo intenta el módulo oficial best-effort → **puede no estar disponible**.
- El widget `reset_countdown` muestra el que indique `reset_widget.prefer` (por defecto `"weekly"`) si `available`; si no, cae a `fallback` (`"block5h"`). Etiqueta cuál muestra (p.ej. "Semana" vs "5h"). **Honestidad:** si el oficial no está disponible, muestra el reset de 5h (real y local) en vez de inventar el semanal.

## 10. Imágenes / GIFs

- Sin SD → todo en LittleFS (espacio ajustado). JPG con **TJpg_Decoder**; GIF con **AnimatedGIF** (bitbank2); PNG opcional con PNGdec.
- Tamaños recomendados: ≤100×100, gifs de pocos frames. La web muestra espacio libre y bloquea subidas que no entren.
- Cada asset se referencia desde un widget `imagen`/`gif` con su posición.

## 11. Stack técnico

- **Bridge:** Node (v26), `ccusage` vía CLI `--json`. Servidor HTTP nativo (sin framework pesado). mDNS (p.ej. `multicast-dns`) para `claude-bridge.local`.
- **Firmware:** Arduino-ESP32 (compilado con **arduino-cli** ya instalado). Librerías: LovyanGFX, ESPAsyncWebServer + AsyncTCP, ArduinoJson, AnimatedGIF, TJpg_Decoder, (PNGdec opcional), DNSServer (captive), LittleFS.
- **Partición:** esquema **sin OTA** para maximizar LittleFS (app ~1.9 MB + LittleFS ~1.9 MB en flash de 4 MB típica; si la placa trae más flash, más espacio). Se flashea por USB con arduino-cli. (Se verifica el tamaño real de flash en implementación.)

## 12. Seguridad y privacidad

- **Login de Claude y logs crudos:** solo en la PC. El bridge expone únicamente números derivados, en la LAN, opcionalmente con token. Nada público, sin nube.
- **Módulo oficial best-effort:** aislado; si Anthropic cambia el endpoint, falla suave sin afectar lo demás. Posible fricción con los términos al usar el token fuera del cliente oficial → se asume uso personal y se mantiene en la PC.
- **Credenciales WiFi:** en LittleFS del ESP32 (flash volcable con esptool). Riesgo bajo: son solo claves WiFi, no el token de Claude. Se ofuscan, no se cifran fuertemente (sin secure boot, por simplicidad).

## 13. Riesgos y mitigaciones

- **Endpoint oficial no documentado** (límite/reset semanal) puede romperse → aislado + fallback a ccusage (5h); el monitor nunca se cae por esto.
- **LittleFS chico** → presupuesto de assets + indicador de espacio + tamaños chicos.
- **mDNS poco fiable** en algunos routers → fallback a IP manual.
- **Costo equivalente-API** (no factura real) → etiquetado como "equiv.".
- **Datos en vivo solo en la LAN de la PC** (por diseño) → fuera, último snapshot.

## 14. Estructura del repo (propuesta)

```
cyd-claude-monitor/
  bridge/            # servicio Node (ccusage + oficial best-effort + servidor JSON + mDNS)
  firmware/          # sketch Arduino (.ino + módulos)
    data/            # LittleFS: web de config + config.json + assets
  docs/superpowers/specs/2026-06-14-cyd-claude-monitor-design.md
```
