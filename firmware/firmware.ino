#include <vector>
#include "src/display.h"
#include "src/widgets.h"
#include "src/model.h"
#include "src/layout.h"
#include "src/store.h"

// F7/F8 — renderer de widgets (datos + imagen/gif) con muestra para verificar en la placa.
void setup() {
  Serial.begin(115200);
  displayBegin();
  storeBegin();
  const char* data = R"({"generated_at":"2026-06-14T13:00:00Z","daily":{"tokens":1200000,"input":0,"output":0,"cost_usd":5.2},"weekly":{"tokens":1920000,"cost_usd":9.3},"top_model":{"id":"claude-opus-4-8","display":"Opus 4.8","share":0.87},"sessions_today":2,"reset":{"block5h":{"ends_at":"2026-06-14T15:00:00Z","available":true},"weekly":{"available":false}},"limit":{"weekly_pct":63,"available":true}})";
  const char* cfg = R"({"widgets":[
    {"id":"a","type":"modelo_top","x":8,"y":8,"w":200,"h":16},
    {"id":"b","type":"uso_semanal","x":8,"y":56,"w":220,"h":18},
    {"id":"c","type":"uso_diario","x":8,"y":90,"w":200,"h":16},
    {"id":"d","type":"reset_countdown","x":8,"y":120,"w":260,"h":16},
    {"id":"e","type":"ultima_actualizacion","x":8,"y":220,"w":200,"h":12},
    {"id":"f","type":"imagen","x":240,"y":8,"w":64,"h":64,"options":{"path":"/gato.jpg"}},
    {"id":"g","type":"gif","x":248,"y":160,"w":48,"h":48,"options":{"path":"/pelota.gif"}}]})";
  ClaudeData d; parseData(data, d);
  std::vector<Widget> ws; parseLayout(cfg, ws);
  long now = 1781490000, last = now - 120;
  renderWidgets(ws, d, now, last);
  Serial.println("widgets de muestra dibujados");
}

void loop() {
  gifTick();
  delay(30);
}
