# Firmware ESP32 (CYD) — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Firmware para el CYD ESP32-2432S024 que muestra el `data.json` del bridge en widgets configurables por web, con gestor de WiFi (portal cautivo) y caché del último snapshot para verlo fuera de casa.

**Architecture:** Lógica pura (parseo de datos, formato, layout, elección de red, caché) en módulos `std::string`/`std::vector` + ArduinoJson — **testeables en el host con g++** y compilables igual en el ESP32. Las capas de hardware (LovyanGFX, ESPAsyncWebServer, WiFi, AnimatedGIF/TJpg) se verifican compilando + flasheando + observando. Render dirigido por `config.json`; sin OTA para maximizar LittleFS.

**Tech Stack:** Arduino-ESP32 (arduino-cli), LovyanGFX (ST7789 + touch capacitivo CST820), ESPAsyncWebServer + AsyncTCP, ArduinoJson, AnimatedGIF, TJpg_Decoder, LittleFS, DNSServer (captive), `mklittlefs` + esptool para la imagen de datos.

**Contrato de entrada (`data.json`)** — producido por el bridge (ver su plan §7).
**Hardware:** ST7789 240×320, touch **CST820** (I2C), 4 MB flash típica, **sin SD**.

**Estructura de archivos:**
```
cyd-claude-monitor/firmware/
  cyd-claude-monitor.ino     # setup()/loop() — wiring
  src/
    model.{h,cpp}            # ClaudeData + parseData (puro, host-test)
    format.{h,cpp}           # tokens / cuenta regresiva / "hace X" (puro)
    layout.{h,cpp}           # Widget + parseLayout + validación (puro)
    netpick.{h,cpp}          # elegir mejor red conocida del scan (puro)
    snapshot.{h,cpp}         # antigüedad/serialización del último snapshot (puro)
    display.{h,cpp}          # LovyanGFX (ST7789+CST820)
    widgets.{h,cpp}          # dibujar cada tipo de widget
    wifimgr.{h,cpp}          # conectar conocidas / AP + portal cautivo
    bridge.{h,cpp}           # resolver mDNS/IP + GET /data.json
    webui.{h,cpp}            # ESPAsyncWebServer: config/data/asset/wifi/status
    timekeeper.{h,cpp}       # NTP + now()
    store.{h,cpp}            # LittleFS: cargar/guardar config + snapshot + assets
  data/                      # imagen LittleFS
    index.html               # web de config
    config.default.json
  test/host/
    lib/ArduinoJson.h        # single-header vendorizado
    framework.h              # macros CHECK
    test_model.cpp test_format.cpp test_layout.cpp test_netpick.cpp test_snapshot.cpp
    run.sh
  partitions/no_ota_4mb.csv
  README.md
```

---

## FASE A — Lógica pura (TDD en el host)

### Task F0: Scaffold + harness de host + esqueleto que compila en la placa

**Files:**
- Create: `firmware/cyd-claude-monitor.ino`
- Create: `firmware/test/host/framework.h`
- Create: `firmware/test/host/run.sh`
- Create: `firmware/test/host/lib/.gitkeep`

- [ ] **Step 1: Vendorizar ArduinoJson (single-header) para los tests de host**

Run:
```bash
cd ~/cyd-claude-monitor/firmware/test/host/lib
curl -fsSL https://raw.githubusercontent.com/bblanchon/ArduinoJson/v7.x/ArduinoJson.h -o ArduinoJson.h || \
  echo "Si falla, descargá ArduinoJson.h (v7) desde arduinojson.org y ponelo acá."
test -s ArduinoJson.h && echo OK
```
Expected: `ArduinoJson.h` presente (v7).

- [ ] **Step 2: Micro-framework de aserciones**

`firmware/test/host/framework.h`:
```cpp
#pragma once
#include <cstdio>
#include <cstdlib>
static int g_fail = 0;
#define CHECK(cond) do { if(!(cond)){ printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); g_fail++; } } while(0)
#define CHECK_EQ(a,b) do { if(!((a)==(b))){ printf("FAIL %s:%d  %s == %s\n", __FILE__, __LINE__, #a, #b); g_fail++; } } while(0)
#define RUN_DONE() do { if(g_fail){ printf("%d fallos\n", g_fail); return 1;} printf("OK\n"); return 0; } while(0)
```

- [ ] **Step 3: Runner de tests de host**

`firmware/test/host/run.sh`:
```bash
#!/usr/bin/env bash
set -e
cd "$(dirname "$0")"
SRC=../../src
INC="-I $SRC -I lib -std=c++17 -O0 -g"
for t in test_*.cpp; do
  base="${t%.cpp}"
  # compila el test + los .cpp del módulo homónimo si existe
  mod="$SRC/${base#test_}.cpp"
  g++ $INC "$t" $( [ -f "$mod" ] && echo "$mod" ) -o "/tmp/$base" && "/tmp/$base"
done
echo "Todos los tests de host pasaron."
```
```bash
chmod +x ~/cyd-claude-monitor/firmware/test/host/run.sh
```

- [ ] **Step 4: Esqueleto `.ino` que compila en la placa**

`firmware/cyd-claude-monitor.ino`:
```cpp
void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("CYD Claude Monitor boot");
}
void loop() { delay(1000); }
```

- [ ] **Step 5: Instalar core ESP32 y compilar el esqueleto**

Run:
```bash
arduino-cli core update-index
arduino-cli core install esp32:esp32
cd ~/cyd-claude-monitor
arduino-cli compile --fqbn esp32:esp32:esp32 firmware
```
Expected: compila sin errores (valida el toolchain y la placa genérica ESP32).

- [ ] **Step 6: Commit**

```bash
cd ~/cyd-claude-monitor
printf "test/host/lib/ArduinoJson.h\nbuild/\n*.bin\n" >> firmware/.gitignore 2>/dev/null || printf "test/host/lib/ArduinoJson.h\nbuild/\n*.bin\n" > firmware/.gitignore
git add firmware/cyd-claude-monitor.ino firmware/test/host/framework.h firmware/test/host/run.sh firmware/test/host/lib/.gitkeep firmware/.gitignore
git commit -m "chore(fw): scaffold sketch + host test harness"
```

