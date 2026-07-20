#include "timekeeper.h"
#include <Arduino.h>
#include <time.h>

void ntpBegin(const char* tz) {
  configTzTime(tz, "pool.ntp.org", "time.google.com");
}

long nowEpoch() {
  time_t t = time(nullptr);
  return t > 1000000000 ? (long)t : 0;   // <2001 → todavía sin sync NTP
}
