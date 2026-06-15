#pragma once
#include <string>
struct ClaudeData {
  std::string generatedAt;
  long dailyTokens=0, dailyInput=0, dailyOutput=0; double dailyCost=0;
  long weeklyTokens=0; double weeklyCost=0;
  std::string topModelId, topModelDisplay="-"; double topShare=0;
  int sessionsToday=0;
  bool block5hAvailable=false; std::string block5hEndsAt;
  bool weeklyAvailable=false;  std::string weeklyEndsAt;
  bool limitAvailable=false;   int weeklyPct=0;
};
bool parseData(const std::string& json, ClaudeData& out);
