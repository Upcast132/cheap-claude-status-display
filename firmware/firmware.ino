#include <vector>
#include "src/display.h"
#include "src/widgets.h"
#include "src/model.h"
#include "src/layout.h"
#include "src/store.h"
#include "src/wifimgr.h"
#include "src/bridge.h"
#include "src/timekeeper.h"

// F10/F11 — ciclo completo: WiFi → fetch del bridge → snapshot en LittleFS → render.
static BridgeCfg bridgeCfg;
static std::vector<Widget> widgets;
static ClaudeData data;
static long lastEpoch = 0;          // epoch de recepción del último snapshot
static bool haveData = false;
static uint32_t lastFetchMs = 0, lastRenderMs = 0;

static void render() {
  // sin sync NTP todavía, usar el epoch del snapshot para no mostrar edades negativas
  long now = nowEpoch();
  if (now == 0) now = lastEpoch;
  renderWidgets(widgets, data, now, lastEpoch);
}

void setup() {
  Serial.begin(115200);
  displayBegin();
  storeBegin();

  std::string cfg = storeRead("/config.json");
  if (cfg.empty()) {
    Serial.println("[main] sin /config.json; uso config.example.json");
    cfg = storeRead("/config.example.json");
  }
  parseBridgeCfg(cfg, bridgeCfg);
  parseLayout(cfg, widgets);

  std::vector<std::pair<std::string, std::string>> nets;
  parseWifiNets(cfg, nets);
  if (wifiConnectKnown(nets, 15000)) {
    ntpBegin("<-03>3");   // Argentina; configurable por web más adelante (F12)
  } else {
    startCaptivePortal("CYD-Claude");
  }

  std::string cached;
  if (loadSnapshot(cached, lastEpoch) && parseData(cached, data)) {
    haveData = true;
    Serial.printf("[main] snapshot cacheado cargado (epoch %ld)\n", lastEpoch);
  }
  render();
}

void loop() {
  captivePortalTick();
  gifTick();

  uint32_t ms = millis();
  if (lastFetchMs == 0 || ms - lastFetchMs >= (uint32_t)bridgeCfg.pollSeconds * 1000) {
    lastFetchMs = ms;
    std::string json;
    if (bridgeFetch(bridgeCfg.host, bridgeCfg.ip, bridgeCfg.port, bridgeCfg.token, json)
        && parseData(json, data)) {
      haveData = true;
      lastEpoch = nowEpoch();
      saveSnapshot(json, lastEpoch);
      Serial.println("[main] data.json actualizado desde el bridge");
      render();
      lastRenderMs = ms;
    } else {
      Serial.println("[main] fetch fallido; sigo con el ultimo snapshot");
    }
  }
  // ponytail: re-render completo cada 10s (reinicia el gif); render parcial si molesta
  if (ms - lastRenderMs >= 10000) {
    lastRenderMs = ms;
    render();
  }
  delay(30);
}
