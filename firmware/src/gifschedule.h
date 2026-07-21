#pragma once

#include <cstdint>

constexpr int GIF_FALLBACK_FRAME_DELAY_MS = 100;

struct GifFrameSchedule {
  std::uint32_t nextFrameMs = 0;
  bool immediate = true;
};

void gifScheduleReset(GifFrameSchedule& schedule);
bool gifScheduleDue(const GifFrameSchedule& schedule, std::uint32_t nowMs);
void gifScheduleAfterFrame(GifFrameSchedule& schedule,
                           std::uint32_t frameStartedMs, int delayMs);
