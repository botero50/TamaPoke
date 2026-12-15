// Every species name fits its cell in the party and in the box, whole (drawCellName).
// uiTextFit alone ran CRABOMINABLE and BLACEPHALON out of their cells.
#include "Arduino.h"
#include "Arduino_GFX_Library.h"
#include "Preferences.h"
#include "pet.h"
#include "party.h"
#include <cstdio>
uint32_t g_seed = 31; FakeSerial Serial; FakeESP ESP; FakeWire Wire;
volatile int g_touchX = 0, g_touchY = 0; volatile bool g_touchDown = false;
void FakeESP::restart() { exit(0); }
int FakeSerial::available() { return 0; }
String FakeSerial::readStringUntil(char) { return String(""); }
void setup(); void render();
bool drawCellName(int x, int y, const char *s, uint16_t color, int maxW);
#define CELL_W 170   // PARTY_CELL_W (TamaPoke.ino)
int main() {
  setup(); render();
  int bad = 0, n = 0;
  for (int d = 1; d <= DEX_COUNT; d++, n++)
    if (!drawCellName(0, 100, DEX_TBL[d].name, 0, CELL_W - 48 - 6)) { printf("FAIL: %s is cut\n", DEX_TBL[d].name); bad++; }
  printf("%d names checked\n", n);
  printf(bad ? "%d FAILED\n" : "ALL PASSED\n", bad);
  return bad ? 1 : 0;
}
