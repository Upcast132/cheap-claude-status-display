#pragma once
#include <string>
#include <utility>
#include <vector>
// Conecta a la mejor red conocida del escaneo (por RSSI, ver netpick). true si conectó.
bool wifiConnectKnown(const std::vector<std::pair<std::string,std::string>>& nets, uint32_t timeoutMs);
// AP + DNS cautivo para configurar WiFi fuera de casa.
void startCaptivePortal(const char* apSsid);
void captivePortalTick();   // llamar en loop() mientras el portal esté activo
