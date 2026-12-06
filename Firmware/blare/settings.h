#pragma once
#include "config.h"

struct AlarmCfg {
  bool enabled;
  uint8_t hour;    // 0-23
  uint8_t minute;  // 0-59
  uint8_t days;    // bit n = weekday n (0 = Sunday ... 6 = Saturday). 0 = one-time alarm
};

struct Settings {
  uint32_t magic;
  bool use24h;
  uint8_t tzIndex;          // index into TIMEZONES[]
  uint8_t dimStart;         // hour the night dimming starts
  uint8_t dimEnd;           // hour it ends (same as start = no dimming)
  uint8_t dayBrightness;    // percent
  uint8_t nightBrightness;  // percent, 0 = backlight off at night
  uint32_t textColor;       // 0xRRGGBB, picked in the web app
  uint32_t bgColor;         // 0xRRGGBB, turns black during the dim hours
  AlarmCfg alarms[MAX_ALARMS];
};

extern Settings settings;

void settingsLoad();
void settingsSave();

bool wifiCredsLoad(String &ssid, String &pass);
void wifiCredsSave(const String &ssid, const String &pass);
