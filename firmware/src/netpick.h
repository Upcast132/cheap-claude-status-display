#pragma once
#include <string>
#include <vector>
struct ScanItem { std::string ssid; int rssi; };
std::string pickBest(const std::vector<std::string>& known, const std::vector<ScanItem>& scan);