---

### Task F1: `model` — parsear `data.json` → `ClaudeData`

**Files:**
- Create: `firmware/src/model.h`, `firmware/src/model.cpp`
- Test: `firmware/test/host/test_model.cpp`

- [ ] **Step 1: Test que falla**

`firmware/test/host/test_model.cpp`:
```cpp
#include "framework.h"
#include "model.h"
int main() {
  const char* json = R"({
    "generated_at":"2026-06-14T13:00:00.000Z",
    "daily":{"tokens":1200000,"input":1000000,"output":200000,"cost_usd":5.2},
    "weekly":{"tokens":1920000,"cost_usd":9.3},
    "top_model":{"id":"claude-opus-4-8","display":"Opus 4.8","share":0.875},
    "sessions_today":2,
    "reset":{"block5h":{"ends_at":"2026-06-14T15:00:00.000Z","source":"ccusage","available":true},
             "weekly":{"ends_at":null,"source":"official","available":false}},
    "limit":{"weekly_pct":null,"source":"official","available":false}
  })";
  ClaudeData d;
  CHECK(parseData(json, d));
  CHECK_EQ(d.dailyTokens, 1200000L);
  CHECK_EQ(d.weeklyTokens, 1920000L);
  CHECK(d.topModelDisplay == "Opus 4.8");
  CHECK_EQ(d.sessionsToday, 2);
  CHECK(d.block5hAvailable);
  CHECK(d.block5hEndsAt == "2026-06-14T15:00:00.000Z");
  CHECK(!d.weeklyAvailable);
  CHECK(!d.limitAvailable);

  ClaudeData bad;
  CHECK(!parseData("no es json", bad));
  RUN_DONE();
}
```

- [ ] **Step 2: Correr y verificar que falla**

Run: `cd ~/cyd-claude-monitor/firmware/test/host && ./run.sh`
Expected: error de compilación (no existe `model.h`).

- [ ] **Step 3: Implementar**

`firmware/src/model.h`:
```cpp
#pragma once
#include <string>
struct ClaudeData {
  std::string generatedAt;
  long dailyTokens=0, dailyInput=0, dailyOutput=0; double dailyCost=0;
  long weeklyTokens=0; double weeklyCost=0;
  std::string topModelId, topModelDisplay="—"; double topShare=0;
  int sessionsToday=0;
  bool block5hAvailable=false; std::string block5hEndsAt;
  bool weeklyAvailable=false;  std::string weeklyEndsAt;
  bool limitAvailable=false;   int weeklyPct=0;
};
bool parseData(const std::string& json, ClaudeData& out);
```
`firmware/src/model.cpp`:
```cpp
#include "model.h"
#include <ArduinoJson.h>
static std::string s(JsonVariantConst v){ return v.isNull()? std::string() : std::string(v.as<const char*>()?v.as<const char*>():""); }
bool parseData(const std::string& json, ClaudeData& d){
  JsonDocument doc;
  if (deserializeJson(doc, json)) return false;
  if (!doc["daily"].is<JsonObjectConst>()) return false;
  d.generatedAt = s(doc["generated_at"]);
  d.dailyTokens = doc["daily"]["tokens"] | 0L;
  d.dailyInput  = doc["daily"]["input"]  | 0L;
  d.dailyOutput = doc["daily"]["output"] | 0L;
  d.dailyCost   = doc["daily"]["cost_usd"] | 0.0;
  d.weeklyTokens= doc["weekly"]["tokens"] | 0L;
  d.weeklyCost  = doc["weekly"]["cost_usd"] | 0.0;
  d.topModelId      = s(doc["top_model"]["id"]);
  d.topModelDisplay = s(doc["top_model"]["display"]); if(d.topModelDisplay.empty()) d.topModelDisplay="—";
  d.topShare        = doc["top_model"]["share"] | 0.0;
  d.sessionsToday   = doc["sessions_today"] | 0;
  d.block5hAvailable= doc["reset"]["block5h"]["available"] | false;
  d.block5hEndsAt   = s(doc["reset"]["block5h"]["ends_at"]);
  d.weeklyAvailable = doc["reset"]["weekly"]["available"] | false;
  d.weeklyEndsAt    = s(doc["reset"]["weekly"]["ends_at"]);
  d.limitAvailable  = doc["limit"]["available"] | false;
  d.weeklyPct       = doc["limit"]["weekly_pct"] | 0;
  return true;
}
```

- [ ] **Step 4: Correr y verificar que pasa**

Run: `cd ~/cyd-claude-monitor/firmware/test/host && ./run.sh`
Expected: `OK` para test_model.

- [ ] **Step 5: Commit**

```bash
cd ~/cyd-claude-monitor
git add firmware/src/model.h firmware/src/model.cpp firmware/test/host/test_model.cpp
git commit -m "feat(fw): parse data.json into ClaudeData (host-tested)"
```

---

### Task F2: `format` — tokens / cuenta regresiva / "hace X"

**Files:**
- Create: `firmware/src/format.h`, `firmware/src/format.cpp`
- Test: `firmware/test/host/test_format.cpp`

- [ ] **Step 1: Test que falla**

`firmware/test/host/test_format.cpp`:
```cpp
#include "framework.h"
#include "format.h"
int main(){
  CHECK(fmtTokens(950) == "950");
  CHECK(fmtTokens(12300) == "12.3K");
  CHECK(fmtTokens(1200000) == "1.2M");
  CHECK(fmtCountdown(3*3600+ 5*60) == "3h 5m");
  CHECK(fmtCountdown((3*24+4)*3600) == "3d 4h");
  CHECK(fmtCountdown(45) == "45s");
  CHECK(fmtCountdown(-10) == "ahora");
  CHECK(fmtAgo(30) == "hace 30 s");
  CHECK(fmtAgo(125) == "hace 2 min");
  CHECK(fmtAgo(7200) == "hace 2 h");
  RUN_DONE();
}
```

