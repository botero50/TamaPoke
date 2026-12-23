// The battery percentage that is shown (batgauge.h): filtered voltage, a speed limit on the shown
// value, the charger state, plugging and unplugging, and a reboot. Pure logic: what it cannot say is
// whether this watch's cell follows BAT_CURVE; that is what BATLOG on the real device is for.
#include "Arduino.h"
#include "Preferences.h"
#include "pet.h"
#include "steps.h"
#include "batgauge.h"
#include <cstdio>
#include <cmath>
uint32_t g_seed = 11; FakeSerial Serial; FakeESP ESP; FakeWire Wire;
volatile int g_touchX = 0, g_touchY = 0; volatile bool g_touchDown = false; bool wasPressed = false;
static uint32_t g_ms = 0; uint32_t millis() { return g_ms; }
void FakeESP::restart() { exit(0); }
int FakeSerial::available() { return 0; } String FakeSerial::readStringUntil(char) { return String(""); }
void sfxPlay(uint8_t) {}
static int bad = 0;
static void ck(bool ok, const char *w) { printf("%s  %s\n", ok ? "PASS" : "FAIL", w); if (!ok) bad++; }

// feeds a constant reading every 2 s for `secs`, returns the last shown value
static int run(BatGauge &g, int mv, BatChg st, uint32_t &t, int secs) {
  int p = g.shown;
  for (int i = 0; i < secs / 2; i++) { t += 2000; p = g.sample(mv, st, t); }
  return p;
}

