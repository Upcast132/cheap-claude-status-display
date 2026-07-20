#include "webui.h"
#include "store.h"
#include <ArduinoJson.h>
#include <WiFi.h>
#include <LittleFS.h>
#include <ESPAsyncWebServer.h>
#include <atomic>
#include <cstdlib>
#include <cstring>

#define FW_VERSION "0.1.0"

static AsyncWebServer server(80);
static std::atomic<bool> configDirty{false};
static constexpr size_t MAX_CONFIG_BYTES = 16 * 1024;

bool webuiConfigDirty() {
  return configDirty.exchange(false, std::memory_order_acq_rel);
}

static void sendJson(AsyncWebServerRequest* req, int status, const char* body) {
  AsyncWebServerResponse* response = req->beginResponse(status, "application/json", body);
  response->addHeader("Cache-Control", "no-store");
  req->send(response);
}

static bool isJsonContentType(const String& value) {
  int separator = value.indexOf(';');
  String mediaType = separator < 0 ? value : value.substring(0, separator);
  mediaType.trim();
  return mediaType.equalsIgnoreCase("application/json");
}

static void collectConfigBody(AsyncWebServerRequest* req, uint8_t* data,
                              size_t len, size_t index, size_t total) {
  if (total == 0 || total > MAX_CONFIG_BYTES) return;
  if (index > total || len > total - index) return;

  if (index == 0) {
    req->_tempObject = calloc(total + 1, 1);
  }
  if (req->_tempObject == nullptr) return;

  memcpy(static_cast<uint8_t*>(req->_tempObject) + index, data, len);
}

static void saveConfig(AsyncWebServerRequest* req) {
  const size_t contentLength = req->contentLength();
  if (contentLength == 0) {
    sendJson(req, 400, "{\"ok\":false,\"error\":\"body vacio\"}");
    return;
  }
  if (contentLength > MAX_CONFIG_BYTES) {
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

  char* body = static_cast<char*>(req->_tempObject);
  JsonDocument doc;
  DeserializationError error = deserializeJson(doc, body, contentLength);
  if (error == DeserializationError::NoMemory) {
    sendJson(req, 500, "{\"ok\":false,\"error\":\"sin memoria para validar JSON\"}");
    return;
  }
  if (error || !doc.is<JsonObject>()) {
    sendJson(req, 400, "{\"ok\":false,\"error\":\"config JSON invalido\"}");
    return;
  }

  if (!storeWrite("/config.json", std::string(body, contentLength))) {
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

void webuiBegin() {
  server.on("/api/status", HTTP_GET, handleStatus);

  server.on("/api/config", HTTP_GET, [](AsyncWebServerRequest* req) {
    std::string cfg = storeRead("/config.json");
    if (cfg.empty()) cfg = storeRead("/config.example.json");
    if (cfg.empty()) {
      sendJson(req, 404, "{\"error\":\"config no encontrado\"}");
      return;
    }
    sendJson(req, 200, cfg.c_str());
  });

  // POST /api/config con el body JSON completo (subido como raw body).
  server.on("/api/config", HTTP_POST, saveConfig, nullptr, collectConfigBody);

  server.on("/api/data", HTTP_GET, [](AsyncWebServerRequest* req) {
    std::string snap = storeRead("/snapshot.json");
    if (snap.empty()) sendJson(req, 404, "{\"error\":\"sin datos\"}");
    else sendJson(req, 200, snap.c_str());
  });

  server.serveStatic("/", LittleFS, "/").setDefaultFile("index.html");

  server.onNotFound([](AsyncWebServerRequest* req) {
    // portal cautivo: cualquier ruta desconocida cae a la web de config
    req->send(LittleFS, "/index.html", "text/html");
  });

  server.begin();
  Serial.println("[webui] servidor en puerto 80");
}
