#pragma once
#include "config.h"

enum BtnEventType : uint8_t {
  BTN_SHORT,   // pressed and released before LONG_PRESS_MS
  BTN_LONG,    // Mode / Snooze held for LONG_PRESS_MS (fires while still held)
  BTN_REPEAT,  // Up / Down held: fires at LONG_PRESS_MS, then every REPEAT_MS
};

struct BtnEvent {
  uint8_t button;  // Button enum
  BtnEventType type;
};

void buttonsBegin();
void buttonsUpdate();             // call every loop
bool buttonsNext(BtnEvent &ev);   // pops the next event, false if none
