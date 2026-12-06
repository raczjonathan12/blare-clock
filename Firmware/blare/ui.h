#pragma once
#include "buttons.h"

void uiBegin();
void uiHandle(const BtnEvent &ev);  // button events
void uiUpdate();                    // call every loop: draws the screen, backlight, timeouts
