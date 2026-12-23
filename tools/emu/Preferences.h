// In-memory NVS, persisted to a file so the pet survives between runs.
#pragma once
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <vector>

typedef std::map<std::string, std::vector<uint8_t>> NvsStore;
// Heap-allocated and never freed on purpose: the sketch's globals (the Pet and
// its Preferences) are destroyed AFTER a function-local static built later, and
// ~Preferences() touches both of these -- a use-after-destroy at exit that
// segfaulted every test linking the sketch.
inline NvsStore &nvs() { static NvsStore *s = new NvsStore; return *s; }
void nvsLoad(const char *path);
void nvsSave(const char *path);

class Preferences {
public:
  NvsStore &kv = nvs();
  // MATCHES THE HARDWARE: a copied Preferences shares the nvs_handle_t, and
  // ~Preferences() calls nvs_close() on it. So copying an OPEN Pet (`Pet tmp =
  // pet;`) and letting the copy go out of scope kills the live pet's handle --
  // every save after that silently fails. end() used to be a no-op here, which
  // is why no test could see it. A closed handle reads defaults and drops writes.
  int h = 0;
  bool started = false;
  static std::set<int> &closedSet() { static std::set<int> *s = new std::set<int>; return *s; }
  static int &nextHandle() { static int n = 0; return n; }
  bool dead() const { return h && closedSet().count(h); }
  // A power cut: with a budget set, once it runs out every later write is lost,
  // the way everything after the moment of unplugging is. -1 is no limit.
  static long &writeBudget() { static long n = -1; return n; }
  static bool spend() {
    long &n = writeBudget();
    if (n < 0) return true;
    if (n == 0) return false;
    n--;
    return true;
  }
  Preferences() = default;
  Preferences(const Preferences &) = default;      // shares h, like the real one
  Preferences &operator=(const Preferences &) = default;
  ~Preferences() { end(); }
  bool begin(const char *, bool = false) {
    h = ++nextHandle(); started = true; return true;
  }
  void end() { if (started) { closedSet().insert(h); started = false; } }
  void clear() { kv.clear(); }
  bool isKey(const char *k) { return kv.count(k) != 0; }
  bool remove(const char *k) { if (dead() || !spend()) return false; return kv.erase(k) != 0; }

  // Like Arduino's, the puts return the bytes written: 0 when the write was lost.
  template <typename T> size_t putT(const char *k, T v) {
    if (dead() || !spend()) return 0;
    std::vector<uint8_t> b(sizeof(T));
    memcpy(b.data(), &v, sizeof(T));
    kv[k] = b;
    return sizeof(T);
  }
  template <typename T> T getT(const char *k, T d) {
    if (dead()) return d;
    auto it = kv.find(k);
    if (it == kv.end() || it->second.size() != sizeof(T)) return d;
    T v; memcpy(&v, it->second.data(), sizeof(T)); return v;
  }
  size_t putUChar(const char *k, uint8_t v) { return putT(k, v); }
  uint8_t getUChar(const char *k, uint8_t d = 0) { return getT(k, d); }
  size_t putChar(const char *k, int8_t v) { return putT(k, v); }
  int8_t getChar(const char *k, int8_t d = 0) { return getT(k, d); }
  size_t putBool(const char *k, bool v) { return putT(k, v); }
  bool getBool(const char *k, bool d = false) { return getT(k, d); }
  size_t putUInt(const char *k, uint32_t v) { return putT(k, v); }
  uint32_t getUInt(const char *k, uint32_t d = 0) { return getT(k, d); }
  size_t putShort(const char *k, int16_t v) { return putT(k, v); }
  int16_t getShort(const char *k, int16_t d = 0) { return getT(k, d); }
  size_t putUShort(const char *k, uint16_t v) { return putT(k, v); }
  uint16_t getUShort(const char *k, uint16_t d = 0) { return getT(k, d); }
  size_t putBytes(const char *k, const void *p, size_t n) {
    if (dead() || !spend()) return 0;
    const uint8_t *b = (const uint8_t *)p;
    kv[k] = std::vector<uint8_t>(b, b + n);
    return n;
  }
  // Size of a stored blob, 0 if absent. The firmware uses it to tell an
  // old, shorter record layout from the current one (see Party::begin).
  size_t getBytesLength(const char *k) {
    auto it = kv.find(k);
    return it == kv.end() ? 0 : it->second.size();
  }
  // MATCHES THE HARDWARE, which is not the obvious behaviour. Arduino's
  // Preferences::getBytes reads the stored length first and, if it is LARGER
  // than the caller's buffer, logs and returns 0 WITHOUT COPYING ANYTHING:
  //
  //     if (len > maxLen) { log_e("not enough space in buffer"); return 0; }
  //
  // This stub used to truncate instead -- copying the first n bytes -- which is
  // the friendlier behaviour and made a whole class of save loss invisible here.
  // Flashing a build with a SMALLER DEX_COUNT over a newer save leaves dexReg,
  // the badge arrays and eggByRegion at their zero initialiser on a real board,
  // while every test on this stub happily read a sane prefix and passed.
  size_t getBytes(const char *k, void *p, size_t n) {
    auto it = kv.find(k);
    if (it == kv.end()) return 0;
    if (it->second.size() > n) return 0;      // hardware copies nothing here
    memcpy(p, it->second.data(), it->second.size());
    return it->second.size();
  }
  size_t putString(const char *k, const char *v) {
    if (dead() || !spend()) return 0;
    kv[k] = std::vector<uint8_t>(v, v + strlen(v) + 1);
    return strlen(v);
  }
  size_t getString(const char *k, char *out, size_t n) {
    auto it = kv.find(k);
    if (it == kv.end()) { if (n) out[0] = 0; return 0; }
    size_t c = it->second.size() < n ? it->second.size() : n - 1;
    memcpy(out, it->second.data(), c);
    out[c ? c - 1 : 0] = 0;
    return c;
  }
};
