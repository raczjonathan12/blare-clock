#pragma once
#include <Arduino.h>

void netBegin();        // connects with saved Wi-Fi, or opens the setup network if there is none
void netUpdate();       // call every loop
void netStartPortal();  // open the "Blare-Setup" network + setup page
bool netPortalActive();
bool netConnected();
bool netHasCreds();
String netSsid();
String netIp();
