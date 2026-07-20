#pragma once
// Servidor web async (puerto 80): sirve la web de config de LittleFS + API.
void webuiBegin();
// true una sola vez tras un POST /api/config (el loop recarga layout/bridge y re-renderiza).
bool webuiConfigDirty();
