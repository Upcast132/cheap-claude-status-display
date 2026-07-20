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
