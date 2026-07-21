#include "gifschedule.h"

void gifScheduleReset(GifFrameSchedule& schedule) {
  schedule = GifFrameSchedule{};
}

bool gifScheduleDue(const GifFrameSchedule& schedule, std::uint32_t nowMs) {
  return schedule.immediate ||
    static_cast<std::int32_t>(nowMs - schedule.nextFrameMs) >= 0;
}

void gifScheduleAfterFrame(GifFrameSchedule& schedule,
                           std::uint32_t frameStartedMs, int delayMs) {
  const int effectiveDelay =
    delayMs > 0 ? delayMs : GIF_FALLBACK_FRAME_DELAY_MS;
  schedule.nextFrameMs =
    frameStartedMs + static_cast<std::uint32_t>(effectiveDelay);
  schedule.immediate = false;
}
