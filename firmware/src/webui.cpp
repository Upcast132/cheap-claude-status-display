#include "webui.h"
#include "store.h"
#include "webadmin.h"
#include "webconfig.h"
#include "jpegcheck.h"
#include "led.h"
#include <WiFi.h>
#include <LittleFS.h>
#include <ESPAsyncWebServer.h>
#include <ArduinoJson.h>
#include <FS.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>
#include <utility>
#include <vector>

#define FW_VERSION "0.1.0"

static AsyncWebServer server(80);
static std::atomic<bool> configDirty{false};
static std::atomic<uint32_t> uploadSequence{0};
static SemaphoreHandle_t assetMutex = nullptr;
static SemaphoreHandle_t configMutex = nullptr;
static std::vector<std::string> reservedAssets;
static constexpr size_t LED_API_MAX_BODY_BYTES = 128;

class SemaphoreGuard {
public:
  explicit SemaphoreGuard(SemaphoreHandle_t handle) : handle_(handle) {
    locked_ = handle_ != nullptr &&
      xSemaphoreTake(handle_, portMAX_DELAY) == pdTRUE;
  }
  ~SemaphoreGuard() {
    if (locked_) xSemaphoreGive(handle_);
  }
  bool locked() const { return locked_; }

private:
  SemaphoreHandle_t handle_ = nullptr;
  bool locked_ = false;
};

bool webuiConfigDirty() {
  return configDirty.exchange(false, std::memory_order_acq_rel);
}

static void sendJson(AsyncWebServerRequest* req, int status, const char* body) {
  AsyncWebServerResponse* response = req->beginResponse(status, "application/json", body);
  response->addHeader("Cache-Control", "no-store");
  req->send(response);
}

static void sendJson(AsyncWebServerRequest* req, int status,
                     const std::string& body) {
  sendJson(req, status, body.c_str());
}

static void sendIndex(AsyncWebServerRequest* req) {
  AsyncWebServerResponse* response =
    req->beginResponse(LittleFS, "/index.html", "text/html");
  if (response == nullptr) {
    req->send(404, "text/plain", "index.html no encontrado");
    return;
  }
  response->addHeader("Cache-Control", "no-store");
  req->send(response);
}

static std::string readStoredConfig() {
  std::string config = storeRead("/config.json");
  if (config.empty()) config = storeRead("/config.default.json");
  if (config.empty()) config = storeRead("/config.example.json");
  return config;
}

static void sendConfigError(AsyncWebServerRequest* req,
                            const WebConfigResult& result) {
  int status = 500;
  if (result.error == WebConfigError::InvalidJson ||
      result.error == WebConfigError::InvalidRoot)
    status = 400;
  else if (result.error == WebConfigError::InvalidSchema)
    status = 422;
  std::string body = "{\"ok\":false,\"error\":\"";
  body += result.message;
  body += "\"}";
  sendJson(req, status, body.c_str());
}

static bool isJsonContentType(const String& value) {
  int separator = value.indexOf(';');
  String mediaType = separator < 0 ? value : value.substring(0, separator);
  mediaType.trim();
  return mediaType.equalsIgnoreCase("application/json");
}

static void collectConfigBody(AsyncWebServerRequest* req, uint8_t* data,
                              size_t len, size_t index, size_t total) {
  if (total == 0 || total > WEB_CONFIG_MAX_BYTES) return;
  if (index > total || len > total - index) return;

  if (index == 0) {
    req->_tempObject = calloc(total + 1, 1);
  }
  if (req->_tempObject == nullptr) return;

  memcpy(static_cast<uint8_t*>(req->_tempObject) + index, data, len);
}

static void collectWifiBody(AsyncWebServerRequest* req, uint8_t* data,
                            size_t len, size_t index, size_t total) {
  if (total == 0 || total > WEB_WIFI_MAX_BODY_BYTES) return;
  if (index > total || len > total - index) return;
  if (index == 0) req->_tempObject = calloc(total + 1, 1);
  if (req->_tempObject == nullptr) return;
  memcpy(static_cast<uint8_t*>(req->_tempObject) + index, data, len);
}

