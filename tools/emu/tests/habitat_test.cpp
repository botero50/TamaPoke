// The Default background (every species has a place), the region switches and
// the room check of IMPORT.
#include "Arduino.h"
#include "Preferences.h"
#include "pet.h"
#include "save.h"
#include "habitats.h"
#include <cstdio>
#include <vector>
uint32_t g_seed = 11; FakeSerial Serial; FakeESP ESP; FakeWire Wire;
volatile int g_touchX = 0, g_touchY = 0; volatile bool g_touchDown = false;
int FakeSerial::available() { return 0; }
String FakeSerial::readStringUntil(char) { return String(""); }
void FakeESP::restart() { exit(0); }
uint32_t millis() { return 0; }
void sfxPlay(uint8_t) {}

static int bad = 0;
static void ck(bool ok, const char *w) { printf("%s  %s\n", ok ? "PASS" : "FAIL", w); if (!ok) bad++; }

int main() {
  // ---------- habitats ----------
  ck((int)sizeof(HABITAT_OF) == DEX_COUNT + 1, "the table has one entry for every species");
  bool range = true;
  for (int d = 1; d <= DEX_COUNT; d++)
    if (HABITAT_OF[d] < HABITAT_FIRST || HABITAT_OF[d] >= HABITAT_FIRST + HABITAT_COUNT) range = false;
  ck(range, "and every species lives in one of the painted places");
  ck(HABITAT_OF[129] != HABITAT_OF[4] && HABITAT_OF[16] != HABITAT_OF[129],
     "a fish, a fire lizard and a bird do not share their place");
  ck(SCENERY_DEFAULT >= SCENERY_COUNT, "the Default background is not one of the stored sceneries");

  // ---------- region switches ----------
  Pet p;
  p.begin();
  ck(p.sceneryPick == -1, "a new game starts on the Default background");
  gRegionArt = 0xFFFF; gRegionOff = 0;
  ck(regionAvailable(0) && regionAvailable(1) && regionAvailable(REGION_ALL), "every region is in play");
  setRegionOn(1, false);
  ck(!regionAvailable(1) && regionAvailable(0) && regionHasPack(1), "a switched off region is out, its pack still there");
  gRegionOff = 0;
  Pet q;
  q.begin();
  ck(gRegionOff == (1u << 1), "the switch is remembered");
  for (uint8_t r = 0; r < REGION_COUNT; r++) setRegionOn(r, false);
  ck(regionAvailable(0) && regionAvailable(1), "switching every region off is ignored: something must hatch");
  for (uint8_t r = 0; r < REGION_COUNT; r++) setRegionOn(r, true);
  ck(gRegionOff == 0, "and they can all come back on");

  // ---------- IMPORT checks for room ----------
  std::vector<uint8_t> blob(SAVE_MAX_BYTES);
  const size_t n = saveExport(blob.data(), blob.size());
  ck(n > 0 && saveImportEntries(blob.data(), n) > 8, "a backup knows how much room it needs");
  bool full = false;
  ck(!saveImport(blob.data(), n, &full, 3) && full, "with no room it refuses and says so");
  full = true;
  ck(saveImport(blob.data(), n, &full, 4000) && !full, "with room it restores");

  printf(bad ? "FAILURES\n" : "ALL OK\n");
  return bad ? 1 : 0;
}
