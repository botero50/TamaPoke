#include "party.h"
#include <stdlib.h>
#include <string.h>
#include "dex.h"
#ifdef ARDUINO_ARCH_ESP32
#include <FFat.h>
#endif

Party party;

#ifdef ARDUINO_ARCH_ESP32
// The file is the bytes followed by their CRC32. A new one is written beside the old and only then takes
// its name, so a power cut leaves at least one whole file.
#define BOX_FILE "/box.bin"
#define BOX_TMP "/box.tmp"
static bool boxMounted() {
  static bool ok = false;
  if (!ok) ok = FFat.begin(true);   // formats the partition the first time
  return ok;
}
static uint32_t boxCrc(const uint8_t *p, size_t n) {
  uint32_t c = 0xFFFFFFFFu;
  for (size_t i = 0; i < n; i++) {
    c ^= p[i];
    for (int b = 0; b < 8; b++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1)));
  }
  return ~c;
}
static size_t boxReadFile(const char *path, uint8_t *out, size_t cap) {
  File f = FFat.open(path, FILE_READ);
  if (!f) return 0;
  size_t size = f.size();
  uint32_t crc = 0;
  bool ok = size > 4 && size - 4 <= cap && f.read(out, size - 4) == size - 4 && f.read((uint8_t *)&crc, 4) == 4;
  f.close();
  return ok && crc == boxCrc(out, size - 4) ? size - 4 : 0;
}
size_t boxStoreRead(uint8_t *out, size_t cap) {
  if (!boxMounted()) return 0;
  size_t n = boxReadFile(BOX_FILE, out, cap);
  return n ? n : boxReadFile(BOX_TMP, out, cap);
}
bool boxStoreWrite(const uint8_t *data, size_t n) {
  if (!boxMounted()) return false;
  File f = FFat.open(BOX_TMP, FILE_WRITE);
  if (!f) return false;
  const uint32_t crc = boxCrc(data, n);
  bool ok = f.write(data, n) == n && f.write((const uint8_t *)&crc, 4) == 4;
  f.close();
  if (!ok) return false;
  FFat.remove(BOX_FILE);
  return FFat.rename(BOX_TMP, BOX_FILE);
}
void boxStoreClear() {
  if (!boxMounted()) return;
  FFat.remove(BOX_FILE);
  FFat.remove(BOX_TMP);
}
#else
// The emulator and the tests keep the same bytes under one key of their pretend NVS.
size_t boxStoreRead(uint8_t *out, size_t cap) {
  Preferences p;
  p.begin("tamapoke", true);
  size_t n = p.isKey("bxall") ? p.getBytesLength("bxall") : 0;
  if (n && n <= cap) p.getBytes("bxall", out, n); else n = 0;
  p.end();
  return n;
}
bool boxStoreWrite(const uint8_t *data, size_t n) {
  Preferences p;
  p.begin("tamapoke", false);
  p.putBytes("bxall", data, n);
  p.end();
  return true;
}
void boxStoreClear() {
  Preferences p;
  p.begin("tamapoke", false);
  p.remove("bxall");
  p.end();
}
#endif

