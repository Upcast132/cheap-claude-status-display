#pragma once
#include <string>
// Acceso a LittleFS (solo hardware; los assets y config viven ahí).
bool storeBegin();                        // monta LittleFS; false si falla el mount
std::string storeRead(const char* path);  // contenido del archivo; "" si no existe
bool storeWrite(const char* path, const std::string& content);
// Publica mediante rename: una escritura/commit fallido conserva el archivo previo.
bool storeWriteAtomic(const char* path, const std::string& content);
// snapshot: último data.json recibido + epoch de recepción
void saveSnapshot(const std::string& json, long epoch);
bool loadSnapshot(std::string& json, long& epoch);   // false si no hay snapshot
