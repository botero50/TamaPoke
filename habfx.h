#pragma once
// The habitats come alive (1.10.1): small effects drawn over the painted picture every frame, in the
// firmware, so nothing more is read from the card. Only particles move over the still picture:
// wind-blown seeds, birds, bubbles, snow, leaves, petals, fireflies, embers,
// sand, dust and confetti. A handful of pixels
// a frame, nothing in standby, and none of it when the battery saver is at its lowest.
// Ported from Tamanimals. Included by TamaPoke.ino after gfx and gNight; the table of who gets what is in habitats.h.

enum : uint16_t {
  HFX_SWAY = 1 << 0,      // wind: seeds and fluff blown across
  HFX_WAVE = 1 << 1,      // underwater (nothing of its own now: the bubbles do it)
  HFX_BIRDS = 1 << 2,     // two little birds cross the sky now and then
  HFX_BUBBLES = 1 << 3,
  HFX_SNOW = 1 << 4,
  HFX_LEAVES = 1 << 5,
  HFX_FIREFLIES = 1 << 6, // at night
  HFX_EMBERS = 1 << 7,
  HFX_SAND = 1 << 8,
  HFX_DUST = 1 << 9,      // motes of light
  HFX_CONFETTI = 1 << 10,
  HFX_PETALS = 1 << 11,
  HFX_GLINT = 1 << 12,    // the sun glints on the water
};

static inline uint32_t hfxHash(uint32_t a, uint32_t b) {
  uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u + (a << 6) + (a >> 2));
  h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u; h ^= h >> 15;
  return h;
}
// a smooth -1..1 wave from a phase in 1/1024 turns (a small table, no floating point per pixel)
static inline int16_t hfxSin(int32_t ph) {
  static const int16_t Q[17] = { 0, 50, 98, 142, 181, 213, 237, 251, 256, 251, 237, 213, 181, 142, 98, 50, 0 };
  ph &= 1023;
  int16_t s = ph < 512 ? 1 : -1;
  int32_t p = (ph & 511) * 16;   // 0..8176 over the half turn
  int i = p >> 9, f = p & 511;
  return (int16_t)(s * (Q[i] + ((Q[i + 1] - Q[i]) * f >> 9)));   // -256..256
}

// The picture itself: one plain blit. (1.10.1 first shifted rows for wind and water; on the glass the
// pixel art tore along every trunk and wall, so the wind is now drawn as seeds and grass it carries.)
static void hfxPicture(const uint16_t *px, int w, int h, uint16_t fx, uint32_t now) {
  (void)fx; (void)now; (void)h;
  gfx->draw16bitRGBBitmap((466 - w) / 2, 0, (uint16_t *)px, w, h);
}

// A particle's place: each one has its own lane, speed and start, fixed by its number.
struct HfxDot { int x, y; uint32_t r; };
static HfxDot hfxFall(int i, uint32_t now, int speedMin, int speedRange, int y0, int y1, int drift, uint32_t salt) {
  const uint32_t r = hfxHash(i, salt);
  const int span = y1 - y0;
  const int speed = speedMin + (int)(r % speedRange);         // px per 10 s
  const int y = (int)((now / 100 * speed / 100 + (r >> 8)) % span);
  int x = (int)((r >> 4) % 466) + drift * hfxSin((int32_t)(now / 4 + r % 1024)) / 256;
  return { ((x % 466) + 466) % 466, y0 + y, r };
}

