#include "netpick.h"
#include <algorithm>
std::string pickBest(const std::vector<std::string>& known, const std::vector<ScanItem>& scan){
  std::string best; int bestR=-1000;
  for (const auto& it : scan){
    if (std::find(known.begin(),known.end(),it.ssid)!=known.end() && it.rssi>bestR){ bestR=it.rssi; best=it.ssid; }
  }
  return best;
}
