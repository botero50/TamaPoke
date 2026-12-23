#pragma once
#include <stdint.h>
#include "batcurve.h"

// The battery percentage the user sees. The AXP2101's own gauge is not used: it is not calibrated
// for this cell and jumps. The percentage is our own: the voltage is cleaned (median of 5, then a
// slow average), turned into a percentage with BAT_CURVE, and the SHOWN value follows it with a
// speed limit, so a load dip, a charger blip or a plug / unplug cannot make it jump. Pure logic,
// host-tested (batgauge_test.cpp). The power-off rule stays in BatMonitor (batcurve.h).
enum BatChg : uint8_t {
  BG_DISCHARGE = 0,   // on battery
  BG_CHARGING = 1,    // USB in and the charger is working (pre, constant current or constant voltage)
  BG_DONE = 2,        // USB in and the charger says the charge is done
  BG_USB_IDLE = 3,    // USB in, not charging, not done (the charger is paused or stopped)
};

#define BG_MEDIAN_N 5
#define BG_SLOW_DIV 16              // slow average: 1/16 of the gap per reading (about 30 s at 2 s)
#define BG_DOWN_MS 15000UL          // the shown value falls 1 point per this much...
#define BG_DOWN_GAP 3               // ...but only once the voltage's value has been this many points below it...
#define BG_DOWN_WAIT_MS 60000UL     // ...for this long (a load dip is over sooner; a real drain is slow)
#define BG_UP_MS 120000UL           // ...rises 1 point per this much, after the target stayed above it
#define BG_UP_GAP 3                 // ...at least this many points above the shown value
#define BG_CHARGE_UP_MS 60000UL     // while charging it rises 1 point per this much
#define BG_UNPLUG_HOLD_MS 60000UL   // after unplugging the value is held while the voltage relaxes
#define BG_FULL_MV 4150             // USB in, not charging and at least this: full
#define BG_RESTORE_GAP 15           // a saved value further than this from the voltage's value is dropped

struct BatGauge {
  int16_t raw[BG_MEDIAN_N] = {};
  uint8_t nRaw = 0, iRaw = 0;
  int slowMv = 0;                 // the slow average, in mV
  int slowQ = 0;                  // the same, in 1/16 mV (so the average reaches the reading and does not stall)
  int shown = -1;                 // -1 = no value yet
  int restored = -1;              // the value saved before a reboot, used by the first reading only
  uint8_t prev = 255;             // the state of the previous reading (255 = none)
  uint32_t lastDown = 0, lastUp = 0, riseSince = 0, fallSince = 0, changedAt = 0;

  void reset() { *this = BatGauge(); }
  void restore(int pct) { restored = (pct >= 0 && pct <= 100) ? pct : -1; }

  static int median(const int16_t *a, uint8_t n) {
    int16_t t[BG_MEDIAN_N];
    for (uint8_t i = 0; i < n; i++) t[i] = a[i];
    for (uint8_t i = 1; i < n; i++) {
      int16_t v = t[i]; int j = i - 1;
      while (j >= 0 && t[j] > v) { t[j + 1] = t[j]; j--; }
      t[j + 1] = v;
    }
    return t[n / 2];
  }

  // One reading (every ~2 s). mv <= 0: no battery reading. Returns the shown percentage, -1 for none.
  int sample(int mv, BatChg st, uint32_t now) {
    if (mv <= 0) return -1;
    raw[iRaw] = (int16_t)mv; iRaw = (iRaw + 1) % BG_MEDIAN_N; if (nRaw < BG_MEDIAN_N) nRaw++;
    const int med = median(raw, nRaw);
    slowQ = slowQ ? slowQ + ((med << 4) - slowQ) / BG_SLOW_DIV : (med << 4);
    slowMv = (slowQ + 8) >> 4;
    int target = batPercentFromMv(slowMv);
    if (st == BG_CHARGING && target > 99) target = 99;

    if (shown < 0) {   // the first reading
      shown = target;
      if (restored >= 0 && restored - target <= BG_RESTORE_GAP && target - restored <= BG_RESTORE_GAP) shown = restored;
      if (st == BG_DONE) shown = 100;
      lastDown = lastUp = now; riseSince = 0; changedAt = now;
      prev = st;
      return shown;
    }
    if (st != prev) {
      changedAt = now;                            // plugged, unplugged, charge done...
      riseSince = 0; fallSince = 0;
      prev = st;
    }
    if (st == BG_DONE) { shown = 100; return shown; }
    if (st == BG_USB_IDLE && slowMv >= BG_FULL_MV) { shown = 100; return shown; }
    if (st == BG_CHARGING) {                      // never falls; rises slowly toward the voltage
      if (target > shown && (uint32_t)(now - lastUp) >= BG_CHARGE_UP_MS) { shown++; lastUp = now; }
      return shown;
    }
    // on battery (or USB in and idle): follow the voltage with a speed limit
    if (st == BG_DISCHARGE && (uint32_t)(now - changedAt) < BG_UNPLUG_HOLD_MS) return shown;
    if (target <= shown - BG_DOWN_GAP) {
      riseSince = 0;
      if (!fallSince) fallSince = now ? now : 1;
      if ((uint32_t)(now - fallSince) >= BG_DOWN_WAIT_MS && (uint32_t)(now - lastDown) >= BG_DOWN_MS) { shown--; lastDown = now; }
    } else if (target >= shown + BG_UP_GAP) {
      fallSince = 0;
      if (!riseSince) riseSince = now ? now : 1;
      if ((uint32_t)(now - riseSince) >= BG_UP_MS && (uint32_t)(now - lastUp) >= BG_UP_MS) { shown++; lastUp = now; }
    } else {
      riseSince = 0; fallSince = 0;
    }
    return shown;
  }
};
