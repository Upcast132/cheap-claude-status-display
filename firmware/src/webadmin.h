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

enum class WebAssetUploadPhase {
  Empty,
  Receiving,
  PartComplete,
  RequestComplete,
  Invalid,
};

struct WebAssetUploadGate {
  WebAssetUploadPhase phase = WebAssetUploadPhase::Empty;
  std::size_t received = 0;
  unsigned int parts = 0;
};

// Estado portable del multipart: terminar una parte no autoriza publicar;
// únicamente el handler de request completa avanza a RequestComplete.
bool webadminUploadBeginPart(WebAssetUploadGate& gate);
bool webadminUploadAcceptChunk(WebAssetUploadGate& gate, std::size_t index,
                               std::size_t len, bool final);
bool webadminUploadCompleteRequest(WebAssetUploadGate& gate);
bool webadminUploadPublishable(const WebAssetUploadGate& gate);
bool webadminUploadChunkFits(std::size_t freeBytes, std::size_t chunkBytes);

enum class WebAssetReference {
  NotReferenced,
  Referenced,
  InvalidConfig,
};

// Consulta únicamente widgets imagen/gif. Un config que no se puede interpretar
// se distingue de "sin referencia" para que DELETE falle de forma segura.
WebAssetReference webadminAssetReference(const std::string& configJson,
                                         const std::string& assetPath);

// Patrón estricto de los temporales creados por collectAssetUpload().
bool webadminIsUploadTempPath(const std::string& path);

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

// Convierte una URL pública de primer nivel (/foto.jpg) al mismo nombre seguro.
AssetNameResult webadminAssetUrlPath(const std::string& urlPath);

// Mutaciones puras de config.json. Conservan campos desconocidos y no redactan
// el resultado: el llamador lo persiste, pero nunca debe enviarlo al cliente.
WebAdminResult webadminWifiUpsert(const std::string& storedJson,
                                 const std::string& submittedJson);
WebAdminResult webadminWifiDelete(const std::string& storedJson,
                                 const std::string& ssid);