int main() {
  // ---- no reading, first reading
  {
    BatGauge g;
    ck(g.sample(0, BG_DISCHARGE, 1000) == -1, "no battery reading says so");
    ck(g.sample(3840, BG_DISCHARGE, 3000) == 50, "the first reading is the curve's value (3.84 V is 50 %)");
  }
  // ---- a load dip on battery
  {
    BatGauge g; uint32_t t = 0;
    run(g, 3950, BG_DISCHARGE, t, 120);            // 70 %
    const int before = g.shown;
    int mn = 100;
    for (int i = 0; i < 10; i++) { t += 2000; int p = g.sample(3750, BG_DISCHARGE, t); if (p < mn) mn = p; }   // 150-200 mV sag for 20 s
    ck(before - mn <= 1, "a 20 s load sag of 200 mV moves the shown value by at most 1 point");
    run(g, 3950, BG_DISCHARGE, t, 60);
    ck(before - g.shown <= 1, "and it is where it was a minute later");
  }
  // ---- spikes
  {
    BatGauge g; uint32_t t = 0;
    run(g, 3900, BG_DISCHARGE, t, 100);
    const int before = g.shown, slow = g.slowMv;
    t += 2000; g.sample(5000, BG_DISCHARGE, t);
    t += 2000; g.sample(1200, BG_DISCHARGE, t);
    ck(abs(g.slowMv - slow) < 12 && before - g.shown <= 1, "a lone 5000 mV or 1200 mV reading is ignored by the median");
  }
  // ---- falling and rising are speed-limited
  {
    BatGauge g; uint32_t t = 0;
    run(g, 4000, BG_DISCHARGE, t, 120);            // about 77 %
    const int a = g.shown;
    run(g, 3700, BG_DISCHARGE, t, 120);            // the voltage falls a lot: the value follows slowly
    ck(a - g.shown <= 9, "two minutes after a big voltage drop the value fell at most 8 points");   // 1 point per 15 s after a 60 s wait
    int last = g.shown; bool steady = true;
    for (int i = 0; i < 2000; i++) { t += 2000; int p = g.sample(3700, BG_DISCHARGE, t); if (p > last) steady = false; last = p; }
    const int want = batPercentFromMv(3700);
    ck(steady && last >= want && last <= want + 2, "it settles within 2 points of the curve's value and never rises on the way");
    // recovery: the voltage stays up, the value rises, but slowly and only after 2 minutes
    const int low = g.shown;
    run(g, 3900, BG_DISCHARGE, t, 100);
    ck(g.shown == low, "a recovery shorter than 2 minutes does not raise it");
    run(g, 3900, BG_DISCHARGE, t, 600);
    ck(g.shown > low && g.shown - low <= 6, "a long recovery raises it slowly (1 point per 2 minutes)");
  }
  // ---- charging
  {
    BatGauge g; uint32_t t = 0;
    run(g, 3800, BG_CHARGING, t, 60);              // about 40 %
    int last = g.shown, start = last; bool mono = true, capped = true;
    for (int mv = 3800; mv <= 4190; mv += 5) {
      for (int k = 0; k < 40; k++) { t += 2000; int p = g.sample(mv, BG_CHARGING, t); if (p < last) mono = false; if (p > 99) capped = false; last = p; }
    }
    ck(mono, "while charging the value never falls");
    ck(capped, "and it does not reach 100 until the charger says it is done");
    ck(last > start, "it did rise during the charge");
    t += 2000;
    ck(g.sample(4195, BG_DONE, t) == 100, "charge done is 100");
  }
  // ---- plug / unplug flapping
  {
    BatGauge g; uint32_t t = 0;
    run(g, 3950, BG_DISCHARGE, t, 120);
    const int before = g.shown;
    int mn = 100, mx = 0;
    for (int i = 0; i < 10; i++) {
      t += 2000; int a = g.sample(4100, BG_CHARGING, t);
      t += 2000; int b = g.sample(3950, BG_DISCHARGE, t);
      if (a < mn) mn = a; if (b < mn) mn = b; if (a > mx) mx = a; if (b > mx) mx = b;
    }
    ck(mx - before <= 1 && before - mn <= 1, "plugging and unplugging ten times in a minute moves it by at most a point");
  }
  // ---- unplug right after a full charge
  {
    BatGauge g; uint32_t t = 0;
    run(g, 4190, BG_CHARGING, t, 120);
    t += 2000; g.sample(4195, BG_DONE, t);
    ck(g.shown == 100, "full on the charger");
    int p = run(g, 4120, BG_DISCHARGE, t, 50);
    ck(p == 100, "the first minute after unplugging it is held at 100");
    p = run(g, 4120, BG_DISCHARGE, t, 600);
    ck(p < 100 && p >= 85, "then it falls slowly, not at once (10 minutes later: 85 to 99)");
  }
  // ---- USB in, not charging
  {
    BatGauge g; uint32_t t = 0;
    run(g, 4170, BG_USB_IDLE, t, 120);
    ck(g.shown == 100, "USB in, not charging and at least 4.15 V is full");
    BatGauge h; uint32_t u = 0;
    run(h, 3900, BG_USB_IDLE, u, 120);
    ck(h.shown == batPercentFromMv(3900), "USB in, not charging and 3.9 V reads the curve");
  }
  // ---- a reboot
  {
    BatGauge g; g.restore(72);
    ck(g.sample(3950, BG_DISCHARGE, 1000) == 72, "a saved 72 % is kept when the voltage agrees (3.95 V is 70 %)");
    BatGauge h; h.restore(95);
    ck(h.sample(3750, BG_DISCHARGE, 1000) == 25, "a saved 95 % far from the voltage's 25 % is dropped");
    BatGauge d; d.restore(40);
    ck(d.sample(4195, BG_DONE, 1000) == 100, "a charge that finished while it was off reads 100");
  }
  // ---- the power-off rule is separate and unchanged
  {
    BatMonitor m;
    for (int i = 0; i < 6; i++) m.sample(3250, 10000 + i * 2000);
    ck(m.shutdownNeeded(40000), "the power-off rule still follows the fast voltage, not the shown value");
  }
  if (bad) { printf("FAILURES: %d\n", bad); return 1; }
  printf("ok\n");
  return 0;
}
