#include "webconfig.h"
#include "resetwidgets.h"
#include <ArduinoJson.h>
#include <cstring>

static bool migrateLegacyResetWidgets(JsonObject root) {
  JsonVariant widgetsValue = root["widgets"];
  if (!widgetsValue.is<JsonArray>()) return true;

  JsonArrayConst widgets = widgetsValue.as<JsonArrayConst>();
  bool needsMigration = false;
  for (JsonObjectConst widget : widgets) {
    if (std::strcmp(widget["type"] | "", LEGACY_RESET_WIDGET_TYPE) == 0) {
      needsMigration = true;
      break;
    }
  }
  if (!needsMigration) return true;

  JsonDocument migratedDoc;
  JsonArray migrated = migratedDoc.to<JsonArray>();
  for (JsonVariantConst item : widgets) {
    if (!item.is<JsonObjectConst>()) {
      migrated.add(item);
      continue;
    }
    JsonObjectConst widget = item.as<JsonObjectConst>();
    if (std::strcmp(widget["type"] | "", LEGACY_RESET_WIDGET_TYPE) != 0) {
      migrated.add(item);
      continue;
    }

    const std::string legacyId = std::string(widget["id"] | "");
    JsonObject daily = migrated.add<JsonObject>();
    daily.set(widget);
    daily["id"] = migratedResetId(legacyId, "diario");
    daily["type"] = DAILY_RESET_WIDGET_TYPE;

    JsonObject weekly = migrated.add<JsonObject>();
    weekly.set(widget);
    weekly["id"] = migratedResetId(legacyId, "semanal");
    weekly["type"] = WEEKLY_RESET_WIDGET_TYPE;
    if (widget["y"].is<int>() && widget["h"].is<int>()) {
      weekly["y"] = migratedWeeklyResetY(widget["y"].as<int>(),
                                          widget["h"].as<int>(),
                                          WEB_CONFIG_SCREEN_HEIGHT);
    }
  }
  if (migratedDoc.overflowed()) return false;
  root["widgets"].set(migrated);
  return !root["widgets"].isNull();
}

static bool isNonEmptyString(JsonVariantConst value) {
  return value.is<const char*>() && std::strlen(value.as<const char*>()) > 0;
}

static bool isOptionalString(JsonObjectConst object, const char* key) {
  JsonVariantConst value = object[key];
  return value.isNull() || value.is<const char*>();
}

static const char* validateConfig(JsonObjectConst root) {
  JsonVariantConst bridgeValue = root["bridge"];
  if (!bridgeValue.isNull()) {
    if (!bridgeValue.is<JsonObjectConst>())
      return "bridge debe ser objeto";
    JsonObjectConst bridge = bridgeValue.as<JsonObjectConst>();
    if (!isOptionalString(bridge, "host") || !isOptionalString(bridge, "ip") ||
        !isOptionalString(bridge, "token"))
      return "host, ip y token deben ser strings";
    JsonVariantConst port = bridge["port"];
    if (!port.isNull()) {
      if (!port.is<int>() || port.as<int>() < WEB_CONFIG_MIN_PORT ||
          port.as<int>() > WEB_CONFIG_MAX_PORT)
        return "port debe ser entero entre 1 y 65535";
    }
    JsonVariantConst poll = bridge["poll_seconds"];
    if (!poll.isNull()) {
      if (!poll.is<int>() || poll.as<int>() < WEB_CONFIG_MIN_POLL_SECONDS ||
          poll.as<int>() > WEB_CONFIG_MAX_POLL_SECONDS)
        return "poll_seconds debe ser entero entre 5 y 3600";
    }
  }

  JsonVariantConst widgetsValue = root["widgets"];
  if (!widgetsValue.isNull()) {
    if (!widgetsValue.is<JsonArrayConst>())
      return "widgets debe ser array";
    JsonArrayConst widgets = widgetsValue.as<JsonArrayConst>();
    if (widgets.size() > WEB_CONFIG_MAX_WIDGETS)
      return "widgets admite maximo 32 elementos";
    for (JsonVariantConst item : widgets) {
      if (!item.is<JsonObjectConst>())
        return "cada widget debe ser objeto";
      JsonObjectConst widget = item.as<JsonObjectConst>();
      if (!isNonEmptyString(widget["id"]) || !isNonEmptyString(widget["type"]))
        return "cada widget requiere id y type no vacios";
      JsonVariantConst visible = widget["visible"];
      if (!visible.isUnbound() && !visible.is<bool>())
        return "visible debe ser booleano";
      JsonVariantConst xValue = widget["x"];
      JsonVariantConst yValue = widget["y"];
      JsonVariantConst wValue = widget["w"];
      JsonVariantConst hValue = widget["h"];
      if (!xValue.is<int>() || !yValue.is<int>() ||
          !wValue.is<int>() || !hValue.is<int>())
        return "la geometria de widget debe usar enteros";
      const int x = xValue.as<int>();
      const int y = yValue.as<int>();
      const int w = wValue.as<int>();
      const int h = hValue.as<int>();
      if (x < 0 || y < 0 || w <= 0 || h <= 0 ||
          w > WEB_CONFIG_SCREEN_WIDTH || h > WEB_CONFIG_SCREEN_HEIGHT ||
          x > WEB_CONFIG_SCREEN_WIDTH - w || y > WEB_CONFIG_SCREEN_HEIGHT - h)
        return "widget fuera de los limites 320x240";
      const char* type = widget["type"].as<const char*>();
      JsonVariantConst optionsValue = widget["options"];
      if (std::strcmp(type, "uso_semanal") == 0 &&
          optionsValue.is<JsonObjectConst>()) {
        JsonVariantConst maxTokens = optionsValue["max_tokens"];
        if (!maxTokens.isNull() &&
            (!maxTokens.is<long>() || maxTokens.as<long>() < 1L ||
             maxTokens.as<long>() > 2000000000L))
          return "max_tokens debe ser entero entre 1 y 2000000000";
      }
    }
  }

  JsonVariantConst wifiValue = root["wifi"];
  if (!wifiValue.isNull()) {
    if (!wifiValue.is<JsonArrayConst>())
      return "wifi debe ser array";
    for (JsonVariantConst item : wifiValue.as<JsonArrayConst>()) {
      if (!item.is<JsonObjectConst>())
        return "cada red wifi debe ser objeto";
      JsonObjectConst network = item.as<JsonObjectConst>();
      if (!isNonEmptyString(network["ssid"]) ||
          !isOptionalString(network, "pass"))
        return "cada red wifi requiere ssid no vacio y pass string opcional";
    }
  }

  return nullptr;
}

