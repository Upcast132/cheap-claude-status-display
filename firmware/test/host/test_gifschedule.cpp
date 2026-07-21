#include "framework.h"
#include "gifschedule.h"
#include <cstdint>

int main() {
  GifFrameSchedule schedule;

  // El primer frame queda disponible inmediatamente.
  CHECK(gifScheduleDue(schedule, 1000));

  // Un frame de 300 ms no puede avanzar al ritmo del loop de 30 ms.
  gifScheduleAfterFrame(schedule, 1000, 300);
  CHECK(!gifScheduleDue(schedule, 1000));
  CHECK(!gifScheduleDue(schedule, 1299));
  CHECK(gifScheduleDue(schedule, 1300));

  // Un delay ausente o inválido usa un fallback visible y no bloqueante.
  gifScheduleAfterFrame(schedule, 2000, 0);
  CHECK(!gifScheduleDue(schedule, 2099));
  CHECK(gifScheduleDue(schedule, 2100));
  gifScheduleAfterFrame(schedule, 3000, -25);
  CHECK(!gifScheduleDue(schedule, 3099));
  CHECK(gifScheduleDue(schedule, 3100));

  // La comparación sigue funcionando cuando millis() desborda uint32_t.
  gifScheduleAfterFrame(schedule, UINT32_MAX - 15U, 32);
  CHECK(!gifScheduleDue(schedule, 15));
  CHECK(gifScheduleDue(schedule, 16));

  // Abrir/reiniciar un GIF vuelve a habilitar el primer frame ya.
  gifScheduleReset(schedule);
  CHECK(gifScheduleDue(schedule, 4000));

  RUN_DONE();
}
