#include "bridge.h"
#include <WiFi.h>
#include <ESPmDNS.h>
#include <HTTPClient.h>

static String resolveMdns(const std::string& host) {
  static bool mdnsUp = false;
  if (!mdnsUp) mdnsUp = MDNS.begin("cyd-claude");
  std::string h = host;
  const std::string suf = ".local";
  if (h.size() > suf.size() && h.compare(h.size() - suf.size(), suf.size(), suf) == 0)
    h = h.substr(0, h.size() - suf.size());
  IPAddress a = MDNS.queryHost(h.c_str(), 3000);
  if (a == IPAddress()) return "";
  return a.toString();
}

bool bridgeFetch(const std::string& host, const std::string& ip, int port,
                 const std::string& token, std::string& outJson) {
  if (WiFi.status() != WL_CONNECTED) return false;
  String addr = ip.empty() ? resolveMdns(host) : String(ip.c_str());
  if (addr.isEmpty()) {
    Serial.println("[bridge] no pude resolver la direccion del bridge");
    return false;
  }
  String url = "http://" + addr + ":" + String(port) + "/data.json";
  if (!token.empty()) url += "?k=" + String(token.c_str());
  HTTPClient http;
  http.setConnectTimeout(3000);
  http.setTimeout(5000);
  if (!http.begin(url)) return false;
  int code = http.GET();
  bool ok = (code == 200);
  if (ok) outJson = std::string(http.getString().c_str());
  else Serial.printf("[bridge] GET fallo: %d\n", code);
  http.end();
  return ok;
}
