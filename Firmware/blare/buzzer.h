#pragma once
#include "config.h"

void buzzerBegin();
void buzzerUpdate();      // call every loop
void buzzerAlarmStart();  // gradual alarm: gets faster / higher every 30 s
void buzzerAlarmStop();
void buzzerBeep(uint16_t freq, uint16_t ms);  // short feedback beep (ignored while the alarm rings)
