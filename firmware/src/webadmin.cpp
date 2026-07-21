#include "webadmin.h"
#include "webconfig.h"
#include <ArduinoJson.h>
#include <algorithm>
#include <cctype>
#include <cstring>

static std::string lowerAscii(const std::string& value) {
  std::string result = value;
  std::transform(result.begin(), result.end(), result.begin(),
    [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return result;
}

bool webadminUploadBeginPart(WebAssetUploadGate& gate) {
  if (gate.phase != WebAssetUploadPhase::Empty) {
    gate.phase = WebAssetUploadPhase::Invalid;
    return false;
  }
  gate.phase = WebAssetUploadPhase::Receiving;
  gate.received = 0;
  gate.parts = 1;
  return true;
}

bool webadminUploadAcceptChunk(WebAssetUploadGate& gate, std::size_t index,
                               std::size_t len, bool final) {
  if (gate.phase != WebAssetUploadPhase::Receiving || index != gate.received) {
    gate.phase = WebAssetUploadPhase::Invalid;
    return false;
  }
  gate.received += len;
  if (final) gate.phase = WebAssetUploadPhase::PartComplete;
  return true;
}

bool webadminUploadCompleteRequest(WebAssetUploadGate& gate) {
  if (gate.phase != WebAssetUploadPhase::PartComplete || gate.parts != 1 ||
      gate.received == 0) {
    gate.phase = WebAssetUploadPhase::Invalid;
    return false;
  }
  gate.phase = WebAssetUploadPhase::RequestComplete;
  return true;
}

bool webadminUploadPublishable(const WebAssetUploadGate& gate) {
  return gate.phase == WebAssetUploadPhase::RequestComplete && gate.parts == 1 &&
         gate.received > 0;
}

bool webadminUploadChunkFits(std::size_t freeBytes, std::size_t chunkBytes) {
  return chunkBytes <= freeBytes;
}

WebAssetReference webadminAssetReference(const std::string& configJson,
                                         const std::string& assetPath) {
  JsonDocument doc;
  if (deserializeJson(doc, configJson) || !doc.is<JsonObject>())
    return WebAssetReference::InvalidConfig;

  JsonVariantConst widgetsValue = doc["widgets"];
  if (widgetsValue.isNull()) return WebAssetReference::NotReferenced;
  if (!widgetsValue.is<JsonArrayConst>())
    return WebAssetReference::InvalidConfig;

  for (JsonVariantConst item : widgetsValue.as<JsonArrayConst>()) {
    if (!item.is<JsonObjectConst>())
      return WebAssetReference::InvalidConfig;
    JsonObjectConst widget = item.as<JsonObjectConst>();
    JsonVariantConst typeValue = widget["type"];
    if (!typeValue.is<const char*>())
      return WebAssetReference::InvalidConfig;
    const std::string type = typeValue.as<std::string>();
    if (type != "imagen" && type != "gif") continue;

    JsonVariantConst optionsValue = widget["options"];
    if (optionsValue.isNull()) continue;
    if (!optionsValue.is<JsonObjectConst>())
      return WebAssetReference::InvalidConfig;
    JsonVariantConst pathValue = optionsValue["path"];
    if (pathValue.isNull()) continue;
    if (!pathValue.is<const char*>())
      return WebAssetReference::InvalidConfig;

    const std::string configured = pathValue.as<std::string>();
    if (configured == assetPath ||
        (!configured.empty() && configured[0] != '/' &&
         "/" + configured == assetPath))
      return WebAssetReference::Referenced;
  }
  return WebAssetReference::NotReferenced;
}

bool webadminIsUploadTempPath(const std::string& path) {
  constexpr const char* prefix = "/.upload-";
  constexpr const char* suffix = ".tmp";
  constexpr std::size_t hexBytes = 8;
  const std::size_t prefixBytes = std::strlen(prefix);
  const std::size_t suffixBytes = std::strlen(suffix);
  if (path.size() != prefixBytes + hexBytes + suffixBytes ||
      path.compare(0, prefixBytes, prefix) != 0 ||
      path.compare(path.size() - suffixBytes, suffixBytes, suffix) != 0)
    return false;
  for (std::size_t i = prefixBytes; i < prefixBytes + hexBytes; ++i) {
    if (!std::isxdigit(static_cast<unsigned char>(path[i]))) return false;
  }
  return true;
}

AssetNameResult webadminAssetName(const std::string& name) {
  if (name.empty())
    return {AssetNameError::Empty, "", "", "nombre de asset vacio"};
  if (name.size() > WEB_ASSET_MAX_NAME_BYTES)
    return {AssetNameError::TooLong, "", "", "nombre de asset demasiado largo"};
  if (name[0] == '.')
    return {AssetNameError::Unsafe, "", "", "los dotfiles no estan permitidos"};
  if (name.find("..") != std::string::npos)
    return {AssetNameError::Unsafe, "", "", "nombre de asset inseguro"};

  for (unsigned char c : name) {
    if (!(std::isalnum(c) || c == '-' || c == '_' || c == '.'))
      return {AssetNameError::Unsafe, "", "", "nombre de asset inseguro"};
  }

  const std::string lower = lowerAscii(name);
  static const char* reserved[] = {
    "index.html", "config.json", "config.example.json", "config.default.json",
    "snapshot.json", "snapshot.epoch"
  };
  for (const char* item : reserved) {
    if (lower == item)
      return {AssetNameError::Reserved, "", "", "nombre reservado"};
  }

  const std::size_t dot = lower.rfind('.');
  if (dot == std::string::npos ||
      (lower.substr(dot) != ".jpg" && lower.substr(dot) != ".jpeg" &&
       lower.substr(dot) != ".gif"))
    return {AssetNameError::UnsupportedExtension, "", "",
            "solo se permiten archivos JPG, JPEG o GIF"};

  return {AssetNameError::None, name, "/" + name, ""};
}

AssetNameResult webadminAssetUrlPath(const std::string& urlPath) {
  if (urlPath.size() < 2 || urlPath[0] != '/' ||
      urlPath.find('/', 1) != std::string::npos)
    return {AssetNameError::Unsafe, "", "", "ruta de asset insegura"};
  return webadminAssetName(urlPath.substr(1));
}

static WebAdminResult parseObject(const std::string& json, JsonDocument& doc,
                                  const char* what) {
  DeserializationError error = deserializeJson(doc, json);
  if (error == DeserializationError::NoMemory)
    return {WebAdminError::NoMemory, "", "sin memoria para leer JSON"};
  if (error)
    return {WebAdminError::InvalidJson, "", what};
  if (!doc.is<JsonObject>())
    return {WebAdminError::InvalidRoot, "", "la raiz JSON debe ser un objeto"};
  return {};
}

static bool hasControlBytes(const std::string& value) {
  for (unsigned char c : value) {
    if (c < 0x20 || c == 0x7f) return true;
  }
  return false;
}

static const char* validateSsid(const std::string& ssid) {
  if (ssid.empty() || ssid.size() > WEB_WIFI_MAX_SSID_BYTES ||
      hasControlBytes(ssid))
    return "ssid debe ocupar entre 1 y 32 bytes y no contener controles";
  return nullptr;
}

static const char* validatePass(const std::string& pass) {
  if ((!pass.empty() &&
       (pass.size() < WEB_WIFI_MIN_PASS_BYTES ||
        pass.size() > WEB_WIFI_MAX_PASS_BYTES)) || hasControlBytes(pass))
    return "pass debe estar vacio o tener entre 8 y 63 bytes";
  return nullptr;
}

struct WifiInput {
  std::string ssid;
  std::string pass;
};

static WebAdminResult parseWifiInput(const std::string& json, WifiInput& input) {
  JsonDocument doc;
  WebAdminResult parsed = parseObject(json, doc, "JSON de WiFi invalido");
  if (!parsed.ok()) return parsed;
  JsonObjectConst root = doc.as<JsonObjectConst>();
  if (!root["ssid"].is<const char*>())
    return {WebAdminError::InvalidInput, "", "ssid debe ser string"};
  if (!root["pass"].isUnbound() && !root["pass"].is<const char*>())
    return {WebAdminError::InvalidInput, "", "pass debe ser string"};

  input.ssid = root["ssid"].as<std::string>();
  input.pass = root["pass"].is<const char*>()
    ? root["pass"].as<std::string>() : std::string();
  if (const char* error = validateSsid(input.ssid))
    return {WebAdminError::InvalidInput, "", error};
  if (const char* error = validatePass(input.pass))
    return {WebAdminError::InvalidInput, "", error};
  return {};
}

static WebAdminResult readWifiArray(const std::string& storedJson,
                                    JsonDocument& doc, JsonArray& networks) {
  WebAdminResult parsed = parseObject(storedJson, doc, "config JSON invalido");
  if (!parsed.ok()) return parsed;
  JsonObject root = doc.as<JsonObject>();
  JsonVariant wifi = root["wifi"];
  if (wifi.isNull()) {
    root.remove("wifi");
    networks = root["wifi"].to<JsonArray>();
    return {};
  }
  if (!wifi.is<JsonArray>())
    return {WebAdminError::InvalidInput, "", "wifi debe ser array"};
  networks = wifi.as<JsonArray>();
  for (JsonVariant item : networks) {
    if (!item.is<JsonObject>() || !item["ssid"].is<const char*>() ||
        (!item["pass"].isNull() && !item["pass"].is<const char*>()))
      return {WebAdminError::InvalidInput, "", "config wifi invalido"};
  }
  return {};
}

static WebAdminResult serializeConfig(JsonDocument& doc) {
  if (doc.overflowed())
    return {WebAdminError::NoMemory, "", "sin memoria para modificar config"};
  std::string json;
  serializeJson(doc, json);
  if (json.size() > WEB_CONFIG_MAX_BYTES)
    return {WebAdminError::TooLarge, "", "config demasiado grande"};
  return {WebAdminError::None, json, ""};
}

WebAdminResult webadminWifiUpsert(const std::string& storedJson,
                                 const std::string& submittedJson) {
  WifiInput input;
  WebAdminResult inputResult = parseWifiInput(submittedJson, input);
  if (!inputResult.ok()) return inputResult;

  JsonDocument doc;
  JsonArray networks;
  WebAdminResult configResult = readWifiArray(storedJson, doc, networks);
  if (!configResult.ok()) return configResult;

  int firstMatch = -1;
  for (std::size_t i = 0; i < networks.size(); ++i) {
    const char* existing = networks[i]["ssid"].as<const char*>();
    if (existing && input.ssid == existing) {
      if (firstMatch < 0) firstMatch = static_cast<int>(i);
      else networks.remove(i--);
    }
  }

  JsonObject network;
  if (firstMatch >= 0) {
    network = networks[static_cast<std::size_t>(firstMatch)].as<JsonObject>();
  } else {
    if (networks.size() >= WEB_WIFI_MAX_NETWORKS)
      return {WebAdminError::LimitReached, "", "se alcanzo el maximo de 16 redes"};
    network = networks.add<JsonObject>();
    network["ssid"] = input.ssid;
    network["pass"] = "";
  }
  if (!input.pass.empty()) network["pass"] = input.pass;

  return serializeConfig(doc);
}

WebAdminResult webadminWifiDelete(const std::string& storedJson,
                                 const std::string& ssid) {
  if (const char* error = validateSsid(ssid))
    return {WebAdminError::InvalidInput, "", error};

  JsonDocument doc;
  JsonArray networks;
  WebAdminResult configResult = readWifiArray(storedJson, doc, networks);
  if (!configResult.ok()) return configResult;

  bool removed = false;
  for (std::size_t i = 0; i < networks.size();) {
    const char* existing = networks[i]["ssid"].as<const char*>();
    if (existing && ssid == existing) {
      networks.remove(i);
      removed = true;
    } else {
      ++i;
    }
  }
  if (!removed)
    return {WebAdminError::NotFound, "", "red WiFi no encontrada"};
  return serializeConfig(doc);
}
