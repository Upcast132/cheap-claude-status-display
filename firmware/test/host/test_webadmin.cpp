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
  // El overhead multipart no consume LittleFS: decide únicamente cada chunk real.
  const std::size_t freeBytes = 1000;
  const std::size_t fileBytes = 900;
  const std::size_t multipartContentLength = 1150;
  CHECK(fileBytes <= freeBytes);
  CHECK(multipartContentLength > freeBytes);
  CHECK(webadminUploadChunkFits(freeBytes, fileBytes));
  CHECK(!webadminUploadChunkFits(freeBytes, freeBytes + 1));

  WebAssetUploadGate normalUpload;
  CHECK(webadminUploadBeginPart(normalUpload));
  CHECK(webadminUploadAcceptChunk(normalUpload, 0, 400, true));
  CHECK(!webadminUploadPublishable(normalUpload));
  CHECK(webadminUploadCompleteRequest(normalUpload));
  CHECK(webadminUploadPublishable(normalUpload));

  WebAssetUploadGate truncatedUpload;
  CHECK(webadminUploadBeginPart(truncatedUpload));
  CHECK(webadminUploadAcceptChunk(truncatedUpload, 0, 400, true));
  CHECK(!webadminUploadPublishable(truncatedUpload));

  WebAssetUploadGate doubleUpload;
  CHECK(webadminUploadBeginPart(doubleUpload));
  CHECK(webadminUploadAcceptChunk(doubleUpload, 0, 200, true));
  CHECK(!webadminUploadBeginPart(doubleUpload));
  CHECK(!webadminUploadCompleteRequest(doubleUpload));
  CHECK(!webadminUploadPublishable(doubleUpload));

  const std::string referencedAssets = R"({
    "widgets":[
      {"type":"imagen","options":{"path":"/foto.jpg"}},
      {"type":"gif","options":{"path":"anim.gif"}},
      {"type":"desconocido","options":{"path":"/ignorado.gif"}},
      {"type":"imagen","options":{"otro":"/sin-path.jpg"}}
    ]
  })";
  CHECK(webadminAssetReference(referencedAssets, "/foto.jpg") ==
        WebAssetReference::Referenced);
  CHECK(webadminAssetReference(referencedAssets, "/anim.gif") ==
        WebAssetReference::Referenced);
  CHECK(webadminAssetReference(referencedAssets, "/ignorado.gif") ==
        WebAssetReference::NotReferenced);
  CHECK(webadminAssetReference(referencedAssets, "/sin-path.jpg") ==
        WebAssetReference::NotReferenced);
  CHECK(webadminAssetReference(R"({"widgets":[]})", "/foto.jpg") ==
        WebAssetReference::NotReferenced);
  CHECK(webadminAssetReference("{", "/foto.jpg") ==
        WebAssetReference::InvalidConfig);
  CHECK(webadminAssetReference(R"({"widgets":"mal"})", "/foto.jpg") ==
        WebAssetReference::InvalidConfig);
  CHECK(webadminAssetReference(
          R"({"widgets":[{"type":"gif","options":{"path":7}}]})",
          "/anim.gif") == WebAssetReference::InvalidConfig);

  CHECK(webadminIsUploadTempPath("/.upload-00000001.tmp"));
  CHECK(webadminIsUploadTempPath("/.upload-deadBEEF.tmp"));
  CHECK(!webadminIsUploadTempPath("/.upload-1.tmp"));
  CHECK(!webadminIsUploadTempPath("/.upload-gggggggg.tmp"));
  CHECK(!webadminIsUploadTempPath("/.upload-00000001.tmp.bak"));
  CHECK(!webadminIsUploadTempPath("/config.json.tmp"));
  CHECK(!webadminIsUploadTempPath("/dir/.upload-00000001.tmp"));

  AssetNameResult gif = webadminAssetName("estado-01.gif");
  CHECK(gif.ok());
  CHECK(gif.name == "estado-01.gif");
  CHECK(gif.path == "/estado-01.gif");
  CHECK(webadminAssetName("FOTO.JPEG").ok());

  // Una URL pública de asset se normaliza al mismo nombre/path seguro que usa
  // la API. Otras rutas siguen reservadas para API o portal cautivo.
  AssetNameResult publicJpg = webadminAssetUrlPath("/gato.jpg");
  CHECK(publicJpg.ok());
  CHECK(publicJpg.name == "gato.jpg");
  CHECK(publicJpg.path == "/gato.jpg");
  AssetNameResult publicGif = webadminAssetUrlPath("/estado-01.gif");
  CHECK(publicGif.ok());
  CHECK(publicGif.name == "estado-01.gif");
  CHECK(!webadminAssetUrlPath("").ok());
  CHECK(!webadminAssetUrlPath("/").ok());
  CHECK(!webadminAssetUrlPath("gato.jpg").ok());
  CHECK(!webadminAssetUrlPath("/carpeta/gato.jpg").ok());
  CHECK(!webadminAssetUrlPath("/config.json").ok());
  CHECK(!webadminAssetUrlPath("/api/assets").ok());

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
