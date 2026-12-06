#pragma once
#include <time.h>

void timeBegin();          // applies the saved time zone
void timeStartNtp();       // (re)starts internet time sync; call after Wi-Fi is initialised
bool timeLocal(tm &t);     // false until the time has been set (internet or manually)
void timeSetManual(const tm &t);
bool timeSyncedFromNet();  // true once internet time has synced since boot
