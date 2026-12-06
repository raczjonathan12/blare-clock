#include "settings.h"
#include "timezones.h"
#include <Preferences.h>

Settings settings;

static const uint32_t SETTINGS_MAGIC = 0xB1A2E002;  // change if the Settings layout changes
static const char *NS = "blare";

static void settingsDefaults() {
  memset(&settings, 0, sizeof(settings));
  settings.magic = SETTINGS_MAGIC;
  settings.use24h = true;
  settings.tzIndex = 0;
  settings.dimStart = 22;
  settings.dimEnd = 7;
  settings.dayBrightness = 100;
  settings.nightBrightness = 20;
  settings.textColor = 0xFFFFFF;
  settings.bgColor = 0x000000;
  for (uint8_t i = 0; i < MAX_ALARMS; i++) {
    settings.alarms[i] = {false, 7, 0, 0b0111110};  // 07:00, Mon-Fri, off
  }
}

void settingsLoad() {
  Preferences p;
  p.begin(NS, false);
  bool ok = false;
  if (p.getBytesLength("cfg") == sizeof(Settings)) {
    p.getBytes("cfg", &settings, sizeof(Settings));
    ok = settings.magic == SETTINGS_MAGIC;
  }
  p.end();
  if (!ok) settingsDefaults();

  // Guard against anything out of range.
  if (settings.tzIndex >= TZ_COUNT) settings.tzIndex = 0;
  settings.dimStart %= 24;
  settings.dimEnd %= 24;
  settings.dayBrightness = constrain(settings.dayBrightness, 10, 100);
  settings.nightBrightness = constrain(settings.nightBrightness, 0, 100);
  settings.textColor &= 0xFFFFFF;
  settings.bgColor &= 0xFFFFFF;
  for (auto &a : settings.alarms) {
    a.hour %= 24;
    a.minute %= 60;
    a.days &= 0x7F;
  }
}

void settingsSave() {
  Preferences p;
  p.begin(NS, false);
  p.putBytes("cfg", &settings, sizeof(Settings));
  p.end();
}

bool wifiCredsLoad(String &ssid, String &pass) {
  Preferences p;
  p.begin(NS, false);
  ssid = p.getString("ssid", "");
  pass = p.getString("pass", "");
  p.end();
  return ssid.length() > 0;
}

void wifiCredsSave(const String &ssid, const String &pass) {
  Preferences p;
  p.begin(NS, false);
  p.putString("ssid", ssid);
  p.putString("pass", pass);
  p.end();
}
