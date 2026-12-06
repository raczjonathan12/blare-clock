// Screens and keys. Layout follows the approved Figma design ("Blare screens v2 (minimal)").
//
// Every screen: one big centred value, two quiet labels in the bottom corners (10 px from the edges).
// The bottom row turns into a key guide while editing, and for 3 s after any key press.
// Everything that is centred or edge-aligned is aligned on its ink, so both side gaps are equal.
//
// Keys: SW1 Mode, SW2 Up, SW3 Down, SW4 Snooze (left to right from the front)
//   Mode                 next screen: Clock > Alarms > Set time > Settings > Wi-Fi
//   Up / Down            pick an alarm / a setting
//   Snooze               edit (alarm, time, setting), start Wi-Fi setup, end a snooze on the clock
//   Mode or Snooze held  screen off (standby); any key turns it back on. Alarms still ring.
//   Ringing              tap Snooze to stop, hold it to snooze 5 min
// Editing is step by step: Mode = Cancel (first step) / Back, Snooze = Next, Save on the last step.
//   Alarm:    on/off > hours > minutes > days (Mode = Select, Up = Left, Down = Right, Snooze = Save)
//   Set time: hours > minutes > day > month > year
//   Setting:  one step

#include "ui.h"
#include "alarms.h"
#include "buzzer.h"
#include "display.h"
#include "fonts.h"
#include "gfx.h"
#include "net.h"
#include "settings.h"
#include "timekeeping.h"

// ---------------------------------------------------------------- layout (pixels, from Figma)

static const int16_t W = SCREEN_W, M = 10;  // side margin
static const int16_t TIME_BASE = 47;        // Digital Numbers 40: ink from y 15 to 55
static const int16_t LABEL_BASE = 70;       // Inter 8 labels / key guide (row top 62)
static const int16_t ROW_TOP = 62, ROW_H = 10;
static const int16_t AMPM_BASE = 50;        // "PM", "%", "h" next to the big digits
static const int16_t WORD_BASE = 39;        // "On" / "Off"
static const int16_t NAME_BASE = 37;        // Wi-Fi name, date while setting it
static const int16_t GAP_ROW = 3;           // icon <> text
static const int16_t DAY_GAP = 14, DAY_BASE = 34, DAY_LINE_Y = 40;

static const uint8_t A_FULL = 255, A_LABEL = 107, A_DIM = 51, A_BRIGHT = 191;  // 100 / 42 / 20 / 75 %
static const uint32_t GUIDE_MS = 3000, FADE_MS = 150;

