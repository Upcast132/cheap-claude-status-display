#pragma once

#include <string>

constexpr const char* LEGACY_RESET_WIDGET_TYPE = "reset_countdown";
constexpr const char* DAILY_RESET_WIDGET_TYPE = "reset_diario";
constexpr const char* WEEKLY_RESET_WIDGET_TYPE = "reset_semanal";
constexpr int RESET_WIDGET_GAP = 4;

inline std::string migratedResetId(const std::string& legacyId,
                                   const char* period) {
  return legacyId + "-" + period;
}

// Prefiere colocar el reset semanal debajo. Si no cabe, lo coloca arriba;
// cuando dos copias no caben sin solaparse, conserva una geometría válida.
inline int migratedWeeklyResetY(int y, int h, int screenHeight) {
  const int below = y + h + RESET_WIDGET_GAP;
  if (h > 0 && below <= screenHeight - h) return below;
  const int above = y - h - RESET_WIDGET_GAP;
  if (h > 0 && above >= 0) return above;
  return y;
}
