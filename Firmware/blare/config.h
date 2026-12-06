#pragma once
#include <Arduino.h>

// ---------- Pins (match the Blare PCB schematic, XIAO ESP32-C3) ----------
#define PIN_TFT_SCLK D9   // J1 pin 3 "SCL" (D9 is also the BOOT pin)
#define PIN_TFT_MOSI D10  // J1 pin 4 "SDA"
#define PIN_TFT_RST  D8   // J1 pin 5
#define PIN_TFT_DC   D4   // J1 pin 6
#define PIN_TFT_CS   D5   // J1 pin 7
#define PIN_TFT_BL   D6   // J1 pin 8, backlight (PWM for dimming)
#define PIN_BUZZER   D7   // BZ1 +

// Switches pull the pin to GND when pressed (INPUT_PULLUP, pressed = LOW).
#define PIN_SW1 D0  // Mode
#define PIN_SW2 D1  // Up
#define PIN_SW3 D2  // Down
#define PIN_SW4 D3  // Snooze / OK

enum Button : uint8_t { BTN_MODE = 0, BTN_UP, BTN_DOWN, BTN_SNOOZE, BTN_COUNT };

// ---------- Behaviour ----------
constexpr uint8_t  MAX_ALARMS        = 6;
constexpr uint32_t SNOOZE_MS         = 5UL * 60UL * 1000UL;   // long-press Snooze while ringing
constexpr uint32_t RING_TIMEOUT_MS   = 10UL * 60UL * 1000UL;  // alarm gives up after 10 min
constexpr uint32_t LONG_PRESS_MS     = 700;
constexpr uint32_t REPEAT_MS         = 120;                   // Up/Down auto-repeat when held
constexpr uint32_t UI_TIMEOUT_MS     = 30000;                 // back to the clock after 30 s idle
constexpr uint32_t PORTAL_TIMEOUT_MS = 10UL * 60UL * 1000UL;  // setup network closes after 10 min (if Wi-Fi is already set)

constexpr const char *HOSTNAME      = "blare";        // http://blare.local
constexpr const char *SETUP_AP_NAME = "Blare-Setup";  // Wi-Fi network for first-time setup

// ---------- Screen ----------
constexpr int SCREEN_W = 284;  // 76x284 ST7789 used in landscape
constexpr int SCREEN_H = 76;

constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

// Flame stand colours
constexpr uint16_t COL_RED    = rgb565(0xE0, 0x1B, 0x1B);
constexpr uint16_t COL_ORANGE = rgb565(0xF7, 0x89, 0x1F);
constexpr uint16_t COL_YELLOW = rgb565(0xFF, 0xD2, 0x3F);
constexpr uint16_t COL_WHITE  = rgb565(0xFF, 0xFF, 0xFF);
constexpr uint16_t COL_BLACK  = 0x0000;
constexpr uint16_t COL_DIM    = rgb565(0x70, 0x40, 0x28);