- [ ] **Step 2: Correr y verificar que falla**

Run: `cd ~/cyd-claude-monitor/firmware/test/host && ./run.sh`
Expected: error de compilación (no existe `format.h`).

- [ ] **Step 3: Implementar**

`firmware/src/format.h`:
```cpp
#pragma once
#include <string>
std::string fmtTokens(long n);
std::string fmtCountdown(long secs);   // segundos restantes
std::string fmtAgo(long secs);         // segundos transcurridos
```
`firmware/src/format.cpp`:
```cpp
#include "format.h"
#include <cstdio>
static std::string num1(double v){ char b[16]; snprintf(b,sizeof b,"%.1f",v); std::string s=b; if(s.size()>2&&s.substr(s.size()-2)==".0") s=s.substr(0,s.size()-2); return s; }
std::string fmtTokens(long n){
  char b[24];
  if(n>=1000000){ return num1(n/1e6)+"M"; }
  if(n>=1000){ return num1(n/1e3)+"K"; }
  snprintf(b,sizeof b,"%ld",n); return b;
}
std::string fmtCountdown(long s){
  if(s<=0) return "ahora";
  long d=s/86400, h=(s%86400)/3600, m=(s%3600)/60;
  char b[24];
  if(d>0){ snprintf(b,sizeof b,"%ldd %ldh",d,h); return b; }
  if(h>0){ snprintf(b,sizeof b,"%ldh %ldm",h,m); return b; }
  if(s>=60){ snprintf(b,sizeof b,"%ldm",m); return b; }
  snprintf(b,sizeof b,"%lds",s); return b;
}
std::string fmtAgo(long s){
  char b[24];
  if(s<60){ snprintf(b,sizeof b,"hace %ld s",s); return b; }
  if(s<3600){ snprintf(b,sizeof b,"hace %ld min",s/60); return b; }
  if(s<86400){ snprintf(b,sizeof b,"hace %ld h",s/3600); return b; }
  snprintf(b,sizeof b,"hace %ld d",s/86400); return b;
}
```

- [ ] **Step 4: Correr y verificar que pasa**

Run: `cd ~/cyd-claude-monitor/firmware/test/host && ./run.sh`
Expected: `OK` para test_format.

- [ ] **Step 5: Commit**

```bash
cd ~/cyd-claude-monitor
git add firmware/src/format.h firmware/src/format.cpp firmware/test/host/test_format.cpp
git commit -m "feat(fw): token/countdown/relative-time formatting (host-tested)"
```

---

### Task F3: `layout` — parsear widgets + validar límites

**Files:**
- Create: `firmware/src/layout.h`, `firmware/src/layout.cpp`
- Test: `firmware/test/host/test_layout.cpp`

- [ ] **Step 1: Test que falla**

`firmware/test/host/test_layout.cpp`:
```cpp
#include "framework.h"
#include "layout.h"
int main(){
  const char* cfg = R"({"widgets":[
    {"id":"w1","type":"uso_semanal","x":0,"y":24,"w":220,"h":20},
    {"id":"w2","type":"reloj","x":260,"y":0,"w":60,"h":16},
    {"id":"bad","type":"texto","x":300,"y":0,"w":100,"h":16}
  ]})";
  std::vector<Widget> ws;
  CHECK(parseLayout(cfg, ws));
  CHECK_EQ((int)ws.size(), 3);
  CHECK(ws[0].type=="uso_semanal");
  CHECK(inBounds(ws[1]));         // 260+60=320 ok
  CHECK(!inBounds(ws[2]));        // 300+100=400 se sale de 320
  RUN_DONE();
}
```

- [ ] **Step 2: Correr y verificar que falla**

Run: `cd ~/cyd-claude-monitor/firmware/test/host && ./run.sh`
Expected: error de compilación (no existe `layout.h`).

- [ ] **Step 3: Implementar**

`firmware/src/layout.h`:
```cpp
#pragma once
#include <string>
#include <vector>
struct Widget { std::string id, type; int x=0,y=0,w=0,h=0; std::string opt; };
const int SCREEN_W=320, SCREEN_H=240;
bool parseLayout(const std::string& configJson, std::vector<Widget>& out);
bool inBounds(const Widget& w);
```
`firmware/src/layout.cpp`:
```cpp
#include "layout.h"
#include <ArduinoJson.h>
bool inBounds(const Widget& w){
  return w.x>=0 && w.y>=0 && w.w>0 && w.h>0 && w.x+w.w<=SCREEN_W && w.y+w.h<=SCREEN_H;
}
bool parseLayout(const std::string& json, std::vector<Widget>& out){
  JsonDocument doc;
  if (deserializeJson(doc, json)) return false;
  out.clear();
  for (JsonObjectConst o : doc["widgets"].as<JsonArrayConst>()){
    Widget w;
    w.id=o["id"]|""; w.type=o["type"]|"";
    w.x=o["x"]|0; w.y=o["y"]|0; w.w=o["w"]|0; w.h=o["h"]|0;
    if (o["options"].is<JsonObjectConst>()){ std::string s; serializeJson(o["options"], s); w.opt=s; }
    out.push_back(w);
  }
  return true;
}
```

- [ ] **Step 4: Correr y verificar que pasa**

Run: `cd ~/cyd-claude-monitor/firmware/test/host && ./run.sh`
Expected: `OK` para test_layout.

- [ ] **Step 5: Commit**

```bash
cd ~/cyd-claude-monitor
git add firmware/src/layout.h firmware/src/layout.cpp firmware/test/host/test_layout.cpp
git commit -m "feat(fw): parse widget layout + bounds validation (host-tested)"
```

---

### Task F4: `netpick` — elegir la mejor red conocida del scan