// Same NVS namespace as the pet on purpose: WIPE (Pet::factoryReset) calls
// clear() on it, and a factory reset that left the party behind would be a lie.
void Party::begin() {
  // Start from empty: getBytes() leaves the destination untouched when the key
  // is missing, so without this a reload after a wipe would keep showing the
  // old party out of RAM.
  for (auto &s : slots) s = PartyMon();
  prefs.begin("tamapoke", false);
  // The blob is raw structs, so growing PartyMon (moves[] was appended in v1.9)
  // changes its stride. Reading an older, shorter blob straight into the new
  // array would land slot 1 onward at the wrong offset and quietly invent a
  // party out of misaligned bytes -- and the dex-range check below would not
  // reliably catch it, since a stray byte is often a valid Pokedex number.
  // So migrate by length: copy each old record into the front of the new one
  // and leave moves[] zeroed for the learnset to fill in.
  size_t stored = prefs.getBytesLength("party");
  if (stored == sizeof(slots)) {
    prefs.getBytes("party", slots, sizeof(slots));
  } else if (stored > sizeof(slots) && stored % sizeof(PartyMon) == 0) {
    // A blob from a build with MORE SLOTS at our own stride. Only this case is
    // unambiguous: stored/sizeof(PartyMon) records, each laid out as we lay them
    // out, so the first PARTY_SLOTS of them are ours to keep. Anything else that
    // is merely "too long" could equally be the same slot count at a BIGGER
    // stride, where a prefix read would land slot 1 at the wrong offset and
    // invent a party out of misaligned bytes -- so that is left empty instead.
    //
    // getBytes copies NOTHING when the stored blob exceeds the buffer, so this
    // has to go through a temporary of the stored size.
    uint8_t *tmp = (uint8_t *)malloc(stored);
    if (tmp) {
      if (prefs.getBytes("party", tmp, stored) == stored)
        memcpy(slots, tmp, sizeof(slots));
      free(tmp);
    }
  } else if (stored && stored % PARTY_SLOTS == 0 && stored < sizeof(slots)) {
    size_t oldStride = stored / PARTY_SLOTS;
    uint8_t old[sizeof(slots)];
    prefs.getBytes("party", old, stored);
    for (int i = 0; i < PARTY_SLOTS; i++)
      memcpy(&slots[i], old + i * oldStride, oldStride);
    save();   // rewrite in the current layout so this only happens once
  }
  // a blob written by an older/newer build could hold nonsense; drop anything
  // that is not a real Pokedex number rather than indexing DEX_TBL with it
  for (auto &s : slots) {
    if (s.dex < 1 || s.dex > DEX_COUNT) s.dex = 0;
    s.nick[sizeof(s.nick) - 1] = 0;
  }
  // Health: everyone is at full unless a valid record says otherwise, which is what
  // a save from before it existed gives.
  for (auto &p : hpPct) p = 100;
  if (prefs.getBytesLength("phpp") == sizeof(hpPct)) prefs.getBytes("phpp", hpPct, sizeof(hpPct));
  for (auto &p : hpPct) if (p > 100) p = 100;
  // the raising state of swapped-out companions: absent on an older save = all frozen, as before
  memset(ext, 0, sizeof(ext));
  if (prefs.getBytesLength("pxp") == sizeof(ext)) prefs.getBytes("pxp", ext, sizeof(ext));
  for (int i = 0; i < PARTY_SLOTS; i++) if (slots[i].empty() || ext[i].live > 1) memset(&ext[i], 0, sizeof(PartyExt));
  boxLoad();
}

