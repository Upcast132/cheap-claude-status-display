#include "wifimgr.h"
#include "netpick.h"
#include <WiFi.h>
#include <DNSServer.h>

static DNSServer dns;
static bool portalActive = false;

bool wifiConnectKnown(const std::vector<std::pair<std::string,std::string>>& nets, uint32_t timeoutMs) {
  if (nets.empty()) return false;
  WiFi.mode(WIFI_STA);
  int n = WiFi.scanNetworks();
  std::vector<ScanItem> scan;
  for (int i = 0; i < n; i++)
    scan.push_back({std::string(WiFi.SSID(i).c_str()), (int)WiFi.RSSI(i)});
  std::vector<std::string> known;
  for (auto& p : nets) known.push_back(p.first);
  std::string best = pickBest(known, scan);
  if (best.empty()) {
    Serial.println("[wifi] ninguna red conocida en el escaneo");
    return false;
  }
  const std::string* pass = nullptr;
  for (auto& p : nets) if (p.first == best) { pass = &p.second; break; }
  Serial.printf("[wifi] conectando a %s...\n", best.c_str());
  WiFi.begin(best.c_str(), pass->c_str());
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < timeoutMs) delay(100);
  if (WiFi.status() == WL_CONNECTED) {
    Serial.printf("[wifi] conectado, IP %s\n", WiFi.localIP().toString().c_str());
    return true;
  }
  Serial.println("[wifi] timeout de conexion");
  return false;
}

void startCaptivePortal(const char* apSsid) {
  WiFi.mode(WIFI_AP);
  WiFi.softAP(apSsid);
  dns.start(53, "*", WiFi.softAPIP());
  portalActive = true;
  Serial.printf("[wifi] portal cautivo activo: AP %s, IP %s\n", apSsid, WiFi.softAPIP().toString().c_str());
}

void captivePortalTick() {
  if (portalActive) dns.processNextRequest();
}