**Files:**
- Create: `firmware/src/netpick.h`, `firmware/src/netpick.cpp`
- Test: `firmware/test/host/test_netpick.cpp`

- [ ] **Step 1: Test que falla**

`firmware/test/host/test_netpick.cpp`:
```cpp
#include "framework.h"
#include "netpick.h"
int main(){
  std::vector<std::string> known = {"Casa","Trabajo"};
  std::vector<ScanItem> scan = {{"Vecino",-40},{"Trabajo",-70},{"Casa",-55}};
  CHECK(pickBest(known, scan) == "Casa");        // -55 > -70
  std::vector<ScanItem> none = {{"Vecino",-40}};
  CHECK(pickBest(known, none) == "");            // ninguna conocida
  RUN_DONE();
}
```

- [ ] **Step 2: Correr y verificar que falla**

Run: `cd ~/cyd-claude-monitor/firmware/test/host && ./run.sh`
Expected: error de compilación.

- [ ] **Step 3: Implementar**

`firmware/src/netpick.h`:
```cpp
#pragma once
#include <string>
#include <vector>
struct ScanItem { std::string ssid; int rssi; };
std::string pickBest(const std::vector<std::string>& known, const std::vector<ScanItem>& scan);
```
`firmware/src/netpick.cpp`:
```cpp
#include "netpick.h"
#include <algorithm>
std::string pickBest(const std::vector<std::string>& known, const std::vector<ScanItem>& scan){
  std::string best; int bestR=-1000;
  for (const auto& it : scan){
    if (std::find(known.begin(),known.end(),it.ssid)!=known.end() && it.rssi>bestR){ bestR=it.rssi; best=it.ssid; }
  }
  return best;
}
```

- [ ] **Step 4: Correr y verificar que pasa**

Run: `cd ~/cyd-claude-monitor/firmware/test/host && ./run.sh`
Expected: `OK` para test_netpick.

- [ ] **Step 5: Commit**

```bash
cd ~/cyd-claude-monitor
git add firmware/src/netpick.h firmware/src/netpick.cpp firmware/test/host/test_netpick.cpp
git commit -m "feat(fw): pick best known network from scan by RSSI (host-tested)"
```

---

### Task F5: `snapshot` — antigüedad del último dato

**Files:**
- Create: `firmware/src/snapshot.h`, `firmware/src/snapshot.cpp`
- Test: `firmware/test/host/test_snapshot.cpp`

- [ ] **Step 1: Test que falla**

`firmware/test/host/test_snapshot.cpp`:
```cpp
#include "framework.h"
#include "snapshot.h"
int main(){
  CHECK_EQ(ageSeconds(1000, 1125), 125L);
  CHECK_EQ(ageSeconds(0, 0), 0L);          // sin snapshot → 0
  CHECK(isFresh(1000, 1050, 60));          // 50 < 60
  CHECK(!isFresh(1000, 1200, 60));         // 200 > 60
  RUN_DONE();
}
```

- [ ] **Step 2: Correr y verificar que falla**

Run: `cd ~/cyd-claude-monitor/firmware/test/host && ./run.sh`
Expected: error de compilación.

- [ ] **Step 3: Implementar**

`firmware/src/snapshot.h`:
```cpp
#pragma once
long ageSeconds(long lastEpoch, long nowEpoch);  // 0 si lastEpoch<=0
bool isFresh(long lastEpoch, long nowEpoch, long maxAgeSec);
```
`firmware/src/snapshot.cpp`:
```cpp
#include "snapshot.h"
long ageSeconds(long last, long now){ if(last<=0) return 0; long a=now-last; return a<0?0:a; }
bool isFresh(long last, long now, long maxAge){ return last>0 && (now-last)>=0 && (now-last)<=maxAge; }
```

- [ ] **Step 4: Correr y verificar que pasa**

Run: `cd ~/cyd-claude-monitor/firmware/test/host && ./run.sh`
Expected: `OK` (toda la suite de host).

- [ ] **Step 5: Commit**

```bash
cd ~/cyd-claude-monitor
git add firmware/src/snapshot.h firmware/src/snapshot.cpp firmware/test/host/test_snapshot.cpp
git commit -m "feat(fw): snapshot age/freshness helpers (host-tested)"
```

---

## FASE B — Display + widgets (verificación en la placa)

### Task F6: Bring-up del display (LovyanGFX, ST7789 + CST820)

**Files:**
- Create: `firmware/src/display.h`, `firmware/src/display.cpp`
- Modify: `firmware/cyd-claude-monitor.ino`

> **Pines:** tomá el mapa de pines exacto del repo de tu placa (jpduhen/CYD_2.4inch_ESP32-2432S024) y de la doc del vendedor. Los valores de abajo son el punto de partida típico del 2.4" S024; el Step 4 (patrón de prueba) confirma si son correctos. Si el display sale en blanco/espejado/colores invertidos, ajustá `panel/bus/offset/invert/rotation` y recompilá.

- [ ] **Step 1: Instalar librerías**

Run:
```bash
arduino-cli lib install LovyanGFX
```
Expected: LovyanGFX instalada.

- [ ] **Step 2: Config LovyanGFX para la placa**

