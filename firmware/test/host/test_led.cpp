#include "framework.h"
#include "led.h"
#include <cstdint>
#include <limits>

static int stateValue(LedActivity state) {
  return static_cast<int>(state);
}

int main() {
  LedActivity parsed = LedActivity::Error;
  CHECK(ledParseActivity("idle", parsed));
  CHECK_EQ(stateValue(parsed), stateValue(LedActivity::Idle));
  CHECK(ledParseActivity("thinking", parsed));
  CHECK_EQ(stateValue(parsed), stateValue(LedActivity::Thinking));
  CHECK(ledParseActivity("waiting", parsed));
  CHECK_EQ(stateValue(parsed), stateValue(LedActivity::Waiting));
  CHECK(ledParseActivity("error", parsed));
  CHECK_EQ(stateValue(parsed), stateValue(LedActivity::Error));
  CHECK(!ledParseActivity("unknown", parsed));
  CHECK(!ledParseActivity("Thinking", parsed));
  CHECK(!ledParseActivity("", parsed));

  LedAnimation animation;
  LedRgb off{0, 0, 0};
  CHECK_EQ(animation.colorAt(0), off);
  CHECK_EQ(stateValue(animation.baseActivity()), stateValue(LedActivity::Idle));

  CHECK(animation.apply("waiting", 100));
  LedRgb amber{255, 96, 0};
  CHECK_EQ(animation.colorAt(100), amber);
  CHECK_EQ(animation.colorAt(9000), amber);

  CHECK(animation.apply("thinking", 1000));
  const LedRgb pulseLow = animation.colorAt(1000);
  const LedRgb pulseMid = animation.colorAt(1500);
  const LedRgb pulseHigh = animation.colorAt(2000);
  const LedRgb pulseDown = animation.colorAt(2500);
  CHECK_EQ(pulseLow.red, 0);
  CHECK_EQ(pulseLow.green, pulseLow.blue);
  CHECK(pulseLow.green > 0);
  CHECK(pulseMid.green > pulseLow.green);
  CHECK(pulseHigh.green > pulseMid.green);
  CHECK_EQ(pulseDown, pulseMid);
  CHECK_EQ(animation.colorAt(3000), pulseLow);

  // Un error se superpone sin reemplazar el estado continuo vigente.
  CHECK(animation.apply("error", 3200));
  CHECK(animation.errorActiveAt(3200));
  CHECK_EQ(stateValue(animation.baseActivity()),
           stateValue(LedActivity::Thinking));
  LedRgb red{255, 0, 0};
  CHECK_EQ(animation.colorAt(3200), red);
  CHECK_EQ(animation.colorAt(3450), off);
  CHECK_EQ(animation.colorAt(3700), red);

  // Un estado nuevo durante el flash actualiza el fondo, no corta el error.
  CHECK(animation.apply("waiting", 3800));
  CHECK(animation.errorActiveAt(3800));
  CHECK_EQ(stateValue(animation.baseActivity()),
           stateValue(LedActivity::Waiting));
  CHECK_EQ(animation.colorAt(6199), off);
  CHECK(!animation.errorActiveAt(6200));
  CHECK_EQ(animation.colorAt(6200), amber);

  // Un estado desconocido no puede alterar ni el fondo ni la animacion.
  CHECK(!animation.apply("bogus", 7000));
  CHECK_EQ(stateValue(animation.baseActivity()),
           stateValue(LedActivity::Waiting));
  CHECK_EQ(animation.colorAt(7000), amber);

  // El calculo temporal sigue funcionando cuando millis() desborda uint32_t.
  const uint32_t nearWrap = std::numeric_limits<uint32_t>::max() - 999;
  CHECK(animation.apply("error", nearWrap));
  CHECK(animation.errorActiveAt(500));
  CHECK(!animation.errorActiveAt(2000));
  CHECK_EQ(animation.colorAt(2000), amber);
  CHECK(!animation.errorActiveAt(nearWrap));

  CHECK_EQ(ledCommonAnodeDuty(0), 255);
  CHECK_EQ(ledCommonAnodeDuty(255), 0);
  CHECK_EQ(ledCommonAnodeDuty(96), 159);

  RUN_DONE();
}
