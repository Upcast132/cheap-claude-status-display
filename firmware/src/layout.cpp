#include "layout.h"
#include "resetwidgets.h"
#include <ArduinoJson.h>
bool inBounds(const Widget& w){
  return w.x>=0 && w.y>=0 && w.w>0 && w.h>0 && w.x+w.w<=SCREEN_W && w.y+w.h<=SCREEN_H;
}
std::string optStr(const Widget& w, const char* key){
  if (w.opt.empty()) return "";
  JsonDocument doc;
  if (deserializeJson(doc, w.opt)) return "";
  return std::string(doc[key] | "");
}
long optLong(const Widget& w, const char* key, long fallback,
             long minimum, long maximum){
  if (w.opt.empty()) return fallback;
  JsonDocument doc;
  if (deserializeJson(doc, w.opt)) return fallback;
  JsonVariantConst value=doc[key];
  if (!value.is<long>()) return fallback;
  long parsed=value.as<long>();
  return parsed>=minimum && parsed<=maximum ? parsed : fallback;
}
bool parseWifiNets(const std::string& json, std::vector<std::pair<std::string,std::string>>& out){
  JsonDocument doc;
  if (deserializeJson(doc, json)) return false;
  out.clear();
  for (JsonObjectConst o : doc["wifi"].as<JsonArrayConst>())
    out.push_back({std::string(o["ssid"]|""), std::string(o["pass"]|"")});
  return true;
}
static int boundedInt(JsonVariantConst value, int fallback, int minimum, int maximum){
  if (!value.is<int>()) return fallback;
  int parsed = value.as<int>();
  return parsed >= minimum && parsed <= maximum ? parsed : fallback;
}
bool parseBridgeCfg(const std::string& json, BridgeCfg& out){
  JsonDocument doc;
  if (deserializeJson(doc, json)) return false;
  JsonObjectConst b = doc["bridge"].as<JsonObjectConst>();
  out = BridgeCfg{};
  out.host = b["host"] | "claude-bridge.local";
  out.ip = std::string(b["ip"] | "");
  out.token = std::string(b["token"] | "");
  out.port = boundedInt(b["port"], 8787, 1, 65535);
  out.pollSeconds = boundedInt(b["poll_seconds"], 60, 5, 3600);
  return true;
}
bool parseLayout(const std::string& json, std::vector<Widget>& out){
  JsonDocument doc;
  if (deserializeJson(doc, json)) return false;
  out.clear();
  for (JsonObjectConst o : doc["widgets"].as<JsonArrayConst>()){
    Widget w;
    JsonVariantConst visible=o["visible"];
    if (!visible.isUnbound()){
      if (!visible.is<bool>()) return false;
      w.visible=visible.as<bool>();
    }
    w.id=std::string(o["id"]|""); w.type=std::string(o["type"]|"");
    w.x=o["x"]|0; w.y=o["y"]|0; w.w=o["w"]|0; w.h=o["h"]|0;
    if (o["options"].is<JsonObjectConst>()){ std::string s; serializeJson(o["options"], s); w.opt=s; }
    if (w.type == LEGACY_RESET_WIDGET_TYPE) {
      Widget daily = w;
      daily.id = migratedResetId(w.id, "diario");
      daily.type = DAILY_RESET_WIDGET_TYPE;
      out.push_back(daily);

      Widget weekly = w;
      weekly.id = migratedResetId(w.id, "semanal");
      weekly.type = WEEKLY_RESET_WIDGET_TYPE;
      weekly.y = migratedWeeklyResetY(w.y, w.h, SCREEN_H);
      out.push_back(weekly);
    } else {
      out.push_back(w);
    }
  }
  return true;
}
