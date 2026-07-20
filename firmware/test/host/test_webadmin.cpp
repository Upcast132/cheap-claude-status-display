#include "framework.h"
#include "webadmin.h"
#include <ArduinoJson.h>
#include <string>

static JsonDocument parseResult(const WebAdminResult& result) {
  JsonDocument doc;
  CHECK(result.ok());
  CHECK(!deserializeJson(doc, result.json));
  return doc;
}

static void checkBadAsset(const std::string& name) {
  AssetNameResult result = webadminAssetName(name);
  CHECK(!result.ok());
  CHECK(result.path.empty());
}

static void checkBadWifi(const std::string& body) {
  WebAdminResult result = webadminWifiUpsert("{}", body);
  CHECK(result.error == WebAdminError::InvalidInput);
  CHECK(result.json.empty());
}

int main() {
  AssetNameResult gif = webadminAssetName("estado-01.gif");
  CHECK(gif.ok());
  CHECK(gif.name == "estado-01.gif");
  CHECK(gif.path == "/estado-01.gif");
  CHECK(webadminAssetName("FOTO.JPEG").ok());

  checkBadAsset("");
  checkBadAsset(".oculto.gif");
  checkBadAsset("../escape.gif");
  checkBadAsset("carpeta/foto.jpg");
  checkBadAsset("carpeta\\foto.jpg");
  checkBadAsset("foto.png");
  checkBadAsset("foto gif.gif");
  checkBadAsset("index.html");
  checkBadAsset(std::string(65, 'a') + ".gif");

  const std::string stored = R"({
    "bridge":{"host":"claude-bridge.local","token":"secreto"},
    "wifi":[
      {"ssid":"casa","pass":"clave-vieja","priority":7},
      {"ssid":"oficina","pass":"clave-oficina"},
      {"ssid":"casa","pass":"duplicada"}
    ],
    "display":{"brightness":73},
    "mystery":{"keep":true},
    "widgets":[]
  })";

  WebAdminResult preserved = webadminWifiUpsert(
    stored, R"({"ssid":"casa","pass":""})");
  JsonDocument preservedDoc = parseResult(preserved);
  CHECK(std::string(preservedDoc["bridge"]["token"] | "") == "secreto");
  CHECK_EQ(preservedDoc["display"]["brightness"].as<int>(), 73);
  CHECK(preservedDoc["mystery"]["keep"].as<bool>());
  CHECK_EQ(preservedDoc["wifi"].size(), 2U);
  CHECK(std::string(preservedDoc["wifi"][0]["ssid"] | "") == "casa");
  CHECK(std::string(preservedDoc["wifi"][0]["pass"] | "") == "clave-vieja");
  CHECK_EQ(preservedDoc["wifi"][0]["priority"].as<int>(), 7);

  WebAdminResult replaced = webadminWifiUpsert(
    stored, R"({"ssid":"casa","pass":"clave-nueva"})");
  JsonDocument replacedDoc = parseResult(replaced);
  CHECK(std::string(replacedDoc["wifi"][0]["pass"] | "") == "clave-nueva");
  CHECK_EQ(replacedDoc["wifi"].size(), 2U);

  WebAdminResult addedOpen = webadminWifiUpsert(
    stored, R"({"ssid":"invitados","pass":""})");
  JsonDocument addedOpenDoc = parseResult(addedOpen);
  CHECK_EQ(addedOpenDoc["wifi"].size(), 4U);
  CHECK(std::string(addedOpenDoc["wifi"][3]["ssid"] | "") == "invitados");
  CHECK(std::string(addedOpenDoc["wifi"][3]["pass"] | "missing") == "");

  WebAdminResult addedProtected = webadminWifiUpsert(
    "{}", R"({"ssid":"movil","pass":"12345678"})");
  JsonDocument addedProtectedDoc = parseResult(addedProtected);
  CHECK_EQ(addedProtectedDoc["wifi"].size(), 1U);
  CHECK(std::string(addedProtectedDoc["wifi"][0]["pass"] | "") == "12345678");

  WebAdminResult nullDefaults = webadminWifiUpsert(
    R"({"wifi":null,"keep":1})", R"({"ssid":"abierta","pass":""})");
  JsonDocument nullDefaultsDoc = parseResult(nullDefaults);
  CHECK_EQ(nullDefaultsDoc["wifi"].size(), 1U);
  CHECK_EQ(nullDefaultsDoc["keep"].as<int>(), 1);

  WebAdminResult nullStoredPass = webadminWifiUpsert(
    R"({"wifi":[{"ssid":"abierta","pass":null}]})",
    R"({"ssid":"abierta","pass":""})");
  CHECK(nullStoredPass.ok());

  checkBadWifi("{}");
  checkBadWifi(R"({"ssid":"","pass":""})");
  checkBadWifi(R"({"ssid":"casa","pass":7})");
  checkBadWifi(R"({"ssid":"casa","pass":"corta"})");
  checkBadWifi(std::string("{\"ssid\":\"") + std::string(33, 's') + "\",\"pass\":\"\"}");
  checkBadWifi(std::string("{\"ssid\":\"casa\",\"pass\":\"") + std::string(64, 'p') + "\"}");
  CHECK(webadminWifiUpsert("{", R"({"ssid":"casa","pass":""})").error ==
        WebAdminError::InvalidJson);
  CHECK(webadminWifiUpsert("[]", R"({"ssid":"casa","pass":""})").error ==
        WebAdminError::InvalidRoot);

  std::string full = R"({"wifi":[)";
  for (int i = 0; i < 16; ++i) {
    if (i) full += ',';
    full += "{\"ssid\":\"red" + std::to_string(i) + "\",\"pass\":\"\"}";
  }
  full += "]}";
  CHECK(webadminWifiUpsert(full, R"({"ssid":"extra","pass":""})").error ==
        WebAdminError::LimitReached);
  CHECK(webadminWifiUpsert(full, R"({"ssid":"red0","pass":"12345678"})").ok());

  WebAdminResult removed = webadminWifiDelete(stored, "casa");
  JsonDocument removedDoc = parseResult(removed);
  CHECK_EQ(removedDoc["wifi"].size(), 1U);
  CHECK(std::string(removedDoc["wifi"][0]["ssid"] | "") == "oficina");
  CHECK(std::string(removedDoc["bridge"]["token"] | "") == "secreto");
  CHECK(webadminWifiDelete(stored, "ausente").error == WebAdminError::NotFound);
  CHECK(webadminWifiDelete(stored, "").error == WebAdminError::InvalidInput);

  RUN_DONE();
}