static void hfxBirds(uint32_t now) {
  // a pair every 25 s or so, crossing in about 12 s, wings beating
  const uint32_t slot = now / 15000, t = now % 15000;
  if (t > 10000) return;
  const uint32_t r = hfxHash(slot, 77);
  const bool ltr = r & 1;
  const int y0 = 80 + (int)(r % 60);
  for (int b = 0; b < 2; b++) {
    int x = (int)(t * 520 / 10000) - 30 - b * 24;
    if (!ltr) x = 466 - x;
    int y = y0 + b * 9 + hfxSin((int32_t)(now / 3 + b * 300)) * 3 / 256;
    const bool up = ((now / 160) + b) & 1;
    const uint16_t c = gNight ? C565(0x30, 0x30, 0x40) : C565(0x28, 0x24, 0x28);
    for (int k = 0; k < 2; k++) {                 // two pixels thick
      gfx->drawLine(x - 7, y + k + (up ? -4 : 3), x, y + k, c);
      gfx->drawLine(x, y + k, x + 7, y + k + (up ? -4 : 3), c);
    }
  }
}

static void hfxGlint(const uint16_t *px, int w, int h, uint32_t now) {
  // look at a few spots of the picture; where it is bright blue water, the sun catches it for a moment
  const int ox = (466 - w) / 2;
  for (int i = 0; i < 26; i++) {
    const uint32_t slot = now / 700;
    const uint32_t r = hfxHash(i + slot * 31, 91);
    const int x = (int)(r % (uint32_t)w), y = h * 30 / 100 + (int)((r >> 10) % (uint32_t)(h * 50 / 100));
    const uint16_t c = px[(size_t)y * w + x];
    const int R = (c >> 11) << 3, G = ((c >> 5) & 63) << 2, B = (c & 31) << 3;
    if (B < 120 || B < R + 30 || B + 40 < G) continue;      // not water
    const int life = (int)(now % 700);
    if (life > 350) continue;
    const uint16_t hi = gNight ? C565(0xa0, 0xb0, 0xd0) : C565(0xff, 0xff, 0xff);
    gfx->drawFastHLine(ox + x - 2, y, 5, hi);
    if (life < 180) gfx->drawFastVLine(ox + x, y - 2, 5, hi);
  }
}

