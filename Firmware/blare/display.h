#pragma once
#include "config.h"
#include <Adafruit_GFX.h>

// Everything is drawn into this off-screen canvas, then pushed in one go (no flicker).
extern GFXcanvas16 canvas;

void displayBegin();
void displayPush();
void displaySetBacklight(uint8_t percent);
void displaySleep(bool sleep);
