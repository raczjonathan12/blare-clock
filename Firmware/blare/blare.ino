// Blare alarm clock firmware for the Seeed XIAO ESP32-C3.
// Board: "XIAO_ESP32C3" (esp32 by Espressif). Libraries: Adafruit GFX, Adafruit ST7735 and ST7789.
//
// Files:
//   config.h       pins, timings, colours
//   settings.*     alarms + settings saved in flash
//   buttons.*      debounced short / long / repeat presses
//   buzzer.*       gradual alarm sound
//   timekeeping.*  internet time (NTP) + manual time
//   alarms.*       when to ring, snooze, stop
//   display.*      screen + backlight
//   ui.*           screens and what the keys do
//   net.*          Wi-Fi, setup portal, web page at http://blare.local

#include "config.h"
#include "settings.h"
#include "buttons.h"
#include "buzzer.h"
#include "timekeeping.h"
#include "alarms.h"
#include "display.h"
#include "ui.h"
#include "net.h"

void setup() {
  Serial.begin(115200);
  settingsLoad();
  buttonsBegin();
  buzzerBegin();
  displayBegin();
  timeBegin();
  uiBegin();
  netBegin();
  Serial.println("Blare started");
}

void loop() {
  buttonsUpdate();
  BtnEvent ev;
  while (buttonsNext(ev)) uiHandle(ev);

  alarmsUpdate();
  buzzerUpdate();
  netUpdate();
  uiUpdate();
  delay(2);
}
