#include "framework.h"
#include "layout.h"
int main(){
  const char* cfg = R"({"widgets":[
    {"id":"w1","type":"uso_semanal","x":0,"y":24,"w":220,"h":20,
     "options":{"max_tokens":80000000,"string_value":"80000000","too_low":0}},
    {"id":"w2","type":"reloj","x":260,"y":0,"w":60,"h":16},
    {"id":"bad","type":"texto","x":300,"y":0,"w":100,"h":16},
    {"id":"img","type":"imagen","x":8,"y":8,"w":64,"h":64,"options":{"path":"/gato.jpg"}}
  ]})";
  std::vector<Widget> ws;
  CHECK(parseLayout(cfg, ws));
  CHECK_EQ((int)ws.size(), 4);
  CHECK(ws[0].type=="uso_semanal");
  CHECK(inBounds(ws[1]));         // 260+60=320 ok
  CHECK(!inBounds(ws[2]));        // 300+100=400 se sale de 320
  // optStr: saca un string de las options serializadas
  CHECK(optStr(ws[3], "path") == "/gato.jpg");
  CHECK(optStr(ws[3], "no-existe") == "");
  CHECK(optStr(ws[0], "path") == "");   // widget sin options
  CHECK_EQ(optLong(ws[0], "max_tokens", 100000000L, 1L, 2000000000L), 80000000L);
  CHECK_EQ(optLong(ws[0], "missing", 100000000L, 1L, 2000000000L), 100000000L);
  CHECK_EQ(optLong(ws[0], "string_value", 100000000L, 1L, 2000000000L), 100000000L);
  CHECK_EQ(optLong(ws[0], "too_low", 100000000L, 1L, 2000000000L), 100000000L);
  // visible: true por defecto, false explícito y tipos inválidos rechazados
  std::vector<Widget> visibility;
  CHECK(parseLayout(R"({"widgets":[
    {"id":"default","type":"texto","x":0,"y":0,"w":1,"h":1},
    {"id":"hidden","type":"texto","x":1,"y":0,"w":1,"h":1,"visible":false}
  ]})", visibility));
  CHECK_EQ((int)visibility.size(), 2);
  CHECK(visibility[0].visible);
  CHECK(!visibility[1].visible);
  CHECK(!parseLayout(R"({"widgets":[
    {"id":"bad-visible","type":"texto","x":0,"y":0,"w":1,"h":1,"visible":"false"}
  ]})", visibility));
  CHECK(!parseLayout("{", visibility));

  // Compatibilidad: el widget combinado anterior se expande a dos resets
  // independientes, con exactamente el mismo tamaño y opciones visuales.
  std::vector<Widget> migratedResets;
  CHECK(parseLayout(R"({"widgets":[
    {"id":"reset","type":"reset_countdown","x":8,"y":120,"w":260,"h":20,
     "visible":false,"options":{"accent":"orange"}}
  ]})", migratedResets));
  CHECK_EQ((int)migratedResets.size(), 2);
  if (migratedResets.size() == 2) {
    CHECK(migratedResets[0].id == "reset-diario");
    CHECK(migratedResets[0].type == "reset_diario");
    CHECK(migratedResets[1].id == "reset-semanal");
    CHECK(migratedResets[1].type == "reset_semanal");
    CHECK_EQ(migratedResets[0].x, migratedResets[1].x);
    CHECK_EQ(migratedResets[0].w, migratedResets[1].w);
    CHECK_EQ(migratedResets[0].h, migratedResets[1].h);
    CHECK_EQ(migratedResets[0].y, 120);
    CHECK_EQ(migratedResets[1].y, 144);
    CHECK(!migratedResets[0].visible && !migratedResets[1].visible);
    CHECK(migratedResets[0].opt == migratedResets[1].opt);
  }

  // Los tipos nuevos ya separados no se duplican ni cambian de geometría.
  std::vector<Widget> explicitResets;
  CHECK(parseLayout(R"({"widgets":[
    {"id":"daily","type":"reset_diario","x":8,"y":120,"w":260,"h":20},
    {"id":"weekly","type":"reset_semanal","x":8,"y":144,"w":260,"h":20}
  ]})", explicitResets));
  CHECK_EQ((int)explicitResets.size(), 2);
  if (explicitResets.size() == 2) {
    CHECK(explicitResets[0].id == "daily");
    CHECK(explicitResets[1].id == "weekly");
    CHECK_EQ(explicitResets[0].w, explicitResets[1].w);
    CHECK_EQ(explicitResets[0].h, explicitResets[1].h);
  }

  // Si no cabe debajo, la migración ubica el segundo widget arriba sin salirse.
  std::vector<Widget> bottomReset;
  CHECK(parseLayout(R"({"widgets":[
    {"id":"reset","type":"reset_countdown","x":8,"y":216,"w":260,"h":20}
  ]})", bottomReset));
  CHECK_EQ((int)bottomReset.size(), 2);
  if (bottomReset.size() == 2) {
    CHECK_EQ(bottomReset[0].y, 216);
    CHECK_EQ(bottomReset[1].y, 192);
    CHECK(inBounds(bottomReset[0]));
    CHECK(inBounds(bottomReset[1]));
  }

  // parseWifiNets: redes {ssid,pass} del config.json
  const char* cfgWifi = R"({"wifi":[{"ssid":"casa","pass":"secreta"},{"ssid":"taller","pass":""}]})";
  std::vector<std::pair<std::string,std::string>> nets;
  CHECK(parseWifiNets(cfgWifi, nets));
  CHECK_EQ((int)nets.size(), 2);
  CHECK(nets[0].first=="casa" && nets[0].second=="secreta");
  CHECK(nets[1].first=="taller" && nets[1].second=="");
  nets.clear();
  CHECK(parseWifiNets(R"({"widgets":[]})", nets));   // sin sección wifi → ok, lista vacía
  CHECK_EQ((int)nets.size(), 0);
  CHECK(!parseWifiNets("basura", nets));
  // parseBridgeCfg: sección bridge con defaults
  BridgeCfg bc;
  CHECK(parseBridgeCfg(R"({"bridge":{"host":"claude-bridge.local","ip":"","port":8787,"token":"t1","poll_seconds":30}})", bc));
  CHECK(bc.host=="claude-bridge.local" && bc.ip=="" && bc.token=="t1");
  CHECK_EQ(bc.port, 8787);
  CHECK_EQ(bc.pollSeconds, 30);
  BridgeCfg bc2;
  CHECK(parseBridgeCfg(R"({"widgets":[]})", bc2));   // sin sección → defaults
  CHECK(bc2.host=="claude-bridge.local");
  CHECK_EQ(bc2.port, 8787);
  CHECK_EQ(bc2.pollSeconds, 60);
  CHECK(!parseBridgeCfg("basura", bc2));

  BridgeCfg invalidLow;
  CHECK(parseBridgeCfg(R"({"bridge":{"port":0,"poll_seconds":0}})", invalidLow));
  CHECK_EQ(invalidLow.port, 8787);
  CHECK_EQ(invalidLow.pollSeconds, 60);
  BridgeCfg invalidHigh;
  CHECK(parseBridgeCfg(R"({"bridge":{"port":65536,"poll_seconds":3601}})", invalidHigh));
  CHECK_EQ(invalidHigh.port, 8787);
  CHECK_EQ(invalidHigh.pollSeconds, 60);
  BridgeCfg invalidTypes;
  CHECK(parseBridgeCfg(R"({"bridge":{"port":"80","poll_seconds":5.5}})", invalidTypes));
  CHECK_EQ(invalidTypes.port, 8787);
  CHECK_EQ(invalidTypes.pollSeconds, 60);
  BridgeCfg validBounds;
  CHECK(parseBridgeCfg(R"({"bridge":{"port":1,"poll_seconds":3600}})", validBounds));
  CHECK_EQ(validBounds.port, 1);
  CHECK_EQ(validBounds.pollSeconds, 3600);
  RUN_DONE();
}