`firmware/src/display.h`:
```cpp
#pragma once
#include <LovyanGFX.hpp>
class LGFX : public lgfx::LGFX_Device {
  lgfx::Panel_ST7789 _panel;
  lgfx::Bus_SPI _bus;
  lgfx::Light_PWM _light;
  lgfx::Touch_CST816S _touch;   // CST820 es compatible con el driver CST816S
public:
  LGFX();
};
extern LGFX gfx;
void displayBegin();
```
`firmware/src/display.cpp`:
```cpp
#include "display.h"
LGFX gfx;
LGFX::LGFX(){
  { auto c=_bus.config(); c.spi_host=SPI2_HOST; c.spi_mode=0; c.freq_write=40000000;
    c.pin_sclk=14; c.pin_mosi=13; c.pin_miso=12; c.pin_dc=2;        // ← confirmar con la placa
    _bus.config(c); _panel.setBus(&_bus); }
  { auto c=_panel.config(); c.pin_cs=15; c.pin_rst=-1; c.pin_busy=-1;
    c.panel_width=240; c.panel_height=320; c.offset_x=0; c.offset_y=0;
    c.invert=true; c.rgb_order=false; c.readable=false;
    _panel.config(c); }
  { auto c=_light.config(); c.pin_bl=27; c.freq=44100; c.pwm_channel=7; _light.config(c); _panel.setLight(&_light); }
  { auto c=_touch.config(); c.x_min=0; c.x_max=239; c.y_min=0; c.y_max=319;
    c.pin_sda=33; c.pin_scl=32; c.pin_int=21; c.pin_rst=25; c.i2c_port=0; c.freq=400000;
    _touch.config(c); _panel.setTouch(&_touch); }
  setPanel(&_panel);
}
void displayBegin(){ gfx.init(); gfx.setRotation(1); gfx.setBrightness(160); gfx.fillScreen(0x0000); }
```

- [ ] **Step 3: Patrón de prueba en `.ino`**

`firmware/cyd-claude-monitor.ino`:
```cpp
#include "src/display.h"
void setup(){
  Serial.begin(115200);
  displayBegin();
  gfx.fillScreen(gfx.color888(13,17,23));
  gfx.setTextColor(gfx.color888(88,166,255));
  gfx.setCursor(8,8); gfx.setTextSize(2); gfx.print("CLAUDE");
  gfx.fillRect(8,40,200,16, gfx.color888(126,231,135));
  gfx.drawRect(260,180,52,52, gfx.color888(110,118,129));
}
void loop(){
  int32_t x,y;
  if (gfx.getTouch(&x,&y)) { Serial.printf("touch %d,%d\n",x,y); }
  delay(50);
}
```

- [ ] **Step 4: Compilar, flashear y observar**

Run:
```bash
cd ~/cyd-claude-monitor
arduino-cli compile --fqbn esp32:esp32:esp32 firmware
arduino-cli upload -p /dev/ttyUSB0 --fqbn esp32:esp32:esp32 firmware   # ajustá el puerto
arduino-cli monitor -p /dev/ttyUSB0 -c baudrate=115200
```
Expected (observar): la pantalla muestra "CLAUDE" en azul, una barra verde y un recuadro; al tocar, el serial imprime coordenadas. Si algo está mal (blanco/espejo/colores), ajustar `display.cpp` (pines/invert/rotation) y repetir.

- [ ] **Step 5: Commit**

```bash
cd ~/cyd-claude-monitor
git add firmware/src/display.h firmware/src/display.cpp firmware/cyd-claude-monitor.ino
git commit -m "feat(fw): LovyanGFX bring-up for ST7789 + CST820 (verified on device)"
```

---

### Task F7: Renderer de widgets (datos)

**Files:**
- Create: `firmware/src/widgets.h`, `firmware/src/widgets.cpp`
- Modify: `firmware/cyd-claude-monitor.ino`

- [ ] **Step 1: Implementar el renderer**

`firmware/src/widgets.h`:
```cpp
#pragma once
#include <vector>
#include "layout.h"
#include "model.h"
// nowEpoch para countdowns/"hace X"; lastEpoch = epoch del último snapshot.
void renderWidgets(const std::vector<Widget>& ws, const ClaudeData& d, long nowEpoch, long lastEpoch);
```
`firmware/src/widgets.cpp`:
```cpp
#include "widgets.h"
#include "display.h"
#include "format.h"
#include <ctime>
static long iso8601(const std::string& s){ struct tm t{}; if(strptime(s.c_str(),"%Y-%m-%dT%H:%M:%S",&t)) return timegm(&t); return 0; }
static uint32_t C(int r,int g,int b){ return gfx.color888(r,g,b); }

static void drawText(const Widget& w, const std::string& s, uint32_t col, int size=2){
  gfx.setTextColor(col); gfx.setTextSize(size); gfx.setCursor(w.x, w.y); gfx.print(s.c_str());
}
static void drawBar(const Widget& w, double frac){
  if(frac<0)frac=0; if(frac>1)frac=1;
  gfx.drawRect(w.x,w.y,w.w,w.h,C(48,54,61));
  gfx.fillRect(w.x+1,w.y+1,(int)((w.w-2)*frac),w.h-2,C(126,231,135));
}

void renderWidgets(const std::vector<Widget>& ws, const ClaudeData& d, long now, long last){
  gfx.fillScreen(C(13,17,23));
  for (const auto& w : ws){
    if(!inBounds(w)) continue;
    const std::string& t=w.type;
    if(t=="uso_diario")        drawText(w, "Hoy "+fmtTokens(d.dailyTokens), C(201,209,217));
    else if(t=="uso_semanal"){ drawBar(w, d.limitAvailable? d.weeklyPct/100.0 : 0.5);
                               drawText({w.id,"",w.x,(int)(w.y-16)}, "Sem "+fmtTokens(d.weeklyTokens), C(201,209,217),1); }
    else if(t=="modelo_top")   drawText(w, "Modelo: "+d.topModelDisplay, C(210,168,255));
    else if(t=="sesiones")     drawText(w, "Sesiones "+std::to_string(d.sessionsToday), C(201,209,217));
    else if(t=="costo")        { char b[24]; snprintf(b,sizeof b,"$%.2f", d.dailyCost); drawText(w, std::string(b)+" eq", C(139,148,158)); }
    else if(t=="reset_countdown"){
      bool useW = d.weeklyAvailable && !d.weeklyEndsAt.empty();
      long ends = iso8601(useW? d.weeklyEndsAt : d.block5hEndsAt);
      std::string lbl = useW? "Sem " : "5h ";
      drawText(w, "Reset "+lbl+(ends? fmtCountdown(ends-now) : "—"), C(240,136,62));
    }
    else if(t=="reloj"){ time_t tt=now; struct tm* lt=localtime(&tt); char b[8]; strftime(b,sizeof b,"%H:%M",lt); drawText(w,b,C(139,148,158)); }
    else if(t=="ultima_actualizacion") drawText(w, last? fmtAgo(now-last):"sin datos", C(139,148,158),1);
    else if(t=="texto")        drawText(w, w.opt, C(201,209,217));
    // imagen/gif → Task F8
  }
}
```

