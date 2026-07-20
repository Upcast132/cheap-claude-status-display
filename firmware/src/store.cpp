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

bool storeWriteAtomic(const char* path, const std::string& content) {
  if (path == nullptr || path[0] != '/') return false;
  const std::string tempPath = std::string(path) + ".tmp";
  if (LittleFS.exists(tempPath.c_str()) &&
      !LittleFS.remove(tempPath.c_str()))
    return false;

  File temp = LittleFS.open(tempPath.c_str(), "w");
  if (!temp) return false;
  const size_t written =
    temp.write(reinterpret_cast<const uint8_t*>(content.data()), content.size());
  temp.flush();
  temp.close();
  if (written != content.size()) {
    LittleFS.remove(tempPath.c_str());
    return false;
  }

  File verify = LittleFS.open(tempPath.c_str(), "r");
  const bool complete = verify && verify.size() == content.size();
  if (verify) verify.close();
  if (!complete || !LittleFS.rename(tempPath.c_str(), path)) {
    LittleFS.remove(tempPath.c_str());
    return false;
  }
  return true;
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
