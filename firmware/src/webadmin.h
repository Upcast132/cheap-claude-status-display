#pragma once
#include <cstddef>
#include <string>

constexpr std::size_t WEB_ASSET_MAX_NAME_BYTES = 64;
constexpr std::size_t WEB_WIFI_MAX_NETWORKS = 16;
constexpr std::size_t WEB_WIFI_MAX_BODY_BYTES = 512;
constexpr std::size_t WEB_WIFI_MAX_SSID_BYTES = 32;
constexpr std::size_t WEB_WIFI_MIN_PASS_BYTES = 8;
constexpr std::size_t WEB_WIFI_MAX_PASS_BYTES = 63;

enum class AssetNameError {
  None,
  Empty,
  TooLong,
  Unsafe,
  Reserved,
  UnsupportedExtension,
};

struct AssetNameResult {
  AssetNameError error = AssetNameError::None;
  std::string name;
  std::string path;
  const char* message = "";

  bool ok() const { return error == AssetNameError::None; }
};

enum class WebAdminError {
  None,
  InvalidJson,
  InvalidRoot,
  InvalidInput,
  LimitReached,
  NotFound,
  TooLarge,
  NoMemory,
};

struct WebAdminResult {
  WebAdminError error = WebAdminError::None;
  std::string json;
  const char* message = "";

  bool ok() const { return error == WebAdminError::None; }
};

// Acepta únicamente un basename JPG/JPEG/GIF seguro y devuelve su path LittleFS.
AssetNameResult webadminAssetName(const std::string& submittedName);

// Mutaciones puras de config.json. Conservan campos desconocidos y no redactan
// el resultado: el llamador lo persiste, pero nunca debe enviarlo al cliente.
WebAdminResult webadminWifiUpsert(const std::string& storedJson,
                                 const std::string& submittedJson);
WebAdminResult webadminWifiDelete(const std::string& storedJson,
                                 const std::string& ssid);
