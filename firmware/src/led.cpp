#include "led.h"

namespace {
constexpr uint32_t THINKING_PERIOD_MS = 2000;
constexpr uint32_t ERROR_DURATION_MS = 3000;
constexpr uint32_t ERROR_BLINK_MS = 250;
constexpr uint8_t THINKING_MIN = 24;
constexpr uint8_t THINKING_MAX = 232;

LedRgb baseColor(LedActivity activity, uint32_t elapsedMs) {
  switch (activity) {
    case LedActivity::Idle:
      return {0, 0, 0};
    case LedActivity::Waiting:
      return {255, 96, 0};
    case LedActivity::Thinking: {
      const uint32_t halfPeriod = THINKING_PERIOD_MS / 2;
      const uint32_t phase = elapsedMs % THINKING_PERIOD_MS;
      const uint32_t ramp = phase <= halfPeriod
        ? phase : THINKING_PERIOD_MS - phase;
      const uint8_t brightness = static_cast<uint8_t>(
        THINKING_MIN +
        (ramp * static_cast<uint32_t>(THINKING_MAX - THINKING_MIN)) /
          halfPeriod);
      return {0, brightness, brightness};
    }
    case LedActivity::Error:
      break;
  }
  return {0, 0, 0};
}
}  // namespace

bool ledParseActivity(const std::string& value, LedActivity& activity) {
  if (value == "idle") activity = LedActivity::Idle;
  else if (value == "thinking") activity = LedActivity::Thinking;
  else if (value == "waiting") activity = LedActivity::Waiting;
  else if (value == "error") activity = LedActivity::Error;
  else return false;
  return true;
}

const char* ledActivityName(LedActivity activity) {
  switch (activity) {
    case LedActivity::Idle: return "idle";
    case LedActivity::Thinking: return "thinking";
    case LedActivity::Waiting: return "waiting";
    case LedActivity::Error: return "error";
  }
  return "unknown";
}

uint8_t ledCommonAnodeDuty(uint8_t brightness) {
  return static_cast<uint8_t>(255 - brightness);
}

bool LedAnimation::apply(const std::string& value, uint32_t nowMs) {
  LedActivity activity;
  if (!ledParseActivity(value, activity)) return false;
  apply(activity, nowMs);
  return true;
}

void LedAnimation::apply(LedActivity activity, uint32_t nowMs) {
  if (activity == LedActivity::Error) {
    errorStartedMs_ = nowMs;
    errorPending_ = true;
    return;
  }
  baseActivity_ = activity;
  baseStartedMs_ = nowMs;
}

bool LedAnimation::errorActiveAt(uint32_t nowMs) const {
  return errorPending_ &&
    static_cast<uint32_t>(nowMs - errorStartedMs_) < ERROR_DURATION_MS;
}

LedRgb LedAnimation::colorAt(uint32_t nowMs) {
  if (errorPending_) {
    const uint32_t elapsed = static_cast<uint32_t>(nowMs - errorStartedMs_);
    if (elapsed < ERROR_DURATION_MS) {
      return (elapsed / ERROR_BLINK_MS) % 2 == 0
        ? LedRgb{255, 0, 0} : LedRgb{0, 0, 0};
    }
    errorPending_ = false;
  }
  return baseColor(baseActivity_,
                   static_cast<uint32_t>(nowMs - baseStartedMs_));
}

#ifdef ARDUINO

#include <Arduino.h>

namespace {
// Pinout de la definicion Sunton ESP32-2432S024C. El LED es common-anode:
// HIGH apaga cada canal y el duty fisico es el inverso del brillo RGB.
constexpr uint8_t LED_RED_PIN = 4;
constexpr uint8_t LED_GREEN_PIN = 16;
constexpr uint8_t LED_BLUE_PIN = 17;
constexpr uint32_t LED_PWM_HZ = 5000;
constexpr uint8_t LED_PWM_BITS = 8;

LedAnimation animation;
portMUX_TYPE animationMux = portMUX_INITIALIZER_UNLOCKED;
LedRgb lastColor;
bool haveLastColor = false;
bool redAttached = false;
bool greenAttached = false;
bool blueAttached = false;
TaskHandle_t animationTask = nullptr;

void writeChannel(uint8_t pin, bool attached, uint8_t brightness) {
  if (attached) ledcWrite(pin, ledCommonAnodeDuty(brightness));
}

void writeColor(const LedRgb& color) {
  writeChannel(LED_RED_PIN, redAttached, color.red);
  writeChannel(LED_GREEN_PIN, greenAttached, color.green);
  writeChannel(LED_BLUE_PIN, blueAttached, color.blue);
}

void runAnimation(void*) {
  for (;;) {
    ledTick();
    vTaskDelay(pdMS_TO_TICKS(20));
  }
}
}  // namespace

void ledBegin() {
  // Evita un destello al arrancar antes de que LEDC tome control de los pines.
  pinMode(LED_RED_PIN, OUTPUT);
  pinMode(LED_GREEN_PIN, OUTPUT);
  pinMode(LED_BLUE_PIN, OUTPUT);
  digitalWrite(LED_RED_PIN, HIGH);
  digitalWrite(LED_GREEN_PIN, HIGH);
  digitalWrite(LED_BLUE_PIN, HIGH);

  redAttached = ledcAttach(LED_RED_PIN, LED_PWM_HZ, LED_PWM_BITS);
  greenAttached = ledcAttach(LED_GREEN_PIN, LED_PWM_HZ, LED_PWM_BITS);
  blueAttached = ledcAttach(LED_BLUE_PIN, LED_PWM_HZ, LED_PWM_BITS);
  writeColor({0, 0, 0});
  haveLastColor = false;

  Serial.printf("[led] RGB common-anode R=%u G=%u B=%u PWM=%luHz: %s\n",
                LED_RED_PIN, LED_GREEN_PIN, LED_BLUE_PIN,
                static_cast<unsigned long>(LED_PWM_HZ),
                redAttached && greenAttached && blueAttached ? "ok" : "fallo");
  if (animationTask == nullptr &&
      xTaskCreate(runAnimation, "led-animation", 2048, nullptr, 1,
                  &animationTask) != pdPASS) {
    animationTask = nullptr;
    Serial.println("[led] no se pudo iniciar la tarea de animacion");
  }
}

bool ledSetActivity(const std::string& value) {
  LedActivity activity;
  if (!ledParseActivity(value, activity)) return false;
  const uint32_t nowMs = millis();
  portENTER_CRITICAL(&animationMux);
  animation.apply(activity, nowMs);
  portEXIT_CRITICAL(&animationMux);
  Serial.printf("[led] estado %s\n", ledActivityName(activity));
  return true;
}

void ledTick() {
  const uint32_t nowMs = millis();
  portENTER_CRITICAL(&animationMux);
  const LedRgb color = animation.colorAt(nowMs);
  portEXIT_CRITICAL(&animationMux);
  if (!haveLastColor || color != lastColor) {
    writeColor(color);
    lastColor = color;
    haveLastColor = true;
  }
}

#endif  // ARDUINO
