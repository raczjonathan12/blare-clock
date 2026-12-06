// Screens and button handling.
//
// Keys: SW1 Mode, SW2 Up, SW3 Down, SW4 Snooze/OK
//   Mode (short)            next screen: Clock > Alarms > Set time > Settings > Wi-Fi
//   Up / Down               pick alarm / setting; while editing, change the value (hold to repeat)
//   Snooze (short)          start editing / save. On the Wi-Fi screen: start Wi-Fi setup
//   Mode while editing      next field
//   Mode or Snooze (long)   screen standby on/off (alarms still ring). Any key wakes it.
//   While ringing           Snooze short = stop, Snooze long = snooze 5 min
//   While snoozed           Snooze short on the clock screen = cancel the snooze

#include "ui.h"
#include "alarms.h"
#include "buzzer.h"
#include "display.h"
#include "net.h"
#include "settings.h"
#include "timekeeping.h"
#include "timezones.h"
#include <Fonts/FreeSansBold24pt7b.h>
#include <Fonts/FreeSansBold12pt7b.h>
#include <Fonts/FreeSansBold9pt7b.h>

static const GFXfont *const FONT_BIG = &FreeSansBold24pt7b;
static const GFXfont *const FONT_MID = &FreeSansBold12pt7b;
static const GFXfont *const FONT_SMALL = &FreeSansBold9pt7b;

