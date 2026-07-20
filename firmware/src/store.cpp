#include "store.h"
#include <LittleFS.h>

bool storeBegin() {
  if (!LittleFS.begin(false)) {
    Serial.println("[store] fallo al montar LittleFS");
    return false;
  }
  return true;
}

std::string storeRead(const char* path) {
  File f = LittleFS.open(path, "r");
  if (!f) return "";
  std::string s;
  s.reserve(f.size());
  while (f.available()) s.push_back((char)f.read());
  f.close();
  return s;
}

bool storeWrite(const char* path, const std::string& content) {
  File f = LittleFS.open(path, "w");
  if (!f) return false;
  size_t n = f.write((const uint8_t*)content.data(), content.size());
  f.close();
  return n == content.size();
}

void saveSnapshot(const std::string& json, long epoch) {
  storeWrite("/snapshot.json", json);
  storeWrite("/snapshot.epoch", std::to_string(epoch));
}

bool loadSnapshot(std::string& json, long& epoch) {
  json = storeRead("/snapshot.json");
  if (json.empty()) return false;
  std::string e = storeRead("/snapshot.epoch");
  epoch = e.empty() ? 0 : atol(e.c_str());
  return true;
}
