#pragma once
#include <string>
// GET http://<addr>:<port>/data.json[?k=token]; addr = ip si está, si no host resuelto por mDNS.
// true + body en outJson si respondió 200.
bool bridgeFetch(const std::string& host, const std::string& ip, int port,
                 const std::string& token, std::string& outJson);