// Reads the box: the old 18-slot keys in NVS if they are there (an older save, or an older backup just
// restored), which are then moved to the box's own store; otherwise the store itself.
void Party::boxLoad() {
  for (auto &m : box) m = PartyMon();
  memset(boxExt, 0, sizeof(boxExt));
  for (auto &p : boxHpPct) p = 100;
  const bool legacy = prefs.isKey("box");
  if (legacy) {
    const size_t want = BOX_LEGACY_SLOTS * sizeof(PartyMon), got = prefs.getBytesLength("box");
    if (got >= want && got % sizeof(PartyMon) == 0) {
      uint8_t *tmp = (uint8_t *)malloc(got);
      if (tmp) {
        if (prefs.getBytes("box", tmp, got) == got) memcpy(box, tmp, want);
        free(tmp);
      }
    }
    if (prefs.getBytesLength("phbx") == BOX_LEGACY_SLOTS) prefs.getBytes("phbx", boxHpPct, BOX_LEGACY_SLOTS);
    if (prefs.getBytesLength("pxb") == BOX_LEGACY_SLOTS * sizeof(PartyExt)) prefs.getBytes("pxb", boxExt, BOX_LEGACY_SLOTS * sizeof(PartyExt));
  } else {
    uint8_t *buf = (uint8_t *)malloc(BOX_BLOB_MAX);
    if (buf) {
      size_t n = boxStoreRead(buf, BOX_BLOB_MAX);
      if (n >= BOX_HDR && buf[0] == 'B' && buf[1] == 'X' && buf[2] == sizeof(PartyMon) && buf[3] == sizeof(PartyExt)) {
        for (size_t at = BOX_HDR; at + BOX_REC <= n; at += BOX_REC) {
          uint16_t i;
          memcpy(&i, buf + at, 2);
          if (i >= BOX_SLOTS) continue;
          memcpy(&box[i], buf + at + 2, sizeof(PartyMon));
          memcpy(&boxExt[i], buf + at + 2 + sizeof(PartyMon), sizeof(PartyExt));
          boxHpPct[i] = buf[at + 2 + sizeof(PartyMon) + sizeof(PartyExt)];
        }
      }
      free(buf);
    }
  }
  for (int i = 0; i < BOX_SLOTS; i++) {
    if (box[i].dex < 1 || box[i].dex > DEX_COUNT) box[i].dex = 0;
    box[i].nick[sizeof(box[i].nick) - 1] = 0;
    if (boxHpPct[i] > 100) boxHpPct[i] = 100;
    if (box[i].empty() || boxExt[i].live > 1) memset(&boxExt[i], 0, sizeof(PartyExt));
  }
  if (legacy && boxStore()) {   // the old keys go only once the box is safely written
    prefs.remove("box");
    prefs.remove("phbx");
    prefs.remove("pxb");
  }
}

bool Party::anyHurt() const {
  for (int i = 0; i < PARTY_SLOTS; i++) if (!slots[i].empty() && hpPct[i] < 100) return true;
  for (int i = 0; i < BOX_SLOTS; i++) if (!box[i].empty() && boxHpPct[i] < 100) return true;
  return false;
}

void Party::healAll() {
  for (auto &p : hpPct) p = 100;
  for (auto &p : boxHpPct) p = 100;
  save();
  boxSave();
}

void Party::save() {
  prefs.putBytes("party", slots, sizeof(slots));
  prefs.putBytes("phpp", hpPct, sizeof(hpPct));
  prefs.putBytes("pxp", ext, sizeof(ext));
}

bool Party::boxStore() const {
  uint8_t *buf = (uint8_t *)malloc(BOX_BLOB_MAX);
  if (!buf) return false;
  buf[0] = 'B'; buf[1] = 'X'; buf[2] = sizeof(PartyMon); buf[3] = sizeof(PartyExt);
  size_t at = BOX_HDR;
  for (uint16_t i = 0; i < BOX_SLOTS; i++) {
    if (box[i].empty()) continue;
    memcpy(buf + at, &i, 2);
    memcpy(buf + at + 2, &box[i], sizeof(PartyMon));
    memcpy(buf + at + 2 + sizeof(PartyMon), &boxExt[i], sizeof(PartyExt));
    buf[at + 2 + sizeof(PartyMon) + sizeof(PartyExt)] = boxHpPct[i];
    at += BOX_REC;
  }
  const bool ok = boxStoreWrite(buf, at);
  free(buf);
  return ok;
}

void Party::boxSave() { boxStore(); }

uint16_t Party::boxCount() const {
  uint16_t n = 0;
  for (auto &s : box)
    if (!s.empty()) n++;
  return n;
}

int Party::boxFirstFree() const {
  for (int i = 0; i < BOX_SLOTS; i++)
    if (box[i].empty()) return i;
  return -1;
}

bool Party::boxAdd(const PartyMon &m) {
  int i = boxFirstFree();
  if (i < 0) return false;
  box[i] = m;
  boxHpPct[i] = 100;
  memset(&boxExt[i], 0, sizeof(PartyExt));
  boxSave();
  return true;
}

