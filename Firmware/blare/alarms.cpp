#include "alarms.h"
#include "buzzer.h"
#include "timekeeping.h"

static AlarmState state = ALARM_IDLE;
static uint8_t activeIdx = 0;
static uint32_t ringStartMs = 0, snoozeUntilMs = 0;
static int32_t lastMinuteKey = -1;

static void startRinging() {
  state = ALARM_RINGING;
  ringStartMs = millis();
  buzzerAlarmStart();
}

void alarmsUpdate() {
  uint32_t nowMs = millis();
  if (state == ALARM_RINGING && nowMs - ringStartMs >= RING_TIMEOUT_MS) alarmStop();
  if (state == ALARM_SNOOZED && (int32_t)(nowMs - snoozeUntilMs) >= 0) startRinging();

  tm t;
  if (!timeLocal(t)) return;

  // Check each alarm once per minute.
  int32_t key = (t.tm_year * 366 + t.tm_yday) * 1440 + t.tm_hour * 60 + t.tm_min;
  if (key == lastMinuteKey) return;
  lastMinuteKey = key;

  for (uint8_t i = 0; i < MAX_ALARMS; i++) {
    AlarmCfg &a = settings.alarms[i];
    if (!a.enabled || a.hour != t.tm_hour || a.minute != t.tm_min) continue;
    if (a.days && !(a.days & (1 << t.tm_wday))) continue;

    if (a.days == 0) {  // one-time alarm switches itself off
      a.enabled = false;
      settingsSave();
    }
    if (state != ALARM_RINGING) {
      activeIdx = i;
      startRinging();
    }
    break;
  }
}

AlarmState alarmState() { return state; }
uint8_t alarmActiveIndex() { return activeIdx; }

uint32_t alarmSnoozeLeftMs() {
  if (state != ALARM_SNOOZED) return 0;
  int32_t left = (int32_t)(snoozeUntilMs - millis());
  return left > 0 ? left : 0;
}

void alarmStop() {
  state = ALARM_IDLE;
  buzzerAlarmStop();
}

void alarmSnooze() {
  if (state != ALARM_RINGING) return;
  state = ALARM_SNOOZED;
  snoozeUntilMs = millis() + SNOOZE_MS;
  buzzerAlarmStop();
}

bool alarmNext(const tm &now, uint8_t &idx, uint8_t &wday, uint32_t &minutesAway) {
  int nowMin = now.tm_hour * 60 + now.tm_min;
  uint32_t best = UINT32_MAX;
  for (uint8_t i = 0; i < MAX_ALARMS; i++) {
    const AlarmCfg &a = settings.alarms[i];
    if (!a.enabled) continue;
    for (uint8_t d = 0; d <= 7; d++) {
      uint8_t wd = (now.tm_wday + d) % 7;
      if (a.days && !(a.days & (1 << wd))) continue;
      int32_t away = d * 1440 + a.hour * 60 + a.minute - nowMin;
      if (away <= 0) continue;
      if ((uint32_t)away < best) {
        best = away;
        idx = i;
        wday = wd;
      }
      break;  // first matching day is this alarm's next occurrence
    }
  }
  if (best == UINT32_MAX) return false;
  minutesAway = best;
  return true;
}
