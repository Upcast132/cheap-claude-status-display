#pragma once

#include <cstdint>
#include <string>

enum class LedActivity {
  Idle,
  Thinking,
  Waiting,
  Error,
};

struct LedRgb {
  uint8_t red = 0;
  uint8_t green = 0;
  uint8_t blue = 0;

  bool operator==(const LedRgb& other) const {
    return red == other.red && green == other.green && blue == other.blue;
  }
  bool operator!=(const LedRgb& other) const { return !(*this == other); }
};

bool ledParseActivity(const std::string& value, LedActivity& activity);
const char* ledActivityName(LedActivity activity);
uint8_t ledCommonAnodeDuty(uint8_t brightness);

// Logica portable. "error" es una capa transitoria y nunca reemplaza el
// estado continuo (idle/thinking/waiting) al que se vuelve luego del flash.
class LedAnimation {
public:
  bool apply(const std::string& value, uint32_t nowMs);
  void apply(LedActivity activity, uint32_t nowMs);
  LedRgb colorAt(uint32_t nowMs);
  LedActivity baseActivity() const { return baseActivity_; }
  bool errorActiveAt(uint32_t nowMs) const;

private:
  LedActivity baseActivity_ = LedActivity::Idle;
  uint32_t baseStartedMs_ = 0;
  uint32_t errorStartedMs_ = 0;
  bool errorPending_ = false;
};

// Driver del LED onboard. Estas funciones solo tienen implementacion en placa;
// las declaraciones permanecen visibles para que led.h sea testeable en host.
void ledBegin();
bool ledSetActivity(const std::string& value);
void ledTick();