static void collectLedBody(AsyncWebServerRequest* req, uint8_t* data,
                           size_t len, size_t index, size_t total) {
  if (total == 0 || total > LED_API_MAX_BODY_BYTES) return;
  if (index > total || len > total - index) return;
  if (index == 0) req->_tempObject = calloc(total + 1, 1);
  if (req->_tempObject == nullptr) return;
  memcpy(static_cast<uint8_t*>(req->_tempObject) + index, data, len);
}

static void handleLed(AsyncWebServerRequest* req) {
  const size_t length = req->contentLength();
  if (length == 0) {
    sendJson(req, 400, "{\"ok\":false,\"error\":\"body vacio\"}");
    return;
  }
  if (length > LED_API_MAX_BODY_BYTES) {
    sendJson(req, 413, "{\"ok\":false,\"error\":\"body LED demasiado grande\"}");
    return;
  }
  if (!isJsonContentType(req->contentType())) {
    sendJson(req, 415,
             "{\"ok\":false,\"error\":\"Content-Type debe ser application/json\"}");
    return;
  }
  if (req->_tempObject == nullptr) {
    sendJson(req, 500, "{\"ok\":false,\"error\":\"sin memoria para el body\"}");
    return;
  }

  JsonDocument doc;
  const DeserializationError error = deserializeJson(
    doc, static_cast<const char*>(req->_tempObject), length);
  if (error || !doc.is<JsonObject>()) {
    sendJson(req, 400, "{\"ok\":false,\"error\":\"JSON invalido\"}");
    return;
  }
  JsonVariant stateValue = doc["state"];
  if (!stateValue.is<const char*>()) {
    sendJson(req, 400, "{\"ok\":false,\"error\":\"falta state\"}");
    return;
  }
  const std::string state = stateValue.as<const char*>();
  if (!ledSetActivity(state)) {
    sendJson(req, 400, "{\"ok\":false,\"error\":\"state desconocido\"}");
    return;
  }
  std::string body = "{\"ok\":true,\"state\":\"" + state + "\"}";
  sendJson(req, 200, body);
}

static void saveConfig(AsyncWebServerRequest* req) {
  const size_t contentLength = req->contentLength();
  if (contentLength == 0) {
    sendJson(req, 400, "{\"ok\":false,\"error\":\"body vacio\"}");
    return;
  }
  if (contentLength > WEB_CONFIG_MAX_BYTES) {
    sendJson(req, 413, "{\"ok\":false,\"error\":\"config demasiado grande\"}");
    return;
  }
  if (!isJsonContentType(req->contentType())) {
    sendJson(req, 415,
             "{\"ok\":false,\"error\":\"Content-Type debe ser application/json\"}");
    return;
  }
  if (req->_tempObject == nullptr) {
    sendJson(req, 500, "{\"ok\":false,\"error\":\"sin memoria para el body\"}");
    return;
  }

  SemaphoreGuard guard(configMutex);
  if (!guard.locked()) {
    sendJson(req, 500, "{\"ok\":false,\"error\":\"no se pudo bloquear config.json\"}");
    return;
  }
  char* body = static_cast<char*>(req->_tempObject);
  std::string current = readStoredConfig();
  WebConfigResult prepared =
    webconfigPrepare(std::string(body, contentLength), current);
  if (!prepared.ok()) {
    sendConfigError(req, prepared);
    return;
  }

  if (!storeWriteAtomic("/config.json", prepared.json)) {
    sendJson(req, 500, "{\"ok\":false,\"error\":\"no se pudo guardar config.json\"}");
    return;
  }

  configDirty.store(true, std::memory_order_release);
  sendJson(req, 200, "{\"ok\":true}");
}

