#include "gfx.h"
#include "config.h"
#include "display.h"

static inline uint16_t blend(uint16_t dst, uint16_t src, uint8_t a) {  // a: 0-255
  if (a == 0) return dst;
  if (a == 255) return src;
  uint32_t d = dst, s = src;
  // Blend the 5/6/5 channels in parallel: spread to 0x07E0F81F layout, mix, pack back.
  d = (d | (d << 16)) & 0x07E0F81F;
  s = (s | (s << 16)) & 0x07E0F81F;
  uint32_t a5 = (a + 4) >> 3;  // 0-32
  uint32_t r = ((s * a5 + d * (32 - a5)) >> 5) & 0x07E0F81F;  // each field has 5 bits of headroom
  return (uint16_t)(r | (r >> 16));
}

void gfxClear(uint16_t color) { canvas.fillScreen(color); }

void gfxFillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color, uint8_t alpha) {
  uint16_t *buf = canvas.getBuffer();
  for (int16_t yy = max<int16_t>(y, 0); yy < min<int16_t>(y + h, SCREEN_H); yy++)
    for (int16_t xx = max<int16_t>(x, 0); xx < min<int16_t>(x + w, SCREEN_W); xx++)
      buf[yy * SCREEN_W + xx] = blend(buf[yy * SCREEN_W + xx], color, alpha);
}

// Glyph for character c drawn at pen position pen16 (1/16 px); picks the nearest sub-pixel copy.
static const AAGlyph *glyphOf(const AAFont &f, uint8_t c, int32_t pen16, int16_t &px) {
  if (c < f.first || c > f.last) return nullptr;
  int32_t q = (pen16 * f.phases + 8) >> 4;  // pen in 1/phases px, rounded
  px = q / f.phases;
  return &f.glyphs[(c - f.first) * f.phases + q % f.phases];
}

TextBox gfxMeasure(const AAFont &f, const char *s) {
  TextBox b = {INT16_MAX, INT16_MIN, 0};
  int32_t pen = 0;  // 1/16 px
  for (; *s; s++) {
    int16_t px;
    const AAGlyph *g = glyphOf(f, (uint8_t)*s, pen, px);
    if (!g) continue;
    if (g->w) {
      b.l = min<int16_t>(b.l, px + g->xo);
      b.r = max<int16_t>(b.r, px + g->xo + g->w);
    }
    pen += g->adv;
  }
  b.adv = (pen + 8) >> 4;
  if (b.l > b.r) b.l = b.r = 0;
  return b;
}

static void blit4(const uint8_t *bmp, uint8_t w, uint8_t h, int16_t x0, int16_t y0, uint16_t color, uint8_t alpha) {
  uint16_t *buf = canvas.getBuffer();
  uint8_t rowBytes = (w + 1) >> 1;
  for (uint8_t y = 0; y < h; y++) {
    int16_t yy = y0 + y;
    if (yy < 0 || yy >= SCREEN_H) continue;
    for (uint8_t x = 0; x < w; x++) {
      int16_t xx = x0 + x;
      if (xx < 0 || xx >= SCREEN_W) continue;
      uint8_t byte = pgm_read_byte(bmp + y * rowBytes + (x >> 1));
      uint8_t v = (x & 1) ? (byte & 0x0F) : (byte >> 4);
      if (!v) continue;
      uint8_t a = (uint16_t)v * 17 * alpha / 255;
      buf[yy * SCREEN_W + xx] = blend(buf[yy * SCREEN_W + xx], color, a);
    }
  }
}

void gfxText(const AAFont &f, int16_t x, int16_t baseline, const char *s, uint16_t color, uint8_t alpha,
             const uint8_t *alphas) {
  int32_t pen = (int32_t)x * 16;
  for (int i = 0; s[i]; i++) {
    int16_t px;
    const AAGlyph *g = glyphOf(f, (uint8_t)s[i], pen, px);
    if (!g) continue;
    uint8_t a = alphas ? (uint16_t)alpha * alphas[i] / 255 : alpha;
    if (g->w && a) blit4(f.bmp + g->offset, g->w, g->h, px + g->xo, baseline + g->yo, color, a);
    pen += g->adv;
  }
}

void gfxIcon(const AAIcon &ic, int16_t x, int16_t y, uint16_t color, uint8_t alpha) {
  blit4(ic.bmp, ic.w, ic.h, x, y, color, alpha);
}
