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
  d.topModelDisplay = s(doc["top_model"]["display"]); if(d.topModelDisplay.empty()) d.topModelDisplay="-";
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