static const char *const WDAY[7] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
static const char *const WDAY1[7] = {"S", "M", "T", "W", "T", "F", "S"};
static const char *const MONTHS[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                       "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};

enum Screen : uint8_t { SCR_CLOCK, SCR_ALARMS, SCR_SETTIME, SCR_SETTINGS, SCR_WIFI, SCR_COUNT };

enum SettingRow : uint8_t { ROW_FORMAT, ROW_DIM_FROM, ROW_DIM_UNTIL, ROW_DAY_BRIGHT, ROW_NIGHT_BRIGHT, ROW_COUNT };
static const char *const ROW_LABELS[ROW_COUNT] = {"Time format", "Dim from", "Dim until", "Day brightness",
                                                  "Night brightness"};

static Screen screen = SCR_CLOCK;
static bool editing = false;
static uint8_t field = 0;
static uint8_t alarmSel = 0;
static uint8_t rowSel = 0;
static bool standby = false;
static bool dirty = true;
static uint32_t lastInput = 0;
static uint32_t lastDraw = 0;
static int lastBacklight = -1;

// Values being edited (only written back when you press OK).
static AlarmCfg editAlarm;
static tm editTime;
static int editValue;

// ---------------------------------------------------------------- helpers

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

// Width of a string using the font's advance widths (what the cursor actually moves).
static int16_t textWidth(const GFXfont *f, const char *s) {
  int16_t w = 0;
  for (; *s; s++) {
    uint8_t c = *s;
    if (c < f->first || c > f->last) continue;
    w += f->glyph[c - f->first].xAdvance;
  }
  return w;
}

static void drawText(const GFXfont *f, int16_t x, int16_t baseline, uint16_t col, const char *s) {
  canvas.setFont(f);
  canvas.setTextColor(col);
  canvas.setCursor(x, baseline);
  canvas.print(s);
}

static void drawTextRight(const GFXfont *f, int16_t right, int16_t baseline, uint16_t col, const char *s) {
  drawText(f, right - textWidth(f, s), baseline, col, s);
}

// Prints one piece of an editable line at the current cursor; the selected field is white and underlined.
static void seg(const char *s, bool selected, uint16_t col) {
  int16_t x0 = canvas.getCursorX();
  int16_t y = canvas.getCursorY();
  canvas.setTextColor(selected ? COL_WHITE : col);
  canvas.print(s);
  if (selected) canvas.fillRect(x0, y + 4, canvas.getCursorX() - x0, 3, COL_YELLOW);
}

static void hourText(char *buf, size_t n, int h) {
  if (settings.use24h) snprintf(buf, n, "%02d", h);
  else snprintf(buf, n, "%d", h % 12 == 0 ? 12 : h % 12);
}

static const char *amPm(int h) { return settings.use24h ? "" : (h < 12 ? "AM" : "PM"); }

static void timeText(char *buf, size_t n, int h, int m) {
  char hb[4];
  hourText(hb, sizeof(hb), h);
  snprintf(buf, n, "%s:%02d", hb, m);
}

static void drawBell(int16_t x, int16_t y, uint16_t col) {  // ~11 x 13 px
  canvas.fillCircle(x + 5, y + 5, 4, col);
  canvas.fillRect(x + 1, y + 5, 9, 4, col);
  canvas.fillRect(x, y + 8, 11, 2, col);
  canvas.fillCircle(x + 5, y + 11, 1, col);
}

static void drawHeader(const char *title, const char *right) {
  drawText(FONT_SMALL, 6, 15, COL_RED, title);
  if (right) drawTextRight(FONT_SMALL, SCREEN_W - 6, 15, COL_YELLOW, right);
}

// ---------------------------------------------------------------- flame animation (while ringing)

static const int FIRE_CELL = 4;
static const int FIRE_W = SCREEN_W / FIRE_CELL;  // 71
static const int FIRE_H = SCREEN_H / FIRE_CELL;  // 19
static const int FIRE_MAX = 36;
static uint8_t heat[FIRE_H][FIRE_W];
static uint16_t firePalette[FIRE_MAX + 1];

static void buildFirePalette() {
  // black > dark red > flame red > orange > yellow > pale yellow
  struct Stop { uint8_t at, r, g, b; };
  static const Stop STOPS[] = {{0, 0, 0, 0},         {8, 90, 0, 0},       {16, 0xE0, 0x1B, 0x1B},
                               {24, 0xF7, 0x89, 0x1F}, {31, 0xFF, 0xD2, 0x3F}, {36, 0xFF, 0xF4, 0xC8}};
  for (int i = 0; i <= FIRE_MAX; i++) {
    int s = 0;
    while (s < 4 && i > STOPS[s + 1].at) s++;
    const Stop &a = STOPS[s], &b = STOPS[s + 1];
    float t = (float)(i - a.at) / (b.at - a.at);
    firePalette[i] = rgb565(a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t);
  }
}

static void fireStep() {
  for (int x = 0; x < FIRE_W; x++) heat[FIRE_H - 1][x] = FIRE_MAX - random(0, 6);
  for (int y = 1; y < FIRE_H; y++) {
    for (int x = 0; x < FIRE_W; x++) {
      int v = heat[y][x] - random(0, 4);
      int dx = constrain(x + (int)random(-1, 2), 0, FIRE_W - 1);
      heat[y - 1][dx] = v > 0 ? v : 0;
    }
  }
}

static void drawRinging() {
  fireStep();
  for (int y = 0; y < FIRE_H; y++)
    for (int x = 0; x < FIRE_W; x++)
      canvas.fillRect(x * FIRE_CELL, y * FIRE_CELL, FIRE_CELL, FIRE_CELL, firePalette[heat[y][x]]);

  tm t;
  char buf[12] = "ALARM";
  if (timeLocal(t)) timeText(buf, sizeof(buf), t.tm_hour, t.tm_min);
  int16_t x = (SCREEN_W - textWidth(FONT_BIG, buf)) / 2;
  drawText(FONT_BIG, x + 2, 54, COL_BLACK, buf);  // shadow
  drawText(FONT_BIG, x, 52, COL_WHITE, buf);
}

// ---------------------------------------------------------------- screens

static void drawClock() {
  tm t;
  bool valid = timeLocal(t);

  char buf[12];
  if (valid) timeText(buf, sizeof(buf), t.tm_hour, t.tm_min);
  else strcpy(buf, "--:--");
  const char *ap = valid ? amPm(t.tm_hour) : "";
  int16_t wTime = textWidth(FONT_BIG, buf);
  int16_t wAp = *ap ? textWidth(FONT_SMALL, ap) + 6 : 0;
  int16_t x = (SCREEN_W - wTime - wAp) / 2;
  drawText(FONT_BIG, x, 44, COL_ORANGE, buf);
  if (*ap) drawText(FONT_SMALL, x + wTime + 6, 44, COL_YELLOW, ap);

  // Bottom line: setup hint / date on the left, snooze or next alarm on the right.
  if (netPortalActive()) {
    drawText(FONT_SMALL, 6, 70, COL_YELLOW, "Wi-Fi setup: join Blare-Setup");
    return;
  }
  if (!valid) {
    drawText(FONT_SMALL, 6, 70, COL_DIM, netHasCreds() ? "Getting time..." : "Set time or Wi-Fi (Mode)");
    return;
  }

  char date[20];
  snprintf(date, sizeof(date), "%s %d %s", WDAY[t.tm_wday], t.tm_mday, MONTHS[t.tm_mon]);
  drawText(FONT_SMALL, 6, 70, COL_YELLOW, date);

  char right[20];
  if (alarmState() == ALARM_SNOOZED) {
    uint32_t s = alarmSnoozeLeftMs() / 1000;
    snprintf(right, sizeof(right), "Zz %lu:%02lu", (unsigned long)(s / 60), (unsigned long)(s % 60));
    drawTextRight(FONT_SMALL, SCREEN_W - 6, 70, COL_RED, right);
    return;
  }
  uint8_t idx, wday;
  uint32_t away;
  if (alarmNext(t, idx, wday, away)) {
    const AlarmCfg &a = settings.alarms[idx];
    char tb[12];
    timeText(tb, sizeof(tb), a.hour, a.minute);
    if (away < 24 * 60) snprintf(right, sizeof(right), "%s%s", tb, amPm(a.hour));
    else snprintf(right, sizeof(right), "%s %s%s", WDAY[wday], tb, amPm(a.hour));
    int16_t w = textWidth(FONT_SMALL, right);
    drawText(FONT_SMALL, SCREEN_W - 6 - w, 70, COL_ORANGE, right);
    drawBell(SCREEN_W - 6 - w - 16, 57, COL_ORANGE);
  }
}

static void drawAlarms() {
  const AlarmCfg &a = editing ? editAlarm : settings.alarms[alarmSel];
  char title[16];
  snprintf(title, sizeof(title), "ALARM %d/%d", alarmSel + 1, MAX_ALARMS);
  drawText(FONT_SMALL, 6, 15, COL_RED, title);

  // field 0: on/off
  canvas.setFont(FONT_SMALL);
  const char *onOff = a.enabled ? "ON" : "OFF";
  canvas.setCursor(SCREEN_W - 6 - textWidth(FONT_SMALL, onOff), 15);
  seg(onOff, editing && field == 0, a.enabled ? COL_YELLOW : COL_DIM);

  // fields 1-2: hour, minute
  char hb[4], mb[4];
  hourText(hb, sizeof(hb), a.hour);
  snprintf(mb, sizeof(mb), "%02d", a.minute);
  uint16_t timeCol = a.enabled ? COL_ORANGE : COL_DIM;
  canvas.setFont(FONT_BIG);
  canvas.setCursor(8, 64);
  seg(hb, editing && field == 1, timeCol);
  seg(":", false, timeCol);
  seg(mb, editing && field == 2, timeCol);
  if (!settings.use24h) {
    canvas.setFont(FONT_SMALL);
    canvas.setCursor(canvas.getCursorX() + 4, 34);  // AM/PM raised so it clears the days/date
    seg(amPm(a.hour), false, timeCol);
  }

  // fields 3-9: Mon..Sun
  canvas.setFont(FONT_MID);
  int16_t x = 150;
  for (uint8_t k = 0; k < 7; k++) {
    uint8_t wd = (k + 1) % 7;
    bool on = a.days & (1 << wd);
    canvas.setCursor(x, 56);
    seg(WDAY1[wd], editing && field == 3 + k, on ? COL_YELLOW : COL_DIM);
    x += 19;
  }
  if (a.days == 0) drawText(FONT_SMALL, 150, 74, COL_DIM, "once");
}

static void drawSetTime() {
  drawHeader("SET TIME", timeSyncedFromNet() ? "internet time" : "manual");
  if (!editing && !timeLocal(editTime)) {
    drawText(FONT_MID, 8, 52, COL_DIM, "Not set - OK to set");
    return;
  }
  const tm &t = editTime;
  char hb[4], mb[4], db[4], yb[12];
  hourText(hb, sizeof(hb), t.tm_hour);
  snprintf(mb, sizeof(mb), "%02d", t.tm_min);
  snprintf(db, sizeof(db), "%d", t.tm_mday);
  snprintf(yb, sizeof(yb), "%d", t.tm_year + 1900);

  canvas.setFont(FONT_BIG);
  canvas.setCursor(8, 64);
  seg(hb, editing && field == 0, COL_ORANGE);
  seg(":", false, COL_ORANGE);
  seg(mb, editing && field == 1, COL_ORANGE);
  if (!settings.use24h) {
    canvas.setFont(FONT_SMALL);
    canvas.setCursor(canvas.getCursorX() + 4, 34);  // AM/PM raised so it clears the days/date
    seg(amPm(t.tm_hour), false, COL_ORANGE);
  }

  canvas.setFont(FONT_MID);
  canvas.setCursor(150, 56);
  seg(db, editing && field == 2, COL_YELLOW);
  seg(" ", false, COL_YELLOW);
  seg(MONTHS[t.tm_mon], editing && field == 3, COL_YELLOW);
  seg(" ", false, COL_YELLOW);
  seg(yb, editing && field == 4, COL_YELLOW);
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

static void drawSettings() {
  char title[16];
  snprintf(title, sizeof(title), "SETTINGS %d/%d", rowSel + 1, ROW_COUNT);
  drawHeader(title, nullptr);
  drawText(FONT_MID, 8, 50, COL_YELLOW, ROW_LABELS[rowSel]);

  int v = editing ? editValue : settingValue(rowSel);
  char buf[12];
  switch (rowSel) {
    case ROW_FORMAT: snprintf(buf, sizeof(buf), "%dh", v); break;
    case ROW_DIM_FROM:
    case ROW_DIM_UNTIL: timeText(buf, sizeof(buf), v, 0); strcat(buf, amPm(v)); break;
    default:
      if (v == 0) strcpy(buf, "Off");
      else snprintf(buf, sizeof(buf), "%d%%", v);
  }
  canvas.setFont(FONT_MID);
  canvas.setCursor(SCREEN_W - 8 - textWidth(FONT_MID, buf), 50);
  seg(buf, editing, COL_ORANGE);
  if (!editing) drawText(FONT_SMALL, 8, 72, COL_DIM, "Up/Down: pick   OK: change");
}

static void drawWifi() {
  drawHeader("WI-FI", nullptr);
  char line[48];
  if (netPortalActive()) {
    drawText(FONT_SMALL, 8, 38, COL_YELLOW, "Join Wi-Fi \"Blare-Setup\"");
    drawText(FONT_SMALL, 8, 58, COL_ORANGE, "on your phone to set it up");
    return;
  }
  if (netConnected()) {
    snprintf(line, sizeof(line), "On %s", netSsid().c_str());
    drawText(FONT_SMALL, 8, 36, COL_YELLOW, line);
    snprintf(line, sizeof(line), "blare.local  %s", netIp().c_str());
    drawText(FONT_SMALL, 8, 54, COL_ORANGE, line);
  } else if (netHasCreds()) {
    snprintf(line, sizeof(line), "Connecting to %s...", netSsid().c_str());
    drawText(FONT_SMALL, 8, 45, COL_YELLOW, line);
  } else {
    drawText(FONT_SMALL, 8, 45, COL_YELLOW, "No Wi-Fi set up");
  }
  drawText(FONT_SMALL, 8, 72, COL_DIM, "OK: Wi-Fi setup");
}

// ---------------------------------------------------------------- editing

static uint8_t fieldCount() {
  switch (screen) {
    case SCR_ALARMS: return 10;  // on/off, hour, minute, 7 days
    case SCR_SETTIME: return 5;  // hour, minute, day, month, year
    default: return 1;
  }
}

static void beginEdit() {
  field = 0;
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
      if (field == 0) editAlarm.enabled = !editAlarm.enabled;
      else if (field == 1) editAlarm.hour = wrapInt(editAlarm.hour + dir, 0, 23);
      else if (field == 2) editAlarm.minute = wrapInt(editAlarm.minute + dir, 0, 59);
      else editAlarm.days ^= 1 << ((field - 3 + 1) % 7);  // fields 3..9 = Mon..Sun
      break;
    case SCR_SETTIME: {
      tm &t = editTime;
      if (field == 0) t.tm_hour = wrapInt(t.tm_hour + dir, 0, 23);
      else if (field == 1) t.tm_min = wrapInt(t.tm_min + dir, 0, 59);
      else if (field == 2) t.tm_mday = wrapInt(t.tm_mday + dir, 1, daysInMonth(t.tm_mon, t.tm_year + 1900));
      else if (field == 3) t.tm_mon = wrapInt(t.tm_mon + dir, 0, 11);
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

// ---------------------------------------------------------------- public

void uiBegin() {
  buildFirePalette();
  lastInput = millis();
}

void uiHandle(const BtnEvent &e) {
  lastInput = millis();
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

  bool isLong = e.type == BTN_LONG;
  bool step = e.type == BTN_SHORT || e.type == BTN_REPEAT;
  bool up = e.button == BTN_UP && step;
  bool down = e.button == BTN_DOWN && step;
  bool mode = e.button == BTN_MODE && e.type == BTN_SHORT;
  bool ok = e.button == BTN_SNOOZE && e.type == BTN_SHORT;

  if (editing) {
    if (mode) field = (field + 1) % fieldCount();
    else if (up) adjust(+1);
    else if (down) adjust(-1);
    else if (ok) commitEdit();
    return;
  }

  if (isLong && (e.button == BTN_MODE || e.button == BTN_SNOOZE)) {
    standby = true;
    screen = SCR_CLOCK;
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
      if (up) alarmSel = (alarmSel + 1) % MAX_ALARMS;
      if (down) alarmSel = (alarmSel + MAX_ALARMS - 1) % MAX_ALARMS;
      if (ok) beginEdit();
      break;
    case SCR_SETTINGS:
      if (up) rowSel = (rowSel + 1) % ROW_COUNT;
      if (down) rowSel = (rowSel + ROW_COUNT - 1) % ROW_COUNT;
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

  // Backlight: off in standby, full while ringing, dimmed at night (but readable right after a key press).
  int pct;
  tm t;
  if (standby) pct = 0;
  else if (as == ALARM_RINGING) pct = 100;
  else {
    pct = (timeLocal(t) && isNight(t.tm_hour)) ? settings.nightBrightness : settings.dayBrightness;
    if (now - lastInput < 10000 && pct < 30) pct = 30;
  }
  if (pct != lastBacklight) {
    displaySetBacklight(pct);
    lastBacklight = pct;
  }
  displaySleep(standby);
  if (standby) return;

  uint32_t interval = as == ALARM_RINGING ? 40 : 200;
  if (!dirty && now - lastDraw < interval) return;
  dirty = false;
  lastDraw = now;

  canvas.fillScreen(COL_BLACK);
  if (as == ALARM_RINGING) drawRinging();
  else {
    switch (screen) {
      case SCR_CLOCK: drawClock(); break;
      case SCR_ALARMS: drawAlarms(); break;
      case SCR_SETTIME: drawSetTime(); break;
      case SCR_SETTINGS: drawSettings(); break;
      case SCR_WIFI: drawWifi(); break;
      default: break;
    }
  }
  displayPush();
}
