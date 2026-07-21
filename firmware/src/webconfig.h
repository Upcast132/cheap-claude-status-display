#pragma once
#include <cstddef>
#include <string>

constexpr std::size_t WEB_CONFIG_MAX_BYTES = 16 * 1024;
constexpr int WEB_CONFIG_MIN_POLL_SECONDS = 5;
constexpr int WEB_CONFIG_MAX_POLL_SECONDS = 3600;
constexpr int WEB_CONFIG_MIN_PORT = 1;
constexpr int WEB_CONFIG_MAX_PORT = 65535;
constexpr std::size_t WEB_CONFIG_MAX_WIDGETS = 32;
constexpr int WEB_CONFIG_SCREEN_WIDTH = 320;
constexpr int WEB_CONFIG_SCREEN_HEIGHT = 240;

enum class WebConfigError {
  None,
  InvalidJson,
  InvalidRoot,
  InvalidSchema,
  NoMemory,
};

struct WebConfigResult {
  WebConfigError error = WebConfigError::None;
  std::string json;
  const char* message = "";

  bool ok() const { return error == WebConfigError::None; }
};

// Vista segura y normalizada para GET /api/config: los secretos siempre quedan
// vacíos y los widgets reset_countdown heredados se separan por periodo.
WebConfigResult webconfigRedact(const std::string& storedJson);

// Normaliza y valida el POST; combina únicamente secretos redactados con la
// config almacenada.
WebConfigResult webconfigPrepare(const std::string& submittedJson,
                                 const std::string& storedJson);
