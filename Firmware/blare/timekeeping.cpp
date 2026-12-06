#include "timekeeping.h"
#include "settings.h"
#include "timezones.h"
#include <sys/time.h>
#include "esp_sntp.h"

static const time_t VALID_AFTER = 1700000000;  // anything before Nov 2023 means "not set yet"
static volatile bool synced = false;

static void onSync(struct timeval *) { synced = true; }

static void applyTz() {
  setenv("TZ", TIMEZONES[settings.tzIndex].posix, 1);
  tzset();
}

void timeBegin() {
  sntp_set_time_sync_notification_cb(onSync);
  applyTz();
}

void timeStartNtp() {
  configTzTime(TIMEZONES[settings.tzIndex].posix, "pool.ntp.org", "time.google.com", "time.cloudflare.com");
  applyTz();
}

bool timeLocal(tm &t) {
  time_t now = time(nullptr);
  if (now < VALID_AFTER) return false;
  localtime_r(&now, &t);
  return true;
}

void timeSetManual(const tm &in) {
  tm t = in;
  t.tm_sec = 0;
  t.tm_isdst = -1;  // let mktime work out daylight saving
  time_t epoch = mktime(&t);
  timeval tv = {epoch, 0};
  settimeofday(&tv, nullptr);
}

bool timeSyncedFromNet() { return synced; }