static void handleStatus(AsyncWebServerRequest* req) {
  const size_t total = LittleFS.totalBytes();
  const size_t used = LittleFS.usedBytes();
  const size_t freeBytes = used <= total ? total - used : 0;
  const String ip = WiFi.status() == WL_CONNECTED
    ? WiFi.localIP().toString()
    : WiFi.softAPIP().toString();
  char buf[256];
  snprintf(buf, sizeof buf,
    "{\"version\":\"%s\",\"ip\":\"%s\",\"fs_total\":%lu,\"fs_used\":%lu,\"fs_free\":%lu}",
    FW_VERSION, ip.c_str(), (unsigned long)total, (unsigned long)used,
    (unsigned long)freeBytes);
  sendJson(req, 200, buf);
}

static int webAdminStatus(WebAdminError error) {
  switch (error) {
    case WebAdminError::InvalidJson:
    case WebAdminError::InvalidRoot:
      return 400;
    case WebAdminError::InvalidInput:
      return 422;
    case WebAdminError::LimitReached:
      return 409;
    case WebAdminError::NotFound:
      return 404;
    case WebAdminError::TooLarge:
      return 413;
    case WebAdminError::NoMemory:
      return 500;
    case WebAdminError::None:
      return 200;
  }
  return 500;
}

static void sendAdminError(AsyncWebServerRequest* req,
                           const WebAdminResult& result) {
  std::string body = "{\"ok\":false,\"error\":\"";
  body += result.message;
  body += "\"}";
  sendJson(req, webAdminStatus(result.error), body);
}

static bool takeAssetMutex() {
  return assetMutex != nullptr && xSemaphoreTake(assetMutex, portMAX_DELAY) == pdTRUE;
}

static void giveAssetMutex() {
  if (assetMutex != nullptr) xSemaphoreGive(assetMutex);
}

static bool assetReserved(const std::string& path) {
  return std::find(reservedAssets.begin(), reservedAssets.end(), path) !=
         reservedAssets.end();
}

static void releaseAssetReservation(const std::string& path) {
  if (path.empty() || !takeAssetMutex()) return;
  auto it = std::find(reservedAssets.begin(), reservedAssets.end(), path);
  if (it != reservedAssets.end()) reservedAssets.erase(it);
  giveAssetMutex();
}

static void cleanupStaleAssetUploads() {
  if (!takeAssetMutex()) {
    Serial.println("[webui] no se pudo bloquear limpieza de uploads");
    return;
  }

  std::vector<std::string> stale;
  File root = LittleFS.open("/");
  if (root && root.isDirectory()) {
    File file = root.openNextFile();
    while (file) {
      if (!file.isDirectory()) {
        std::string path = file.name();
        if (!path.empty() && path[0] != '/') path.insert(path.begin(), '/');
        if (webadminIsUploadTempPath(path)) stale.push_back(path);
      }
      file.close();
      file = root.openNextFile();
    }
    root.close();
  }
  for (const std::string& path : stale) {
    if (LittleFS.remove(path.c_str()))
      Serial.printf("[webui] upload temporal obsoleto eliminado: %s\n",
                    path.c_str());
    else
      Serial.printf("[webui] no se pudo eliminar temporal obsoleto: %s\n",
                    path.c_str());
  }
  giveAssetMutex();
}

struct AssetUploadState {
  File file;
  WebAssetUploadGate gate;
  std::string name;
  std::string finalPath;
  std::string tempPath;
  std::string message;
  int status = 500;
  bool reserved = false;
  bool published = false;
  bool failed = false;
};