// Everything that drifts over the picture.
static void hfxParticles(const uint16_t *px, int w, int h, uint16_t fx, uint32_t now) {
  if (fx & HFX_GLINT) hfxGlint(px, w, h, now);
  if (fx & HFX_SWAY) {                          // seeds and fluff on the wind, drifting and bobbing
    for (int i = 0; i < 9; i++) {
      const uint32_t r = hfxHash(i, 23);
      const int x = (int)((now / 100 * (140 + r % 120) / 100 + (r >> 8)) % 520) - 30;
      const int y = 150 + (int)((r >> 5) % 140) + hfxSin((int32_t)(now / 6 + r % 1024)) * 10 / 256;
      const uint16_t c = gNight ? C565(0xb0, 0xb0, 0xa0) : C565(0xff, 0xfa, 0xe8);
      gfx->drawPixel(x, y, c); gfx->drawPixel(x + 1, y, c); gfx->drawPixel(x, y - 1, c);
    }
  }
  if ((fx & HFX_BIRDS) && !gNight) hfxBirds(now);
  if (fx & HFX_BUBBLES) {
    for (int i = 0; i < 18; i++) {
      HfxDot d = hfxFall(i, now, 240, 260, 0, 330, 6, 11);
      const int y = 330 - d.y, s = 2 + (int)(d.r % 3);
      gfx->drawCircle(d.x, y, s, C565(0xd8, 0xf0, 0xff));
      gfx->drawPixel(d.x - 1, y - 1, C565(0xff, 0xff, 0xff));
    }
  }
  if (fx & HFX_SNOW) {
    for (int i = 0; i < 60; i++) {
      HfxDot d = hfxFall(i, now, 160, 200, 0, 330, 16, 12);
      const uint16_t c = C565(0xff, 0xff, 0xff);
      if (d.r & 4) gfx->fillRect(d.x, d.y, 2, 2, c); else gfx->drawPixel(d.x, d.y, c);
    }
  }
  if (fx & (HFX_LEAVES | HFX_PETALS | HFX_CONFETTI)) {
    static const uint16_t LEAF[3] = { C565(0x5a, 0x9a, 0x3a), C565(0xc8, 0x9a, 0x30), C565(0x8a, 0x6a, 0x2a) };
    static const uint16_t PETAL[2] = { C565(0xff, 0xc8, 0xdc), C565(0xff, 0xe4, 0xee) };
    static const uint16_t CONF[5] = { C565(0xff, 0x40, 0x50), C565(0xff, 0xd0, 0x20), C565(0x30, 0xb0, 0xff),
                                       C565(0x40, 0xd0, 0x60), C565(0xc0, 0x60, 0xff) };
    const bool conf = fx & HFX_CONFETTI, pet = fx & HFX_PETALS;
    const int n = conf ? 40 : pet ? 22 : 10;
    for (int i = 0; i < n; i++) {
      HfxDot d = hfxFall(i, now, conf ? 200 : 110, 120, 40, 330, 30, conf ? 13 : 14);
      const uint16_t c = conf ? CONF[d.r % 5] : pet ? PETAL[d.r & 1] : LEAF[d.r % 3];
      const bool flip = ((now / 300) + d.r) & 1;      // it turns as it falls
      if (conf) gfx->fillRect(d.x, d.y, flip ? 3 : 1, flip ? 1 : 3, c);
      else { gfx->fillRect(d.x, d.y, flip ? 3 : 2, flip ? 2 : 3, c); gfx->drawPixel(d.x + 1, d.y + 1, c); }
    }
  }
  if ((fx & HFX_FIREFLIES) && gNight) {
    for (int i = 0; i < 12; i++) {
      const uint32_t r = hfxHash(i, 15);
      const int x = 40 + (int)(r % 386) + hfxSin((int32_t)(now / 7 + r % 1024)) * 14 / 256;
      const int y = 170 + (int)((r >> 9) % 180) + hfxSin((int32_t)(now / 9 + (r >> 3) % 1024)) * 10 / 256;
      if (hfxSin((int32_t)(now / 3 + r % 1024)) < 60) continue;   // they blink
      gfx->fillRect(x, y, 2, 2, C565(0xe8, 0xff, 0x70));
      gfx->drawPixel(x - 1, y, C565(0x70, 0x90, 0x30));
      gfx->drawPixel(x + 2, y, C565(0x70, 0x90, 0x30));
    }
  }
  if (fx & HFX_EMBERS) {
    for (int i = 0; i < 28; i++) {
      HfxDot d = hfxFall(i, now, 220, 260, 40, 330, 12, 16);
      const int y = 370 - d.y;
      gfx->fillRect(d.x, y, 2, 2, (d.r & 1) ? C565(0xff, 0xb0, 0x30) : C565(0xff, 0x60, 0x20));
    }
  }
  if (fx & HFX_SAND) {
    for (int i = 0; i < 22; i++) {
      const uint32_t r = hfxHash(i, 17);
      const int x = (int)((now / 100 * (300 + r % 200) / 100 + (r >> 8)) % 520) - 30;
      const int y = 230 + (int)((r >> 5) % 140) + hfxSin((int32_t)(now / 5 + r % 1024)) * 4 / 256;
      gfx->drawFastHLine(x, y, 2 + (int)(r % 3), C565(0xf0, 0xd8, 0xa0));
    }
  }
  if (fx & HFX_DUST) {
    for (int i = 0; i < 14; i++) {
      const uint32_t r = hfxHash(i, 19);
      const int x = 40 + (int)(r % 386) + hfxSin((int32_t)(now / 11 + r % 1024)) * 20 / 256;
      const int y = 120 + (int)((r >> 9) % 230) + hfxSin((int32_t)(now / 13 + (r >> 3) % 1024)) * 16 / 256;
      if (hfxSin((int32_t)(now / 5 + r % 1024)) < 0) continue;
      gfx->drawPixel(x, y, C565(0xff, 0xf4, 0xc8));
    }
  }
}
