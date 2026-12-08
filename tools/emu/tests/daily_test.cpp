#include "Arduino.h"
#include "Preferences.h"
#include "pet.h"
#include "party.h"
#include "save.h"
#include <cstdio>
#include <set>
#include <string>
uint32_t g_seed=7; FakeSerial Serial; FakeESP ESP; FakeWire Wire;
volatile int g_touchX=0,g_touchY=0; volatile bool g_touchDown=false; bool wasPressed=false;
uint32_t millis(){return 0;} void FakeESP::restart(){exit(0);}
int FakeSerial::available(){return 0;} String FakeSerial::readStringUntil(char){return String("");}
void sfxPlay(uint8_t){}
static int bad=0;
static void ck(bool ok,const char*w){printf("%s  %s\n",ok?"PASS":"FAIL",w); if(!ok)bad++;}

static const uint32_t DAY0 = 20795UL * 86400;
static uint32_t at(int day, int h, int m = 0) { return DAY0 + day * 86400UL + h * 3600UL + m * 60UL; }

int main() {
  Pet pet; pet.begin();
  pet.dbgHatchAs(1, false);                       // BULBASAUR: two evolutions
  pet.setClock(at(0, 10));
  pet.setGameMode(1);
  ck(!pet.dailyStep() && pet.speciesId == 1, "turning it on keeps today's companion");
  ck(!pet.canFarewellNow() && !pet.canRunawayNow(), "no farewell button and no running away");
  pet.setClock(at(0, 13, 59)); pet.dailyStep();
  ck(!pet.canEvolveNow(), "not before 14:00");
  pet.setClock(at(0, 14)); pet.dailyStep(); pet.fullness = 0;
  ck(pet.canEvolveNow(), "at 14:00 it can, however it was looked after");
  ck(pet.level() >= 19, "and it has levelled up with the day");
  pet.evolve();
  ck(pet.speciesId == 2 && !pet.canEvolveNow(), "once");
  pet.setClock(at(0, 20)); pet.dailyStep();
  ck(pet.canEvolveNow(), "again at 20:00");
  pet.evolve();
  ck(pet.speciesId == 3, "to its last form");
  pet.setClock(at(1, 7, 59));
  ck(!pet.dailyStep() && pet.speciesId == 3, "it stays the night");
  pet.setClock(at(1, 8));
  ck(pet.dailyStep(), "at 8:00 the next one comes");
  ck(pet.endedKind == CER_FAREWELL && pet.endedToBox && pet.endedMon.dex == 3 && pet.endedMon.level >= 72,
     "and this one is on its way to the box");
  ck(!pet.isEgg() && pet.level() < 5 && pet.dailyEvos == 0, "the new one has already hatched");
  ck(!pet.dailyStep(), "nothing more until the box has taken it");
  pet.endedKind = CER_NONE; pet.endedToBox = false;

  pet.dbgHatchAs(4, false);                       // nothing tapped, and the ball off for five days
  pet.setClock(at(6, 15));
  ck(pet.dailyStep() && pet.endedMon.dex == 6, "evolutions not tapped happen before it leaves");
  pet.endedKind = CER_NONE;
  ck(!pet.dailyStep(), "missed days bring only one");
  ck(pet.canEvolveNow() || DEX_TBL[pet.speciesId].evolvesTo == 0, "and it can evolve right away that afternoon");

  const int16_t now6 = pet.speciesId;
  pet.setClock(at(2, 12));
  ck(!pet.dailyStep() && pet.speciesId == now6, "a clock set back changes nothing");

  pet.renameTrainer("DAY");
  Pet p2; p2.begin();
  ck(p2.daily() && p2.dailyDay == pet.dailyDay && p2.lvlBonus == pet.lvlBonus, "the mode and the day are saved");

  pet.setGameMode(0);
  const uint16_t lv = pet.level();
  pet.setClock(at(20, 9));
  ck(!pet.dailyStep() && pet.level() == lv, "classic mode does none of it and keeps the level");

  printf("%s\n", bad ? "FAILURES" : "all good");
  return bad ? 1 : 0;
}
