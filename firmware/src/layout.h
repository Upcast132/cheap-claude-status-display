#pragma once
#include <string>
#include <utility>
#include <vector>
struct Widget { std::string id, type; int x=0,y=0,w=0,h=0; std::string opt; bool visible=true; };
const int SCREEN_W=320, SCREEN_H=240;
bool parseLayout(const std::string& configJson, std::vector<Widget>& out);
bool inBounds(const Widget& w);
std::string optStr(const Widget& w, const char* key);  // string de options; "" si no está
long optLong(const Widget& w, const char* key, long fallback,
             long minimum, long maximum);
// redes {ssid,pass} de la sección wifi del config.json; false solo si el JSON es inválido
bool parseWifiNets(const std::string& configJson, std::vector<std::pair<std::string,std::string>>& out);
struct BridgeCfg { std::string host="claude-bridge.local", ip, token; int port=8787, pollSeconds=60; };
bool parseBridgeCfg(const std::string& configJson, BridgeCfg& out);  // defaults si falta la sección