static bool findStoredWifiPass(JsonArrayConst networks, const char* ssid,
                               std::string& pass) {
  for (JsonObjectConst network : networks) {
    JsonVariantConst storedSsid = network["ssid"];
    JsonVariantConst storedPass = network["pass"];
    if (storedSsid.is<const char*>() && storedPass.is<const char*>() &&
        std::strcmp(storedSsid.as<const char*>(), ssid) == 0) {
      pass = storedPass.as<std::string>();
      return true;
    }
  }
  return false;
}

WebConfigResult webconfigRedact(const std::string& storedJson) {
  JsonDocument doc;
  DeserializationError error = deserializeJson(doc, storedJson);
  if (error == DeserializationError::NoMemory)
    return {WebConfigError::NoMemory, "", "sin memoria para leer config"};
  if (error)
    return {WebConfigError::InvalidJson, "", "config JSON invalido"};
  if (!doc.is<JsonObject>())
    return {WebConfigError::InvalidRoot, "", "la raiz de config debe ser un objeto"};

  JsonObject root = doc.as<JsonObject>();
  if (!migrateLegacyResetWidgets(root))
    return {WebConfigError::NoMemory, "", "sin memoria para migrar widgets"};
  if (root["bridge"].is<JsonObject>())
    root["bridge"]["token"] = "";
  if (root["wifi"].is<JsonArray>()) {
    for (JsonObject network : root["wifi"].as<JsonArray>())
      network["pass"] = "";
  }
  if (doc.overflowed())
    return {WebConfigError::NoMemory, "", "sin memoria para redactar config"};

  std::string json;
  serializeJson(doc, json);
  return {WebConfigError::None, json, ""};
}

WebConfigResult webconfigPrepare(const std::string& submittedJson,
                                 const std::string& storedJson) {
  JsonDocument doc;
  DeserializationError error = deserializeJson(doc, submittedJson);
  if (error == DeserializationError::NoMemory)
    return {WebConfigError::NoMemory, "", "sin memoria para leer config"};
  if (error)
    return {WebConfigError::InvalidJson, "", "config JSON invalido"};
  if (!doc.is<JsonObject>())
    return {WebConfigError::InvalidRoot, "", "la raiz de config debe ser un objeto"};

  if (!migrateLegacyResetWidgets(doc.as<JsonObject>()))
    return {WebConfigError::NoMemory, "", "sin memoria para migrar widgets"};

  const char* validationError = validateConfig(doc.as<JsonObjectConst>());
  if (validationError)
    return {WebConfigError::InvalidSchema, "", validationError};

  JsonDocument storedDoc;
  bool storedCanBeReused = false;
  if (storedJson.empty()) {
    storedDoc.to<JsonObject>();
  } else {
    DeserializationError storedError = deserializeJson(storedDoc, storedJson);
    if (storedError == DeserializationError::NoMemory)
      return {WebConfigError::NoMemory, "", "sin memoria para leer config almacenada"};
    if (storedError || !storedDoc.is<JsonObject>()) {
      storedDoc.clear();
      storedDoc.to<JsonObject>();
    } else {
      storedCanBeReused = true;
    }
  }

  JsonObject submitted = doc.as<JsonObject>();
  JsonObjectConst stored = storedDoc.as<JsonObjectConst>();
  if (submitted["bridge"].is<JsonObject>()) {
    JsonObject bridge = submitted["bridge"].as<JsonObject>();
    JsonVariant token = bridge["token"];
    const bool preserve = token.isNull() ||
      (token.is<const char*>() && std::strlen(token.as<const char*>()) == 0);
    JsonVariantConst storedToken = stored["bridge"]["token"];
    if (preserve && storedToken.is<const char*>())
      bridge["token"] = storedToken.as<std::string>();
  }

  if (submitted["wifi"].is<JsonArray>()) {
    JsonArrayConst storedNetworks = stored["wifi"].as<JsonArrayConst>();
    for (JsonObject network : submitted["wifi"].as<JsonArray>()) {
      JsonVariant pass = network["pass"];
      const bool preserve = pass.isNull() ||
        (pass.is<const char*>() && std::strlen(pass.as<const char*>()) == 0);
      if (!preserve) continue;
      std::string storedPass;
      if (findStoredWifiPass(storedNetworks, network["ssid"].as<const char*>(),
                             storedPass))
        network["pass"] = storedPass;
    }
  }

  if (doc.overflowed())
    return {WebConfigError::NoMemory, "", "sin memoria para combinar config"};

  std::string json;
  serializeJson(doc, json);
  if (storedCanBeReused) {
    std::string storedCanonical;
    serializeJson(storedDoc, storedCanonical);
    if (json == storedCanonical)
      return {WebConfigError::None, storedJson, ""};
  }
  return {WebConfigError::None, json, ""};
}