void Party::boxReleaseAt(uint16_t i) {
  if (i >= BOX_SLOTS) return;
  box[i] = PartyMon();
  boxHpPct[i] = 100;
  memset(&boxExt[i], 0, sizeof(PartyExt));
  boxSave();
}

void Party::swapPartyBox(uint8_t partyIdx, uint16_t boxIdx) {
  if (partyIdx >= PARTY_SLOTS || boxIdx >= BOX_SLOTS) return;
  PartyMon t = slots[partyIdx];
  slots[partyIdx] = box[boxIdx];
  box[boxIdx] = t;
  uint8_t h = hpPct[partyIdx];                 // and each one takes its health with it
  hpPct[partyIdx] = boxHpPct[boxIdx];
  boxHpPct[boxIdx] = h;
  PartyExt x = ext[partyIdx];                   // and its raising state
  ext[partyIdx] = boxExt[boxIdx];
  boxExt[boxIdx] = x;
  save();
  boxSave();
}

uint8_t Party::count() const {
  uint8_t n = 0;
  for (auto &s : slots)
    if (!s.empty()) n++;
  return n;
}

int Party::firstFree() const {
  for (int i = 0; i < PARTY_SLOTS; i++)
    if (slots[i].empty()) return i;
  return -1;
}

bool Party::add(const PartyMon &m) {
  int i = firstFree();
  if (i < 0) return false;
  slots[i] = m;
  hpPct[i] = 100;
  memset(&ext[i], 0, sizeof(PartyExt));
  save();
  return true;
}

void Party::replaceAt(uint8_t i, const PartyMon &m) {
  if (i >= PARTY_SLOTS) return;
  slots[i] = m;
  hpPct[i] = 100;
  memset(&ext[i], 0, sizeof(PartyExt));
  save();
}

void Party::releaseAt(uint8_t i) {
  if (i >= PARTY_SLOTS) return;
  slots[i] = PartyMon();
  hpPct[i] = 100;
  memset(&ext[i], 0, sizeof(PartyExt));
  save();
}

// Mirrors calcStat() in pet.cpp: base + level + IV contribution + training.
// Kept in step with it by hand; there is no shared home for it that both the
// live pet and a frozen party member could use without dragging Pet in here.
static uint16_t calcStat(uint8_t base, uint8_t iv, uint16_t lvl, uint8_t tr) {
  return (uint16_t)base + lvl + (uint32_t)iv * lvl / 100 + tr;
}

uint16_t Party::atkOf(const PartyMon &m) const {
  return m.empty() ? 0 : calcStat(DEX_TBL[m.dex].bAtk, m.ivAtk, m.level, m.trAtk);
}
uint16_t Party::defOf(const PartyMon &m) const {
  return m.empty() ? 0 : calcStat(DEX_TBL[m.dex].bDef, m.ivDef, m.level, m.trDef);
}
uint16_t Party::speOf(const PartyMon &m) const {
  return m.empty() ? 0 : calcStat(DEX_TBL[m.dex].bSpe, m.ivSpe, m.level, m.trSpe);
}
uint16_t Party::vitOf(const PartyMon &m) const {
  return m.empty() ? 0 : calcStat(DEX_TBL[m.dex].bHp, m.ivHp, m.level, 10);
}
// Special reuses the physical IV and training, same rule as Pet::spaStat().
uint16_t Party::spaOf(const PartyMon &m) const {
  return m.empty() ? 0 : calcStat(DEX_TBL[m.dex].bSpA, m.ivAtk, m.level, m.trAtk);
}
uint16_t Party::spdOf(const PartyMon &m) const {
  return m.empty() ? 0 : calcStat(DEX_TBL[m.dex].bSpD, m.ivDef, m.level, m.trDef);
}