- [ ] **Step 2: Probar con datos de muestra en `.ino`**

Reemplazar `setup()`/`loop()` en `firmware/cyd-claude-monitor.ino`:
```cpp
#include <vector>
#include "src/display.h"
#include "src/widgets.h"
#include "src/model.h"
#include "src/layout.h"
void setup(){
  Serial.begin(115200); displayBegin();
  const char* data = R"({"generated_at":"2026-06-14T13:00:00Z","daily":{"tokens":1200000,"input":0,"output":0,"cost_usd":5.2},"weekly":{"tokens":1920000,"cost_usd":9.3},"top_model":{"id":"claude-opus-4-8","display":"Opus 4.8","share":0.87},"sessions_today":2,"reset":{"block5h":{"ends_at":"2026-06-14T15:00:00Z","available":true},"weekly":{"available":false}},"limit":{"weekly_pct":63,"available":true}})";
  const char* cfg = R"({"widgets":[
    {"id":"a","type":"modelo_top","x":8,"y":8,"w":200,"h":16},
    {"id":"b","type":"uso_semanal","x":8,"y":56,"w":220,"h":18},
    {"id":"c","type":"uso_diario","x":8,"y":90,"w":200,"h":16},
    {"id":"d","type":"reset_countdown","x":8,"y":120,"w":260,"h":16},
    {"id":"e","type":"ultima_actualizacion","x":8,"y":220,"w":200,"h":12}]})";
  ClaudeData d; parseData(data,d);
  std::vector<Widget> ws; parseLayout(cfg,ws);
  long now = 1781490000, last = now-120;
  renderWidgets(ws,d,now,last);
}
void loop(){ delay(1000); }
```

- [ ] **Step 3: Compilar, flashear y observar**

Run:
```bash
cd ~/cyd-claude-monitor
arduino-cli compile --fqbn esp32:esp32:esp32 firmware && arduino-cli upload -p /dev/ttyUSB0 --fqbn esp32:esp32:esp32 firmware
```
Expected (observar): se ven "Modelo: Opus 4.8", la barra semanal al ~63%, "Hoy 1.2M", "Reset 5h …" y "hace 2 min".

- [ ] **Step 4: Commit**

```bash
cd ~/cyd-claude-monitor
git add firmware/src/widgets.h firmware/src/widgets.cpp firmware/cyd-claude-monitor.ino
git commit -m "feat(fw): JSON-driven widget renderer (verified on device)"
```

---

### Task F8: Widgets de imagen y GIF (LittleFS)

**Files:**
- Modify: `firmware/src/widgets.{h,cpp}`
- Create: `firmware/src/store.{h,cpp}` (acceso LittleFS)

- [ ] **Step 1: Instalar librerías**

Run: `arduino-cli lib install "AnimatedGIF" "TJpg_Decoder"`
Expected: ambas instaladas.

- [ ] **Step 2: Implementar dibujo de imagen/gif desde LittleFS**

Agregar a `firmware/src/widgets.h`:
```cpp
void drawImageWidget(const Widget& w, const char* path);   // .jpg
void gifTick();                                            // avanza frames de gifs activos
void registerGif(const Widget& w, const char* path);
void clearGifs();
```
Implementar en `firmware/src/widgets.cpp` usando `TJpg_Decoder` (JPG estático: callback que vuelca al `gfx.pushImage`) y `AnimatedGIF` (un gif activo a la vez por widget; `registerGif` abre el archivo de LittleFS y `gifTick()` dibuja el siguiente frame en `w.x,w.y`). En `renderWidgets`, para `type=="imagen"` llamar `drawImageWidget(w, path)` y para `type=="gif"` `registerGif(w, path)` (el path sale de `w.opt`).

- [ ] **Step 3: Subir un asset de prueba a LittleFS y observar**

Poné un `gato.jpg` chico (≤100×100) en `firmware/data/`, construí y flasheá LittleFS (procedimiento completo en Task F15; para esta prueba podés usar el mismo `mklittlefs`+esptool), referencialo en un widget `imagen` y verificá que se dibuja.
Expected (observar): la imagen aparece en su posición; si es gif, anima al llamar `gifTick()` en `loop()`.

- [ ] **Step 4: Commit**

```bash
cd ~/cyd-claude-monitor
git add firmware/src/widgets.h firmware/src/widgets.cpp firmware/src/store.h firmware/src/store.cpp
git commit -m "feat(fw): image (JPG) and animated GIF widgets from LittleFS"
```

---

## FASE C — Conectividad

### Task F9: Gestor de WiFi (conocidas + AP/portal cautivo)

**Files:**
- Create: `firmware/src/wifimgr.h`, `firmware/src/wifimgr.cpp`

- [ ] **Step 1: Implementar**

`wifimgr.h`: `bool wifiConnectKnown(const std::vector<std::pair<std::string,std::string>>& nets, uint32_t timeoutMs);` y `void startCaptivePortal(const char* apSsid);` (levanta `WiFi.softAP`, `DNSServer` que redirige todo al ESP32). Internamente usa `WiFi.scanNetworks()` → arma `std::vector<ScanItem>` → `pickBest(...)` (Task F4) → `WiFi.begin(ssid,pass)`.

- [ ] **Step 2: Probar en `.ino`** (intentar conectar con redes de `config`, si falla levantar AP `CYD-Claude`).

- [ ] **Step 3: Compilar/flashear/observar**