static bool isJpegAssetName(const std::string& name) {
  std::string lower = name;
  std::transform(lower.begin(), lower.end(), lower.begin(),
    [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return (lower.size() >= 4 && lower.substr(lower.size() - 4) == ".jpg") ||
         (lower.size() >= 5 && lower.substr(lower.size() - 5) == ".jpeg");
}

static int readJpegFileByte(void* context) {
  auto* file = static_cast<File*>(context);
  if (file == nullptr || !*file || !file->available()) return -1;
  return file->read();
}

static void abandonAssetUpload(AssetUploadState* state, int status,
                               const char* message) {
  if (state == nullptr || state->failed || state->published) return;
  state->failed = true;
  state->status = status;
  state->message = message;
  if (state->file) state->file.close();
  if (!state->tempPath.empty()) LittleFS.remove(state->tempPath.c_str());
  if (state->reserved) {
    releaseAssetReservation(state->finalPath);
    state->reserved = false;
  }
}

static void disposeAssetUpload(AsyncWebServerRequest* req) {
  auto* state = static_cast<AssetUploadState*>(req->_tempObject);
  if (state == nullptr) return;
  if (!state->published)
    abandonAssetUpload(state, state->status, state->message.c_str());
  state->~AssetUploadState();
  free(state);
  req->_tempObject = nullptr;
}

static bool reserveAssetPath(AssetUploadState* state) {
  if (!takeAssetMutex()) return false;
  const bool available = !LittleFS.exists(state->finalPath.c_str()) &&
                         !assetReserved(state->finalPath);
  if (available) {
    reservedAssets.push_back(state->finalPath);
    state->reserved = true;
  }
  giveAssetMutex();
  return available;
}

static void beginAssetUpload(AsyncWebServerRequest* req, const String& filename) {
  if (req->_tempObject != nullptr) {
    auto* existing = static_cast<AssetUploadState*>(req->_tempObject);
    webadminUploadBeginPart(existing->gate);
    abandonAssetUpload(existing, 400, "solo se permite un archivo por request");
    return;
  }

  void* memory = malloc(sizeof(AssetUploadState));
  if (memory == nullptr) return;
  auto* state = new (memory) AssetUploadState();
  req->_tempObject = state;
  req->onDisconnect([req]() { disposeAssetUpload(req); });
  webadminUploadBeginPart(state->gate);

  AssetNameResult validated = webadminAssetName(filename.c_str());
  if (!validated.ok()) {
    abandonAssetUpload(state, 422, validated.message);
    return;
  }
  state->name = validated.name;
  state->finalPath = validated.path;

  if (assetMutex == nullptr) {
    abandonAssetUpload(state, 500, "sin mutex para el almacenamiento");
    return;
  }
  if (!reserveAssetPath(state)) {
    abandonAssetUpload(state, 409, "ya existe un asset con ese nombre");
    return;
  }

  char temp[40];
  snprintf(temp, sizeof temp, "/.upload-%08lx.tmp",
           static_cast<unsigned long>(uploadSequence.fetch_add(1) + 1));
  state->tempPath = temp;
  state->file = LittleFS.open(state->tempPath.c_str(), "w");
  if (!state->file)
    abandonAssetUpload(state, 500, "no se pudo crear el archivo temporal");
}

static void finishAssetPart(AssetUploadState* state) {
  if (state == nullptr || state->failed || state->published) return;
  if (state->gate.received == 0) {
    abandonAssetUpload(state, 400, "el asset esta vacio");
    return;
  }
  if (state->file) state->file.close();
  if (!isJpegAssetName(state->name)) return;

  File source = LittleFS.open(state->tempPath.c_str(), "r");
  if (!source) {
    abandonAssetUpload(state, 500, "no se pudo validar el JPEG");
    return;
  }
  const JpegInfo info = jpegInspect(readJpegFileByte, &source);
  source.close();
  if (info.encoding == JpegEncoding::Progressive) {
    abandonAssetUpload(state, 422,
      "JPEG progresivo no compatible; converti a JPEG baseline");
  } else if (info.encoding == JpegEncoding::Unsupported) {
    abandonAssetUpload(state, 422,
      "codificacion JPEG no compatible; usa JPEG baseline");
  } else if (info.encoding == JpegEncoding::Invalid) {
    abandonAssetUpload(state, 422, "el archivo no es un JPEG valido");
  } else if (!jpegFitsDisplay(info, WEB_CONFIG_SCREEN_WIDTH,
                              WEB_CONFIG_SCREEN_HEIGHT)) {
    abandonAssetUpload(state, 422,
      "JPEG excede 320x240; reduci sus dimensiones");
  }
}

static void publishAssetUpload(AssetUploadState* state) {
  if (state == nullptr || state->failed || state->published) return;
  if (!webadminUploadPublishable(state->gate)) {
    abandonAssetUpload(state, 400, "upload multipart incompleto");
    return;
  }

  if (!takeAssetMutex()) {
    abandonAssetUpload(state, 500, "no se pudo bloquear el almacenamiento");
    return;
  }
  const bool conflict = LittleFS.exists(state->finalPath.c_str());
  const bool renamed = !conflict &&
    LittleFS.rename(state->tempPath.c_str(), state->finalPath.c_str());
  auto it = std::find(reservedAssets.begin(), reservedAssets.end(),
                      state->finalPath);
  if (it != reservedAssets.end()) reservedAssets.erase(it);
  state->reserved = false;
  giveAssetMutex();

  if (!renamed) {
    abandonAssetUpload(state, conflict ? 409 : 500,
      conflict ? "ya existe un asset con ese nombre" :
                 "no se pudo publicar el asset");
    return;
  }
  state->published = true;
  state->status = 201;
}

static void collectAssetUpload(AsyncWebServerRequest* req, String filename,
                               size_t index, uint8_t* data, size_t len,
                               bool final) {
  if (index == 0) beginAssetUpload(req, filename);
  auto* state = static_cast<AssetUploadState*>(req->_tempObject);
  if (state == nullptr || state->failed || state->published) return;
  if (!webadminUploadAcceptChunk(state->gate, index, len, final)) {
    abandonAssetUpload(state, 400, "chunks de upload fuera de orden");
    return;
  }

  const size_t total = LittleFS.totalBytes();
  const size_t used = LittleFS.usedBytes();
  const size_t freeBytes = used <= total ? total - used : 0;
  if (!webadminUploadChunkFits(freeBytes, len)) {
    abandonAssetUpload(state, 507, "el asset no entra en LittleFS");
    return;
  }
  if (len > 0 && (!state->file || state->file.write(data, len) != len)) {
    abandonAssetUpload(state, 507, "escritura incompleta por falta de espacio");
    return;
  }
  if (final) finishAssetPart(state);
}

static void handleAssetUpload(AsyncWebServerRequest* req) {
  auto* state = static_cast<AssetUploadState*>(req->_tempObject);
  if (state == nullptr) {
    sendJson(req, 400, "{\"ok\":false,\"error\":\"falta el archivo\"}");
    return;
  }

  if (!state->failed) {
    if (!webadminUploadCompleteRequest(state->gate))
      abandonAssetUpload(state, 400, "upload multipart incompleto");
    else
      publishAssetUpload(state);
  }

  const int status = state->status;
  std::string body;
  if (state->published) {
    body = "{\"ok\":true,\"name\":\"" + state->name +
      "\",\"path\":\"" + state->finalPath + "\",\"size\":" +
      std::to_string(state->gate.received) + "}";
  } else {
    body = "{\"ok\":false,\"error\":\"" + state->message + "\"}";
  }
  disposeAssetUpload(req);
  sendJson(req, status, body);
}

static std::string assetBasename(const char* rawName) {
  std::string name = rawName == nullptr ? "" : rawName;
  if (!name.empty() && name[0] == '/') name.erase(0, 1);
  return name;
}

static void handleAssets(AsyncWebServerRequest* req) {
  std::vector<std::pair<std::string, size_t>> assets;
  File root = LittleFS.open("/");
  if (!root || !root.isDirectory()) {
    sendJson(req, 500, "{\"ok\":false,\"error\":\"no se pudo listar LittleFS\"}");
    return;
  }
  File file = root.openNextFile();
  while (file) {
    if (!file.isDirectory()) {
      const std::string name = assetBasename(file.name());
      AssetNameResult validated = webadminAssetName(name);
      if (validated.ok()) assets.push_back({validated.name, file.size()});
    }
    file.close();
    file = root.openNextFile();
  }
  root.close();
  std::sort(assets.begin(), assets.end(),
    [](const auto& left, const auto& right) { return left.first < right.first; });

  JsonDocument doc;
  JsonArray list = doc["assets"].to<JsonArray>();
  for (const auto& asset : assets) {
    JsonObject item = list.add<JsonObject>();
    item["name"] = asset.first;
    item["path"] = "/" + asset.first;
    item["size"] = asset.second;
  }
  std::string json;
  serializeJson(doc, json);
  sendJson(req, 200, json);
}

static bool requestedAsset(AsyncWebServerRequest* req, AssetNameResult& asset) {
  if (!req->hasParam("name")) return false;
  asset = webadminAssetName(req->getParam("name")->value().c_str());
  return asset.ok();
}

static const char* assetMime(const std::string& name) {
  std::string lower = name;
  std::transform(lower.begin(), lower.end(), lower.begin(),
    [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return lower.size() >= 4 && lower.substr(lower.size() - 4) == ".gif"
    ? "image/gif" : "image/jpeg";
}

static void sendAssetFile(AsyncWebServerRequest* req,
                          const AssetNameResult& asset) {
  if (!LittleFS.exists(asset.path.c_str())) {
    sendJson(req, 404, "{\"ok\":false,\"error\":\"asset no encontrado\"}");
    return;
  }
  AsyncWebServerResponse* response =
    req->beginResponse(LittleFS, asset.path.c_str(), assetMime(asset.name));
  if (response == nullptr) {
    sendJson(req, 500, "{\"ok\":false,\"error\":\"no se pudo abrir el asset\"}");
    return;
  }
  response->addHeader("Cache-Control", "no-store");
  response->addHeader("X-Content-Type-Options", "nosniff");
  req->send(response);
}

static void handleAssetDownload(AsyncWebServerRequest* req) {
  AssetNameResult asset;
  if (!requestedAsset(req, asset)) {
    sendJson(req, 422, "{\"ok\":false,\"error\":\"nombre de asset invalido\"}");
    return;
  }
  sendAssetFile(req, asset);
}

static void handleAssetDelete(AsyncWebServerRequest* req) {
  AssetNameResult asset;
  if (!requestedAsset(req, asset)) {
    sendJson(req, 422, "{\"ok\":false,\"error\":\"nombre de asset invalido\"}");
    return;
  }
  SemaphoreGuard configGuard(configMutex);
  if (!configGuard.locked()) {
    sendJson(req, 500, "{\"ok\":false,\"error\":\"no se pudo bloquear config.json\"}");
    return;
  }
  const WebAssetReference reference =
    webadminAssetReference(readStoredConfig(), asset.path);
  if (reference == WebAssetReference::InvalidConfig) {
    sendJson(req, 500, "{\"ok\":false,\"error\":\"no se pudo validar referencias de assets\"}");
    return;
  }
  if (reference == WebAssetReference::Referenced) {
    sendJson(req, 409, "{\"ok\":false,\"error\":\"asset referenciado por un widget\"}");
    return;
  }

  SemaphoreGuard assetGuard(assetMutex);
  if (!assetGuard.locked()) {
    sendJson(req, 500, "{\"ok\":false,\"error\":\"no se pudo bloquear el almacenamiento\"}");
    return;
  }
  int status = 200;
  const char* message = nullptr;
  if (assetReserved(asset.path)) {
    status = 409;
    message = "asset ocupado por un upload";
  } else if (!LittleFS.exists(asset.path.c_str())) {
    status = 404;
    message = "asset no encontrado";
  } else if (!LittleFS.remove(asset.path.c_str())) {
    status = 409;
    message = "asset en uso; reasignalo y guarda antes de borrarlo";
  }
  if (message != nullptr) {
    std::string body = "{\"ok\":false,\"error\":\"";
    body += message;
    body += "\"}";
    sendJson(req, status, body);
    return;
  }
  sendJson(req, 200, "{\"ok\":true}");
}

static void handleWifiScan(AsyncWebServerRequest* req) {
  int count = WiFi.scanComplete();
  if (count == WIFI_SCAN_RUNNING) {
    sendJson(req, 202, "{\"ok\":true,\"scanning\":true}");
    return;
  }
  if (count == WIFI_SCAN_FAILED) {
    wifi_mode_t mode = WiFi.getMode();
    if (mode == WIFI_AP) WiFi.mode(WIFI_AP_STA);
    if (WiFi.scanNetworks(true, false) == WIFI_SCAN_FAILED) {
      sendJson(req, 500, "{\"ok\":false,\"error\":\"no se pudo iniciar el escaneo\"}");
      return;
    }
    sendJson(req, 202, "{\"ok\":true,\"scanning\":true}");
    return;
  }

  std::vector<std::pair<std::string, int>> networks;
  for (int i = 0; i < count; ++i) {
    std::string ssid = WiFi.SSID(i).c_str();
    if (ssid.empty()) continue;
    int rssi = WiFi.RSSI(i);
    auto found = std::find_if(networks.begin(), networks.end(),
      [&ssid](const auto& item) { return item.first == ssid; });
    if (found == networks.end()) networks.push_back({ssid, rssi});
    else if (rssi > found->second) found->second = rssi;
  }
  WiFi.scanDelete();
  std::sort(networks.begin(), networks.end(),
    [](const auto& left, const auto& right) { return left.second > right.second; });
  if (networks.size() > 32) networks.resize(32);

  JsonDocument doc;
  JsonArray list = doc["networks"].to<JsonArray>();
  for (const auto& network : networks) {
    JsonObject item = list.add<JsonObject>();
    item["ssid"] = network.first;
    item["rssi"] = network.second;
  }
  std::string json;
  serializeJson(doc, json);
  sendJson(req, 200, json);
}

static void saveWifi(AsyncWebServerRequest* req) {
  const size_t length = req->contentLength();
  if (length == 0) {
    sendJson(req, 400, "{\"ok\":false,\"error\":\"body vacio\"}");
    return;
  }
  if (length > WEB_WIFI_MAX_BODY_BYTES) {
    sendJson(req, 413, "{\"ok\":false,\"error\":\"body WiFi demasiado grande\"}");
    return;
  }
  if (!isJsonContentType(req->contentType())) {
    sendJson(req, 415,
             "{\"ok\":false,\"error\":\"Content-Type debe ser application/json\"}");
    return;
  }
  if (req->_tempObject == nullptr) {
    sendJson(req, 500, "{\"ok\":false,\"error\":\"sin memoria para el body\"}");
    return;
  }

  SemaphoreGuard guard(configMutex);
  if (!guard.locked()) {
    sendJson(req, 500, "{\"ok\":false,\"error\":\"no se pudo bloquear config.json\"}");
    return;
  }
  std::string current = readStoredConfig();
  WebAdminResult result = webadminWifiUpsert(
    current, std::string(static_cast<char*>(req->_tempObject), length));
  if (!result.ok()) {
    sendAdminError(req, result);
    return;
  }
  if (!storeWriteAtomic("/config.json", result.json)) {
    sendJson(req, 500, "{\"ok\":false,\"error\":\"no se pudo guardar config.json\"}");
    return;
  }
  configDirty.store(true, std::memory_order_release);
  sendJson(req, 200, "{\"ok\":true}");
}

static void deleteWifi(AsyncWebServerRequest* req) {
  if (!req->hasParam("ssid")) {
    sendJson(req, 400, "{\"ok\":false,\"error\":\"falta ssid\"}");
    return;
  }
  const std::string ssid = req->getParam("ssid")->value().c_str();
  SemaphoreGuard guard(configMutex);
  if (!guard.locked()) {
    sendJson(req, 500, "{\"ok\":false,\"error\":\"no se pudo bloquear config.json\"}");
    return;
  }
  WebAdminResult result = webadminWifiDelete(readStoredConfig(), ssid);
  if (!result.ok()) {
    sendAdminError(req, result);
    return;
  }
  if (!storeWriteAtomic("/config.json", result.json)) {
    sendJson(req, 500, "{\"ok\":false,\"error\":\"no se pudo guardar config.json\"}");
    return;
  }
  configDirty.store(true, std::memory_order_release);
  sendJson(req, 200, "{\"ok\":true}");
}

void webuiBegin() {
  if (assetMutex == nullptr) assetMutex = xSemaphoreCreateMutex();
  if (configMutex == nullptr) configMutex = xSemaphoreCreateMutex();
  cleanupStaleAssetUploads();
  server.on("/api/status", HTTP_GET, handleStatus);

  server.on("/api/config", HTTP_GET, [](AsyncWebServerRequest* req) {
    SemaphoreGuard guard(configMutex);
    if (!guard.locked()) {
      sendJson(req, 500, "{\"ok\":false,\"error\":\"no se pudo bloquear config.json\"}");
      return;
    }
    std::string cfg = readStoredConfig();
    if (cfg.empty()) {
      sendJson(req, 404, "{\"error\":\"config no encontrado\"}");
      return;
    }
    WebConfigResult redacted = webconfigRedact(cfg);
    if (!redacted.ok()) {
      sendConfigError(req, redacted);
      return;
    }
    sendJson(req, 200, redacted.json.c_str());
  });

  // POST /api/config con el body JSON completo (subido como raw body).
  server.on("/api/config", HTTP_POST, saveConfig, nullptr, collectConfigBody);

  server.on("/api/data", HTTP_GET, [](AsyncWebServerRequest* req) {
    std::string snap = storeRead("/snapshot.json");
    if (snap.empty()) sendJson(req, 404, "{\"error\":\"sin datos\"}");
    else sendJson(req, 200, snap.c_str());
  });

  server.on("/api/led", HTTP_POST, handleLed, nullptr, collectLedBody);

  server.on("/api/assets", HTTP_GET, handleAssets);
  server.on("/api/asset", HTTP_GET, handleAssetDownload);
  server.on("/api/asset", HTTP_POST, handleAssetUpload, collectAssetUpload);
  server.on("/api/asset", HTTP_DELETE, handleAssetDelete);

  server.on("/api/wifi/scan", HTTP_GET, handleWifiScan);
  server.on("/api/wifi", HTTP_POST, saveWifi, nullptr, collectWifiBody);
  server.on("/api/wifi", HTTP_DELETE, deleteWifi);

  server.on("/", HTTP_GET, sendIndex);

  server.onNotFound([](AsyncWebServerRequest* req) {
    const String path = req->url();
    if (path == "/api" || path.startsWith("/api/")) {
      sendJson(req, 404, "{\"ok\":false,\"error\":\"ruta API no encontrada\"}");
      return;
    }
    if (req->method() == HTTP_GET) {
      AssetNameResult asset = webadminAssetUrlPath(path.c_str());
      if (asset.ok()) {
        sendAssetFile(req, asset);
        return;
      }
    }
    // Portal cautivo: las rutas no API desconocidas caen al único HTML público.
    sendIndex(req);
  });

  server.begin();
  Serial.println("[webui] servidor en puerto 80");
}
