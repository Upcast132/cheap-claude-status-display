#include "store.h"
#include <LittleFS.h>

bool storeBegin() {
  if (!LittleFS.begin(false)) {
    Serial.println("[store] fallo al montar LittleFS");
    return false;
  }
  return true;
}