Expected (observar): con red conocida → conecta (serial imprime IP). Sin conocida → aparece AP `CYD-Claude`; el teléfono entra al portal.

- [ ] **Step 4: Commit**

```bash
cd ~/cyd-claude-monitor
git add firmware/src/wifimgr.h firmware/src/wifimgr.cpp firmware/cyd-claude-monitor.ino
git commit -m "feat(fw): WiFi manager with known-network connect + captive portal"
```

---

### Task F10: Fetch del bridge (mDNS/IP) + caché de snapshot

**Files:**
- Create: `firmware/src/bridge.h`, `firmware/src/bridge.cpp`
- Modify: `firmware/src/store.{h,cpp}` (guardar/leer `snapshot.json` + epoch)

- [ ] **Step 1: Implementar**

`bridge.h`: `bool bridgeFetch(const std::string& host, const std::string& ip, int port, const std::string& token, std::string& outJson);`. Resuelve `host` por mDNS (`ESPmDNS`/`MDNS.queryHost`) o usa `ip` si está; hace `HTTPClient` GET `http://<addr>:<port>/data.json?k=<token>`; si 200, devuelve el body. Al recibir OK, `store` guarda `snapshot.json` + epoch; si falla, se usa el último guardado (lógica de antigüedad: `ageSeconds`/`isFresh` de Task F5).

- [ ] **Step 2: Prueba end-to-end con el bridge real**

Levantá el bridge en la PC (`cd ~/cyd-claude-monitor/bridge && npm start`). Flasheá el firmware apuntando a `claude-bridge.local` (o la IP de la PC). 
Expected (observar): el CYD muestra tus datos reales; al apagar el bridge, sigue mostrando el último snapshot con "hace X" creciendo.

- [ ] **Step 3: Commit**

```bash
cd ~/cyd-claude-monitor
git add firmware/src/bridge.h firmware/src/bridge.cpp firmware/src/store.h firmware/src/store.cpp
git commit -m "feat(fw): fetch data.json via mDNS/IP and cache last snapshot"
```

---

### Task F11: Reloj NTP (`timekeeper`)

**Files:**
- Create: `firmware/src/timekeeper.h`, `firmware/src/timekeeper.cpp`

- [ ] **Step 1: Implementar** `void ntpBegin(const char* tz);` (usa `configTzTime`) y `long nowEpoch();` (devuelve epoch o, sin sync, base + `millis()/1000`).
- [ ] **Step 2: Integrar** en `.ino`: tras conectar WiFi, `ntpBegin("<TZ del usuario>")`; pasar `nowEpoch()` a `renderWidgets`.
- [ ] **Step 3: Compilar/flashear/observar:** el reloj y los countdowns avanzan correctamente.
- [ ] **Step 4: Commit**

```bash
cd ~/cyd-claude-monitor
git add firmware/src/timekeeper.h firmware/src/timekeeper.cpp firmware/cyd-claude-monitor.ino
git commit -m "feat(fw): NTP timekeeper for clock and countdowns"
```

---

## FASE D — Web de configuración

### Task F12: Servidor web + API de config/data/status

**Files:**
- Create: `firmware/src/webui.h`, `firmware/src/webui.cpp`
- Create: `firmware/data/index.html` (mínimo por ahora)

- [ ] **Step 1: Instalar librerías**

Run: `arduino-cli lib install "ESP Async WebServer" "Async TCP"`
Expected: instaladas.

- [ ] **Step 2: Implementar** `webui.cpp` con rutas: `GET /` (sirve `index.html` de LittleFS), `GET /api/config` y `POST /api/config` (lee/escribe `config.json` vía `store`), `GET /api/data` (último snapshot), `GET /api/status` (espacio LittleFS libre con `LittleFS.totalBytes/usedBytes`, IP, versión). Tras `POST /api/config`, marca "re-render pendiente" para que `loop()` recargue layout.

- [ ] **Step 3: Flashear y probar desde el navegador**

Expected: `http://<ip-del-cyd>/api/status` devuelve JSON con espacio libre; `GET /api/config` devuelve el config actual; un `POST` cambia el layout y el CYD re-renderiza.

- [ ] **Step 4: Commit**

```bash
cd ~/cyd-claude-monitor
git add firmware/src/webui.h firmware/src/webui.cpp firmware/data/index.html
git commit -m "feat(fw): async web server with config/data/status API"
```

---

### Task F13: Editor de layout en la web (v1 por formulario)

**Files:**
- Modify: `firmware/data/index.html`

> **Alcance v1:** editor **por formulario** (lista de widgets con mostrar/ocultar + campos x/y/w/h + agregar/borrar). Cubre "agregar/quitar/mover lo que se ve". El arrastrar-soltar sobre un lienzo queda como pulido opcional posterior.

- [ ] **Step 1: Implementar** `index.html`: una sola página (CSS/JS inline) que hace `GET /api/config`, lista los widgets editables (tipo, x, y, w, h, visible), permite agregar desde la paleta de tipos y borrar, y hace `POST /api/config`. Muestra un mini-preview 320×240 con rectángulos según x/y/w/h.
- [ ] **Step 2: Flashear/observar:** desde el navegador agrego/muevo/oculto un widget y el CYD lo refleja al guardar.
- [ ] **Step 3: Commit**

```bash
cd ~/cyd-claude-monitor
git add firmware/data/index.html
git commit -m "feat(fw): web layout editor (form-based v1)"
```

---

### Task F14: Subida de assets + API de WiFi

**Files:**
- Modify: `firmware/src/webui.{h,cpp}`, `firmware/data/index.html`

- [ ] **Step 1: Implementar** subida: `POST /api/asset` (handler de upload de ESPAsyncWebServer → escribe a LittleFS; **rechaza** si `freeBytes < size`), `GET /api/assets`, `DELETE /api/asset`. WiFi: `GET /api/wifi/scan` (devuelve SSIDs+RSSI), `POST /api/wifi` (añade a `config.wifi`), `DELETE /api/wifi`. En `index.html`, secciones "Imágenes" (con barra de espacio libre de `/api/status`) y "WiFi".
- [ ] **Step 2: Flashear/observar:** subo un gif chico (se rechaza si no entra), lo asigno a un widget `gif` y anima; agrego una red WiFi desde la web.
- [ ] **Step 3: Commit**

