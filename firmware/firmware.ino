#include <vector>
#include "src/display.h"
#include "src/widgets.h"
#include "src/model.h"
#include "src/layout.h"
#include "src/store.h"
#include "src/wifimgr.h"

// F9 — WiFi desde config.json + render de widgets con datos de muestra.
static const char* SAMPLE_DATA = R"({"generated_at":"2026-06-14T13:00:00Z","daily":{"tokens":1200000,"input":0,"output":0,"cost_usd":5.2},"weekly":{"tokens":1920000,"cost_usd":9.3},"top_model":{"id":"claude-opus-4-8","display":"Opus 4.8","share":0.87},"sessions_today":2,"reset":{"block5h":{"ends_at":"2026-06-14T15:00:00Z","available":true},"weekly":{"available":false}},"limit":{"weekly_pct":63,"available":true}})";

void setup() {
  Serial.begin(115200);
  displayBegin();
  storeBegin();

  std::string cfg = storeRead("/config.json");
  if (cfg.empty()) {
    Serial.println("[main] sin /config.json; uso config.example.json");
    cfg = storeRead("/config.example.json");
  }

  std::vector<std::pair<std::string, std::string>> nets;
  parseWifiNets(cfg, nets);
  if (!wifiConnectKnown(nets, 15000)) {
    startCaptivePortal("CYD-Claude");
  }

  ClaudeData d; parseData(SAMPLE_DATA, d);
  std::vector<Widget> ws; parseLayout(cfg, ws);
  long now = 1781490000, last = now - 120;
  renderWidgets(ws, d, now, last);
  Serial.println("widgets de muestra dibujados");
}

void loop() {
  captivePortalTick();
  gifTick();
  delay(30);
}
