#pragma once
#include <string>
// Acceso a LittleFS (solo hardware; los assets y config viven ahí).
bool storeBegin();                        // monta LittleFS; false si falla el mount
std::string storeRead(const char* path);  // contenido del archivo; "" si no existe
