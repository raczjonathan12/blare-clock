#pragma once
#include "settings.h"
#include <time.h>

enum AlarmState : uint8_t { ALARM_IDLE, ALARM_RINGING, ALARM_SNOOZED };

void alarmsUpdate();  // call every loop: triggers alarms, snooze, ring timeout
AlarmState alarmState();
uint8_t alarmActiveIndex();
uint32_t alarmSnoozeLeftMs();
void alarmStop();
void alarmSnooze();

// Next alarm after `now`. Returns false if no alarm is enabled.
bool alarmNext(const tm &now, uint8_t &idx, uint8_t &wday, uint32_t &minutesAway);
