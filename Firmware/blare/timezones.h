#pragma once
#include <stdint.h>

struct TzEntry {
  const char *label;
  const char *posix;  // POSIX TZ string, includes daylight saving rules
};

extern const TzEntry TIMEZONES[];
extern const uint8_t TZ_COUNT;