```bash
cd ~/cyd-claude-monitor
git add firmware/src/webui.h firmware/src/webui.cpp firmware/data/index.html
git commit -m "feat(fw): asset upload (space-checked) + WiFi management API"
```

---

## FASE E — Integración, partición y empaquetado

### Task F15: Partición sin OTA, imagen LittleFS, end-to-end y README

**Files:**
- Create: `firmware/partitions/no_ota_4mb.csv`
- Create: `firmware/README.md`
- Create: `firmware/data/config.default.json`

- [ ] **Step 1: Partición sin OTA (máx LittleFS)**

`firmware/partitions/no_ota_4mb.csv`:
```csv
# Name,   Type, SubType,  Offset,   Size
nvs,      data, nvs,      0x9000,   0x5000
phy_init, data, phy,      0xe000,   0x1000
factory,  app,  factory,  0x10000,  0x1F0000
spiffs,   data, spiffs,   0x200000, 0x1F0000
coredump, data, coredump, 0x3F0000, 0x10000
```
(≈1.94 MB de app + ≈1.94 MB de LittleFS en flash de 4 MB.)

- [ ] **Step 2: `config.default.json` con un layout inicial**

`firmware/data/config.default.json`: el `config.json` del spec §7 con un set de widgets por defecto (modelo_top, uso_semanal, uso_diario, reset_countdown, reloj, ultima_actualizacion) y `bridge.host="claude-bridge.local"`, `port=8787`, `poll_seconds=60`.

- [ ] **Step 3: Compilar con la partición custom**

Run:
```bash
cd ~/cyd-claude-monitor
arduino-cli compile --fqbn esp32:esp32:esp32:PartitionScheme=custom \
  --build-property build.partitions=no_ota_4mb \
  --build-property "build.flash_size=4MB" firmware
```
Expected: compila; el binario de app entra en 0x1F0000. (Si tu placa trae 16 MB, ajustá el CSV para más LittleFS.)

- [ ] **Step 4: Construir y flashear la imagen LittleFS**

Run:
```bash
cd ~/cyd-claude-monitor/firmware
# mklittlefs viene con el core esp32 (buscalo en ~/.arduino15/packages/esp32/tools/mklittlefs/*)
MKLFS=$(find ~/.arduino15 -name mklittlefs -type f | head -1)
"$MKLFS" -c data -b 4096 -p 256 -s 0x1F0000 /tmp/littlefs.bin
esptool.py --chip esp32 -p /dev/ttyUSB0 write_flash 0x200000 /tmp/littlefs.bin
```
Expected: la imagen se escribe en el offset spiffs (0x200000) y el CYD arranca con `index.html`, `config.default.json` y assets.

- [ ] **Step 5: Verificación end-to-end completa**

Con el bridge corriendo en la PC: flashear app + LittleFS. 
Expected (checklist observado):
  1. El CYD conecta a la WiFi conocida (o levanta `CYD-Claude` si no hay).
  2. Encuentra el bridge (`claude-bridge.local`) y muestra datos reales: uso diario/semanal, modelo top, reset (5h o semanal), "hace X".
  3. Desde `http://<ip>/` puedo agregar/ocultar/mover widgets, subir un gif chico y agregar una red WiFi; el CYD refleja los cambios.
  4. Apago el bridge → sigue mostrando el último snapshot con "hace X" creciendo.

- [ ] **Step 6: README**

`firmware/README.md`: requisitos (arduino-cli + core esp32, libs), pines (referencia al repo jpduhen + nota de ajuste), comandos de compilar app, comandos de imagen LittleFS, cómo apuntar al bridge (mDNS o IP), y el alcance v1 del editor (formulario, no drag-drop).

- [ ] **Step 7: Commit**

```bash
cd ~/cyd-claude-monitor
git add firmware/partitions/no_ota_4mb.csv firmware/data/config.default.json firmware/README.md
git commit -m "build(fw): no-OTA partition, LittleFS image, end-to-end + README"
```

---

## Self-Review (cobertura del spec)

- §5 Firmware: display LovyanGFX (F6), renderer por JSON (F7), ciclo poll+caché (F10), NTP (F11), web server (F12). ✔️
- §6 Web de config: layout editor (F13), imágenes + WiFi (F14), endpoints (F12/F14). ✔️
- §7 Modelo de datos: `parseData`→`ClaudeData` (F1) y `parseLayout`→`Widget` (F3) coinciden con el contrato. ✔️
- §8 WiFi + portal cautivo + offline último snapshot: F9 (portal), F4 (elegir red), F10 (snapshot), F5 (antigüedad). ✔️
- §9 Reset automático: widget elige weekly si `available`, si no 5h (F7), datos del bridge. ✔️
- §10 Imágenes/GIFs en LittleFS con chequeo de espacio: F8 (render) + F14 (subida con rechazo por espacio). ✔️
- §11 Stack / §sin OTA: partición custom + imagen LittleFS (F15). ✔️
- Consistencia de tipos: `ClaudeData`, `Widget`, `ScanItem`, `parseData`, `parseLayout`, `inBounds`, `pickBest`, `ageSeconds/isFresh`, `renderWidgets`, `bridgeFetch` — usados igual en todas las tasks. ✔️

**Recortes de alcance v1 (explícitos):** editor por formulario (no drag-drop sobre lienzo); módulo oficial best-effort vive en el bridge (acá el widget solo consume `data.json`). Ambos son ampliaciones posteriores sin recablear el contrato.

**Dependencia entre planes:** el firmware se prueba end-to-end (F10, F15) contra el **bridge** del otro plan; para esas tasks, el bridge debe estar corriendo.
```