static const char *const WDAY[7] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
static const char *const MONTHS[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                       "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
static const char *const DAY_LETTER = "MTWTFSS";  // Monday first

enum Screen : uint8_t { SCR_CLOCK, SCR_ALARMS, SCR_SETTIME, SCR_SETTINGS, SCR_WIFI, SCR_COUNT };
enum SettingRow : uint8_t { ROW_FORMAT, ROW_DIM_FROM, ROW_DIM_UNTIL, ROW_DAY_BRIGHT, ROW_NIGHT_BRIGHT, ROW_COUNT };
static const char *const ROW_LABELS[ROW_COUNT] = {"Time format", "Dim from", "Dim until", "Day brightness",
                                                  "Night brightness"};

static Screen screen = SCR_CLOCK;
static bool editing = false;
static uint8_t step = 0;       // editing step
static uint8_t dayCursor = 0;  // 0 = Monday
static uint8_t alarmSel = 0, rowSel = 0;
static bool standby = false;
static bool dirty = true;
static uint32_t lastInput = 0, lastDraw = 0, guideFrom = 0, guideUntil = 0;
static int lastBacklight = -1;

static AlarmCfg editAlarm;
static tm editTime;
static int editValue;

static uint16_t fg, bg;  // colours for this frame

// ---------------------------------------------------------------- small helpers

static int wrapInt(int v, int lo, int hi) {
  int range = hi - lo + 1;
  return lo + ((v - lo) % range + range) % range;
}

static int daysInMonth(int month0, int year) {
  static const uint8_t DAYS[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
  return (month0 == 1 && leap) ? 29 : DAYS[month0];
}

static bool isNight(int hour) {
  uint8_t s = settings.dimStart, e = settings.dimEnd;
  if (s == e) return false;
  return s < e ? (hour >= s && hour < e) : (hour >= s || hour < e);
}

static void timeText(char *buf, size_t n, int h, int m) {
  if (settings.use24h) snprintf(buf, n, "%02d:%02d", h, m);
  else snprintf(buf, n, "%d:%02d", h % 12 == 0 ? 12 : h % 12, m);
}
static const char *amPm(int h) { return settings.use24h ? nullptr : (h < 12 ? "AM" : "PM"); }

static void daysText(char *buf, size_t n, uint8_t days) {
  if (days == 0) { strlcpy(buf, "Once", n); return; }
  if (days == 0x7F) { strlcpy(buf, "Every day", n); return; }
  if (days == 0b0111110) { strlcpy(buf, "Weekdays", n); return; }
  if (days == 0b1000001) { strlcpy(buf, "Weekends", n); return; }
  buf[0] = 0;
  for (uint8_t k = 0; k < 7; k++) {
    uint8_t wd = (k + 1) % 7;
    if (!(days & (1 << wd))) continue;
    if (buf[0]) strlcat(buf, " ", n);
    strlcat(buf, WDAY[wd], n);
  }
}

// Per-character alphas that light up one part of "hh:mm" (part 0 = hours, 1 = minutes).
static void timeAlphas(const char *buf, int part, uint8_t *al) {
  size_t n = strlen(buf);
  for (size_t i = 0; i < n; i++) {
    bool lit = part == 0 ? i < n - 3 : i >= n - 2;
    al[i] = lit ? A_FULL : A_DIM;
  }
}

// ---------------------------------------------------------------- text placement (ink based)

// Draws `s` so its ink is centred on the screen.
static void textCentered(const AAFont &f, int16_t base, const char *s, uint8_t a = A_FULL,
                         const uint8_t *alphas = nullptr) {
  TextBox b = gfxMeasure(f, s);
  int16_t x = (W - (b.r - b.l)) / 2 - b.l;
  gfxText(f, x, base, s, fg, a, alphas);
}

// Big value with a small suffix ("PM", "%", "h") after it; the pair is centred as one group.
static void valueWithSuffix(const char *val, const char *suffix, const uint8_t *alphas, uint8_t a = A_FULL,
                            const AAFont &sf = FONT_LABEL, int16_t gap = 3) {
  if (!suffix) {
    textCentered(FONT_TIME, TIME_BASE, val, a, alphas);
    return;
  }
  TextBox b = gfxMeasure(FONT_TIME, val);
  TextBox s = gfxMeasure(sf, suffix);
  int16_t sx = b.adv + gap;  // suffix pen x relative to the value
  int16_t inkL = b.l, inkR = sx + s.r;
  int16_t x = (W - (inkR - inkL)) / 2 - inkL;
  gfxText(FONT_TIME, x, TIME_BASE, val, fg, a, alphas);
  gfxText(sf, x + sx, AMPM_BASE, suffix, fg, a);
}

// A row is up to two items (icon or label text), laid out like Figma auto layout: boxes + 3 px gap.
struct Item {
  const AAIcon *icon;
  const char *text;
};
struct Row {
  Item items[2];
  uint8_t n;
};
static Row row1(const char *t) { return {{{nullptr, t}, {nullptr, nullptr}}, 1}; }
static Row row2(const AAIcon *i, const char *t) { return {{{i, nullptr}, {nullptr, t}}, 2}; }
static Row row2r(const char *t, const AAIcon *i) { return {{{nullptr, t}, {i, nullptr}}, 2}; }
static const Row EMPTY = {{{nullptr, nullptr}, {nullptr, nullptr}}, 0};

static int16_t itemWidth(const Item &it) { return it.icon ? it.icon->w : gfxMeasure(FONT_LABEL, it.text).adv; }

static int16_t rowWidth(const Row &r) {
  int16_t w = 0;
  for (uint8_t i = 0; i < r.n; i++) w += itemWidth(r.items[i]) + (i ? GAP_ROW : 0);
  return w;
}

// Ink extent of a row drawn at x = 0.
static void rowInk(const Row &r, int16_t &l, int16_t &rr) {
  int16_t x = 0;
  l = INT16_MAX;
  rr = INT16_MIN;
  for (uint8_t i = 0; i < r.n; i++) {
    const Item &it = r.items[i];
    if (it.icon) {
      l = min(l, x);
      rr = max<int16_t>(rr, x + it.icon->w);
      x += it.icon->w;
    } else {
      TextBox b = gfxMeasure(FONT_LABEL, it.text);
      l = min<int16_t>(l, x + b.l);
      rr = max<int16_t>(rr, x + b.r);
      x += b.adv;
    }
    x += GAP_ROW;
  }
  if (r.n == 0) l = rr = 0;
}

static void drawRow(const Row &r, int16_t x, uint8_t a) {
  for (uint8_t i = 0; i < r.n; i++) {
    const Item &it = r.items[i];
    if (it.icon) {
      gfxIcon(*it.icon, x, ROW_TOP + (ROW_H - it.icon->h) / 2, fg, a);
      x += it.icon->w;
    } else {
      gfxText(FONT_LABEL, x, LABEL_BASE, it.text, fg, a);
      x += gfxMeasure(FONT_LABEL, it.text).adv;
    }
    x += GAP_ROW;
  }
}

static void rowLeft(const Row &r, uint8_t a) {  // ink starts exactly M from the left edge
  int16_t l, rr;
  rowInk(r, l, rr);
  drawRow(r, M - l, a);
}

static void rowRight(const Row &r, uint8_t a) {  // ink ends exactly M from the right edge
  int16_t l, rr;
  rowInk(r, l, rr);
  drawRow(r, W - M - rr, a);
}

// Key guide: four slots over Mode, Up, Down, Snooze. The first label's ink starts exactly M from the
// left edge, the last label's ink ends exactly M from the right edge, and the boxes in between are
// spread with equal gaps (like Figma's space-between).
static void guide(const Row slots[4], uint8_t a) {
  int first = -1, last = -1;
  for (int i = 0; i < 4; i++)
    if (slots[i].n) {
      if (first < 0) first = i;
      last = i;
    }
  if (first < 0) return;
  int16_t w[4], total = 0;
  for (int i = 0; i < 4; i++) total += (w[i] = rowWidth(slots[i]));
  int16_t l1, r1, l2, r2;
  rowInk(slots[first], l1, r1);
  rowInk(slots[last], l2, r2);
  int16_t start = M - l1;                     // box x of the first slot
  int16_t end = W - M - r2 + w[last];         // box end of the last slot
  int16_t inner = 0;
  for (int i = first; i <= last; i++) inner += w[i];
  float gap = last > first ? (float)(end - start - inner) / (last - first) : 0;
  float pos = start;
  for (int i = first; i <= last; i++) {
    if (slots[i].n) drawRow(slots[i], i == last ? W - M - r2 : (int16_t)lroundf(pos), a);
    pos += w[i] + gap;
  }
}

// 0-255: how much of the key guide is showing (fades in and out over FADE_MS).
static uint8_t guideLevel(uint32_t now) {
  if (editing) return 255;
  if (now < guideUntil) {
    uint32_t t = now - guideFrom;
    return t >= FADE_MS ? 255 : t * 255 / FADE_MS;
  }
  uint32_t t = now - guideUntil;
  return t >= FADE_MS ? 0 : 255 - t * 255 / FADE_MS;
}

// Bottom row: status labels cross-fade with the key guide.
static void bottom(uint32_t now, const char *left, const char *right, const Row slots[4],
                   uint8_t aRight = A_LABEL, const Row *leftRow = nullptr, const Row *rightRow = nullptr) {
  uint8_t g = guideLevel(now);
  uint8_t s = 255 - g;
  if (s) {
    if (leftRow) rowLeft(*leftRow, (uint16_t)A_LABEL * s / 255);
    else if (left) rowLeft(row1(left), (uint16_t)A_LABEL * s / 255);
    if (rightRow) rowRight(*rightRow, (uint16_t)aRight * s / 255);
    else if (right) rowRight(row1(right), (uint16_t)aRight * s / 255);
  }
  if (g && slots) guide(slots, (uint16_t)A_LABEL * g / 255);
}

static const Row G_UP = row2(&ICON_UP, "Up");
static const Row G_DOWN = row2(&ICON_DOWN, "Down");
static const uint8_t ALL_DIM[8] = {A_DIM, A_DIM, A_DIM, A_DIM, A_DIM, A_DIM, A_DIM, A_DIM};

// ---------------------------------------------------------------- screens

static void drawSetupHint() {
  textCentered(FONT_SMALL, 25, "Join the Wi-Fi network", A_LABEL);
  textCentered(FONT_NAME, 45, SETUP_AP_NAME);
}

static void drawClock(uint32_t now) {
  tm t;
  bool valid = timeLocal(t);

  if (!valid && netPortalActive()) {  // first start
    drawSetupHint();
    return;
  }

  char buf[12];
  if (valid) {
    timeText(buf, sizeof(buf), t.tm_hour, t.tm_min);
    valueWithSuffix(buf, amPm(t.tm_hour), nullptr);
  } else {
    textCentered(FONT_TIME, TIME_BASE, "--:--", A_FULL, ALL_DIM);
  }

  bool snoozed = alarmState() == ALARM_SNOOZED;
  Row slots[4] = {row1("Menu"), EMPTY, EMPTY, row1(snoozed ? "End snooze" : "Hold \x7f Screen off")};

  if (!valid) {
    bottom(now, netHasCreds() ? "Getting the time" : "Set the time in the menu", nullptr, slots);
    return;
  }
  char date[20];
  snprintf(date, sizeof(date), "%s %d %s", WDAY[t.tm_wday], t.tm_mday, MONTHS[t.tm_mon]);

  if (snoozed) {
    uint32_t s = alarmSnoozeLeftMs() / 1000;
    char right[20];
    snprintf(right, sizeof(right), "Snooze %lu:%02lu", (unsigned long)(s / 60), (unsigned long)(s % 60));
    bottom(now, date, right, slots, A_BRIGHT);
    return;
  }
  uint8_t idx, wday;
  uint32_t away;
  char next[24];
  if (alarmNext(t, idx, wday, away)) {
    const AlarmCfg &a = settings.alarms[idx];
    char tb[12];
    timeText(tb, sizeof(tb), a.hour, a.minute);
    const char *ap = amPm(a.hour);
    if (away < 24 * 60) snprintf(next, sizeof(next), "%s%s%s", tb, ap ? " " : "", ap ? ap : "");
    else snprintf(next, sizeof(next), "%s %s%s%s", WDAY[wday], tb, ap ? " " : "", ap ? ap : "");
    Row r = row2(&ICON_BELL, next);
    bottom(now, date, nullptr, slots, A_LABEL, nullptr, &r);
  } else {
    bottom(now, date, nullptr, slots);
  }
}

static void drawRinging(uint32_t now) {
  // Slow pulse, 2 s per cycle: 100% > 35% > 100%.
  float ph = (now % 2000) / 2000.0f;
  uint8_t a = 89 + (uint8_t)(166 * (0.5f + 0.5f * cosf(ph * 2 * PI)));
  tm t;
  char buf[12] = "--:--";
  const char *ap = nullptr;
  if (timeLocal(t)) {
    timeText(buf, sizeof(buf), t.tm_hour, t.tm_min);
    ap = amPm(t.tm_hour);
  }
  valueWithSuffix(buf, ap, nullptr, a);
  char left[12];
  snprintf(left, sizeof(left), "Alarm %d", alarmActiveIndex() + 1);
  rowLeft(row1(left), A_LABEL);
  rowRight(row1("Tap stop \x7f Hold snooze"), A_BRIGHT);
}

static void drawAlarmTime(const AlarmCfg &a, const uint8_t *alphas, uint8_t alpha) {
  char buf[12];
  timeText(buf, sizeof(buf), a.hour, a.minute);
  valueWithSuffix(buf, amPm(a.hour), alphas, alpha);
}

static void drawDays(const AlarmCfg &a) {
  // Seven columns (letter centred, at least 8 px wide for the cursor line), 14 px apart.
  int16_t cw[7], adv[7], total = 0;
  TextBox bx[7];
  for (int k = 0; k < 7; k++) {
    char s[2] = {DAY_LETTER[k], 0};
    bx[k] = gfxMeasure(FONT_UNIT, s);
    adv[k] = bx[k].adv;
    cw[k] = max<int16_t>(adv[k], 8);
    total += cw[k] + (k ? DAY_GAP : 0);
  }
  int16_t inkL = (cw[0] - adv[0]) / 2 + bx[0].l;
  int16_t inkR = total - cw[6] + (cw[6] - adv[6]) / 2 + bx[6].r;
  int16_t x = (W - (inkR - inkL)) / 2 - inkL;
  for (int k = 0; k < 7; k++) {
    char s[2] = {DAY_LETTER[k], 0};
    bool on = a.days & (1 << ((k + 1) % 7));
    gfxText(FONT_UNIT, x + (cw[k] - adv[k]) / 2, DAY_BASE, s, fg, on ? A_FULL : A_DIM);
    if (k == dayCursor) gfxFillRect(x + (cw[k] - 8) / 2, DAY_LINE_Y, 8, 1, fg);
    x += cw[k] + DAY_GAP;
  }
}

static void drawAlarms(uint32_t now) {
  if (editing) {
    const AlarmCfg &a = editAlarm;
    Row slots[4] = {row1(step == 0 ? "Cancel" : "Back"), G_UP, G_DOWN,
                    (step == 0 && !a.enabled) ? row2(&ICON_CHECK, "Save") : row1("Next")};
    if (step == 0) {
      textCentered(FONT_WORD, WORD_BASE, a.enabled ? "On" : "Off");
    } else if (step <= 2) {
      char buf[12];
      uint8_t al[8];
      timeText(buf, sizeof(buf), a.hour, a.minute);
      timeAlphas(buf, step - 1, al);
      drawAlarmTime(a, al, A_FULL);
    } else {
      drawDays(a);
      slots[0] = row1("Select");
      slots[1] = row2(&ICON_LEFT, "Left");
      slots[2] = row2r("Right", &ICON_RIGHT);
      slots[3] = row2(&ICON_CHECK, "Save");
    }
    guide(slots, A_LABEL);
    return;
  }
  const AlarmCfg &a = settings.alarms[alarmSel];
  drawAlarmTime(a, nullptr, a.enabled ? A_FULL : A_DIM);
  char left[40], d[28];
  daysText(d, sizeof(d), a.days);
  snprintf(left, sizeof(left), "Alarm %d \x7f %s", alarmSel + 1, d);
  Row slots[4] = {row1("Menu"), G_UP, G_DOWN, row1("Edit")};
  bottom(now, left, a.enabled ? "On" : "Off", slots);
}

static void drawSetTime(uint32_t now) {
  if (editing) {
    const tm &t = editTime;
    Row slots[4] = {row1(step == 0 ? "Cancel" : "Back"), G_UP, G_DOWN,
                    step == 4 ? row2(&ICON_CHECK, "Save") : row1("Next")};
    if (step <= 1) {
      char buf[12];
      uint8_t al[8];
      timeText(buf, sizeof(buf), t.tm_hour, t.tm_min);
      timeAlphas(buf, step, al);
      valueWithSuffix(buf, amPm(t.tm_hour), al);
    } else {
      char buf[24];
      int dl = snprintf(buf, sizeof(buf), "%d", t.tm_mday);
      int ml = snprintf(buf + dl, sizeof(buf) - dl, " %s", MONTHS[t.tm_mon]);
      snprintf(buf + dl + ml, sizeof(buf) - dl - ml, " %d", t.tm_year + 1900);
      uint8_t al[24];
      size_t n = strlen(buf);
      for (size_t i = 0; i < n; i++) {
        uint8_t part = i < (size_t)dl ? 2 : (i < (size_t)(dl + ml) ? 3 : 4);
        al[i] = part == step ? A_FULL : A_DIM;
      }
      textCentered(FONT_NAME, NAME_BASE, buf, A_FULL, al);
    }
    guide(slots, A_LABEL);
    return;
  }
  tm t;
  bool valid = timeLocal(t);
  char buf[12];
  if (valid) {
    timeText(buf, sizeof(buf), t.tm_hour, t.tm_min);
    valueWithSuffix(buf, amPm(t.tm_hour), nullptr);
  } else {
    textCentered(FONT_TIME, TIME_BASE, "--:--", A_FULL, ALL_DIM);
  }
  Row slots[4] = {row1("Menu"), EMPTY, EMPTY, row1("Edit")};
  bottom(now, "Set time", !valid ? "Not set" : (timeSyncedFromNet() ? "Synced" : "Set by hand"), slots);
}

static int settingValue(uint8_t row) {
  switch (row) {
    case ROW_FORMAT: return settings.use24h ? 24 : 12;
    case ROW_DIM_FROM: return settings.dimStart;
    case ROW_DIM_UNTIL: return settings.dimEnd;
    case ROW_DAY_BRIGHT: return settings.dayBrightness;
    default: return settings.nightBrightness;
  }
}

static void drawSettingValue(uint8_t row, int v) {
  char buf[12];
  switch (row) {
    case ROW_FORMAT:
      snprintf(buf, sizeof(buf), "%d", v);
      valueWithSuffix(buf, "h", nullptr, A_FULL, FONT_UNIT, 2);
      break;
    case ROW_DIM_FROM:
    case ROW_DIM_UNTIL:
      timeText(buf, sizeof(buf), v, 0);
      valueWithSuffix(buf, amPm(v), nullptr);
      break;
    default:
      if (v == 0) textCentered(FONT_WORD, WORD_BASE, "Off");
      else {
        snprintf(buf, sizeof(buf), "%d", v);
        valueWithSuffix(buf, "%", nullptr, A_FULL, FONT_UNIT, 2);
      }
  }
}

static void drawSettings(uint32_t now) {
  drawSettingValue(rowSel, editing ? editValue : settingValue(rowSel));
  if (editing) {
    Row slots[4] = {row1("Cancel"), G_UP, G_DOWN, row2(&ICON_CHECK, "Save")};
    guide(slots, A_LABEL);
    return;
  }
  char right[8];
  snprintf(right, sizeof(right), "%d / %d", rowSel + 1, ROW_COUNT);
  Row slots[4] = {row1("Menu"), G_UP, G_DOWN, row1("Edit")};
  bottom(now, ROW_LABELS[rowSel], right, slots);
}

// Copies `s`, shortened with "..." so it fits in `maxW` pixels.
static void fitText(const AAFont &f, const String &s, char *out, size_t n, int16_t maxW) {
  strlcpy(out, s.c_str(), n);
  size_t len = strlen(out);
  if (gfxMeasure(f, out).adv <= maxW) return;
  while (len > 4) {
    len--;
    out[len - 3] = out[len - 2] = out[len - 1] = '.';
    out[len] = 0;
    if (gfxMeasure(f, out).adv <= maxW) return;
  }
}

static void drawWifi(uint32_t now) {
  Row slots[4] = {row1("Menu"), EMPTY, EMPTY, row1("Setup")};
  if (netPortalActive()) {
    drawSetupHint();
    slots[3] = EMPTY;
    bottom(now, nullptr, nullptr, slots);
    return;
  }
  char name[40];
  Row wifiRow = row2(&ICON_WIFI, "Wi-Fi");
  if (netConnected()) {
    fitText(FONT_NAME, netSsid(), name, sizeof(name), W - 2 * M);
    textCentered(FONT_NAME, NAME_BASE, name);
    bottom(now, nullptr, "blare.local", slots, A_LABEL, &wifiRow);
  } else if (netHasCreds()) {
    fitText(FONT_NAME, netSsid(), name, sizeof(name), W - 2 * M);
    textCentered(FONT_NAME, NAME_BASE, name, A_DIM);
    bottom(now, nullptr, "Connecting", slots, A_LABEL, &wifiRow);
  } else {
    textCentered(FONT_NAME, NAME_BASE, "No Wi-Fi", A_DIM);
    bottom(now, nullptr, nullptr, slots, A_LABEL, &wifiRow);
  }
}

// ---------------------------------------------------------------- editing

static uint8_t lastStep() {
  switch (screen) {
    case SCR_ALARMS: return 3;
    case SCR_SETTIME: return 4;
    default: return 0;
  }
}

static void beginEdit() {
  step = 0;
  dayCursor = 0;
  switch (screen) {
    case SCR_ALARMS: editAlarm = settings.alarms[alarmSel]; break;
    case SCR_SETTIME:
      if (!timeLocal(editTime)) {  // nothing set yet: start from 1 Jan 2026, 12:00
        memset(&editTime, 0, sizeof(editTime));
        editTime.tm_year = 126;
        editTime.tm_mday = 1;
        editTime.tm_hour = 12;
      }
      break;
    case SCR_SETTINGS: editValue = settingValue(rowSel); break;
    default: return;
  }
  editing = true;
}

static void adjust(int dir) {
  switch (screen) {
    case SCR_ALARMS:
      if (step == 0) editAlarm.enabled = !editAlarm.enabled;
      else if (step == 1) editAlarm.hour = wrapInt(editAlarm.hour + dir, 0, 23);
      else if (step == 2) editAlarm.minute = wrapInt(editAlarm.minute + dir, 0, 59);
      else dayCursor = wrapInt(dayCursor - dir, 0, 6);  // Up = left, Down = right
      break;
    case SCR_SETTIME: {
      tm &t = editTime;
      if (step == 0) t.tm_hour = wrapInt(t.tm_hour + dir, 0, 23);
      else if (step == 1) t.tm_min = wrapInt(t.tm_min + dir, 0, 59);
      else if (step == 2) t.tm_mday = wrapInt(t.tm_mday + dir, 1, daysInMonth(t.tm_mon, t.tm_year + 1900));
      else if (step == 3) t.tm_mon = wrapInt(t.tm_mon + dir, 0, 11);
      else t.tm_year = wrapInt(t.tm_year + dir, 125, 199);  // 2025-2099
      int maxDay = daysInMonth(t.tm_mon, t.tm_year + 1900);
      if (t.tm_mday > maxDay) t.tm_mday = maxDay;
      break;
    }
    case SCR_SETTINGS:
      if (rowSel == ROW_FORMAT) editValue = editValue == 24 ? 12 : 24;
      else if (rowSel == ROW_DIM_FROM || rowSel == ROW_DIM_UNTIL) editValue = wrapInt(editValue + dir, 0, 23);
      else if (rowSel == ROW_DAY_BRIGHT) editValue = constrain(editValue + dir * 10, 10, 100);
      else editValue = constrain(editValue + dir * 10, 0, 100);
      break;
    default: break;
  }
}

static void commitEdit() {
  switch (screen) {
    case SCR_ALARMS:
      settings.alarms[alarmSel] = editAlarm;
      settingsSave();
      break;
    case SCR_SETTIME: timeSetManual(editTime); break;
    case SCR_SETTINGS:
      switch (rowSel) {
        case ROW_FORMAT: settings.use24h = editValue == 24; break;
        case ROW_DIM_FROM: settings.dimStart = editValue; break;
        case ROW_DIM_UNTIL: settings.dimEnd = editValue; break;
        case ROW_DAY_BRIGHT: settings.dayBrightness = editValue; break;
        default: settings.nightBrightness = editValue; break;
      }
      settingsSave();
      break;
    default: break;
  }
  editing = false;
  buzzerBeep(2600, 40);
}

static void handleEditKey(bool mode, bool up, bool down, bool ok) {
  bool dayStep = screen == SCR_ALARMS && step == 3;
  if (mode) {
    if (dayStep) editAlarm.days ^= 1 << ((dayCursor + 1) % 7);  // Select
    else if (step == 0) editing = false;                       // Cancel
    else step--;                                               // Back
  } else if (up) {
    adjust(+1);
  } else if (down) {
    adjust(-1);
  } else if (ok) {
    bool alarmOff = screen == SCR_ALARMS && step == 0 && !editAlarm.enabled;
    if (step >= lastStep() || alarmOff) commitEdit();  // Save
    else step++;                                       // Next
  }
}

// ---------------------------------------------------------------- public

void uiBegin() { lastInput = millis(); }

void uiHandle(const BtnEvent &e) {
  uint32_t now = millis();
  lastInput = now;
  dirty = true;

  if (alarmState() == ALARM_RINGING) {  // only the Snooze key does anything while ringing
    if (e.button == BTN_SNOOZE && e.type == BTN_SHORT) alarmStop();
    else if (e.button == BTN_SNOOZE && e.type == BTN_LONG) alarmSnooze();
    return;
  }

  if (standby) {  // any key wakes the screen
    standby = false;
    return;
  }

  // Show (or keep showing) the key guide.
  if (now >= guideUntil) guideFrom = now;
  guideUntil = now + GUIDE_MS;

  bool isLong = e.type == BTN_LONG;
  bool stepKey = e.type == BTN_SHORT || e.type == BTN_REPEAT;
  bool up = e.button == BTN_UP && stepKey;
  bool down = e.button == BTN_DOWN && stepKey;
  bool mode = e.button == BTN_MODE && e.type == BTN_SHORT;
  bool ok = e.button == BTN_SNOOZE && e.type == BTN_SHORT;

  if (editing) {
    handleEditKey(mode, up, down, ok);
    return;
  }

  if (isLong && (e.button == BTN_MODE || e.button == BTN_SNOOZE)) {
    standby = true;
    screen = SCR_CLOCK;
    guideUntil = 0;
    return;
  }

  if (mode) {
    screen = (Screen)((screen + 1) % SCR_COUNT);
    return;
  }

  switch (screen) {
    case SCR_CLOCK:
      if (ok && alarmState() == ALARM_SNOOZED) alarmStop();
      break;
    case SCR_ALARMS:
      if (up) alarmSel = (alarmSel + MAX_ALARMS - 1) % MAX_ALARMS;
      if (down) alarmSel = (alarmSel + 1) % MAX_ALARMS;
      if (ok) beginEdit();
      break;
    case SCR_SETTINGS:
      if (up) rowSel = (rowSel + ROW_COUNT - 1) % ROW_COUNT;
      if (down) rowSel = (rowSel + 1) % ROW_COUNT;
      if (ok) beginEdit();
      break;
    case SCR_SETTIME:
      if (ok) beginEdit();
      break;
    case SCR_WIFI:
      if (ok) netStartPortal();
      break;
    default: break;
  }
}

void uiUpdate() {
  uint32_t now = millis();
  AlarmState as = alarmState();

  if (as == ALARM_RINGING && (standby || editing || screen != SCR_CLOCK)) {
    standby = false;
    editing = false;
    screen = SCR_CLOCK;
  }
  if (screen != SCR_CLOCK && now - lastInput > UI_TIMEOUT_MS) {  // idle: drop edits, back to the clock
    editing = false;
    screen = SCR_CLOCK;
    dirty = true;
  }

  tm t;
  bool night = timeLocal(t) && isNight(t.tm_hour);

  // Backlight: off in standby, full while ringing, dimmed at night (but readable right after a key press).
  int pct;
  if (standby) pct = 0;
  else if (as == ALARM_RINGING) pct = 100;
  else {
    pct = night ? settings.nightBrightness : settings.dayBrightness;
    if (now - lastInput < 10000 && pct < 30) pct = 30;
  }
  if (pct != lastBacklight) {
    displaySetBacklight(pct);
    lastBacklight = pct;
  }
  displaySleep(standby);
  if (standby) return;

  // Redraw ~30 times a second while something moves (pulse, guide fade), otherwise 5 times a second.
  bool fading = !editing && ((now - guideFrom) < FADE_MS || (now >= guideUntil && now - guideUntil < FADE_MS));
  uint32_t interval = (as == ALARM_RINGING || fading) ? 33 : 200;
  if (!dirty && now - lastDraw < interval) return;
  dirty = false;
  lastDraw = now;

  fg = rgb565(settings.textColor);
  bg = night ? COL_BLACK : rgb565(settings.bgColor);  // the background always turns black at night
  gfxClear(bg);
  if (as == ALARM_RINGING) drawRinging(now);
  else {
    switch (screen) {
      case SCR_CLOCK: drawClock(now); break;
      case SCR_ALARMS: drawAlarms(now); break;
      case SCR_SETTIME: drawSetTime(now); break;
      case SCR_SETTINGS: drawSettings(now); break;
      case SCR_WIFI: drawWifi(now); break;
      default: break;
    }
  }
  displayPush();
}
