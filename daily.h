#pragma once
#include <stdint.h>

// "One a day" mode: a new Pokemon every morning. Its day runs from 8:00 to 8:00, local time (the clock
// keeps local time). The first evolution is offered at 14:00, the second at 20:00, and at the next 8:00
// it goes to the box and the new one hatches.
#define DAILY_START_SECS (8UL * 3600)
#define DAILY_EVO1_SECS (6UL * 3600)     // after the start: 14:00
#define DAILY_EVO2_SECS (12UL * 3600)    // 20:00
#define DAILY_LEVEL_SECS 1200UL          // at least a level every 20 minutes of its day

// How long an egg waits before it hatches by itself: 3 minutes as always, but the morning egg of One a day
// stays an egg for 10, so the owner can see it (tapping it three times still hatches it at once).
#define DAILY_EGG_MIN 10
#define CLASSIC_EGG_MIN 3
static inline uint32_t eggHatchMin(bool daily) { return daily ? DAILY_EGG_MIN : CLASSIC_EGG_MIN; }

static inline uint32_t dailyIndex(uint32_t epoch) { return (epoch - DAILY_START_SECS) / 86400; }
static inline uint32_t dailySecs(uint32_t epoch) { return (epoch - DAILY_START_SECS) % 86400; }
static inline uint8_t dailyEvosDue(uint32_t epoch) {
  const uint32_t s = dailySecs(epoch);
  return s >= DAILY_EVO2_SECS ? 2 : s >= DAILY_EVO1_SECS ? 1 : 0;
}
static inline uint16_t dailyLevelFloor(uint32_t secs) { return (uint16_t)(1 + secs / DAILY_LEVEL_SECS); }
