#include "display.h"
#include <SPI.h>
#include <Adafruit_ST7789.h>

static Adafruit_ST7789 tft(&SPI, PIN_TFT_CS, PIN_TFT_DC, PIN_TFT_RST);
GFXcanvas16 canvas(SCREEN_W, SCREEN_H);
static bool asleep = false;

void displayBegin() {
  pinMode(PIN_TFT_BL, OUTPUT);
  analogWrite(PIN_TFT_BL, 0);  // keep the backlight off until the first frame is drawn

  SPI.begin(PIN_TFT_SCLK, -1, PIN_TFT_MOSI, PIN_TFT_CS);
  tft.init(76, 284);  // the library applies the 82/18 offsets for this panel size
  tft.setSPISpeed(40000000);
  tft.invertDisplay(false);  // as in the first sketch; flip to true if colours look inverted
  tft.setRotation(1);        // landscape, 284 x 76
  tft.fillScreen(COL_BLACK);
}

void displayPush() {
  uint16_t *buf = canvas.getBuffer();
  if (buf) tft.drawRGBBitmap(0, 0, buf, SCREEN_W, SCREEN_H);
}

void displaySetBacklight(uint8_t percent) {
  analogWrite(PIN_TFT_BL, (uint16_t)percent * 255 / 100);
}

void displaySleep(bool sleep) {
  if (sleep == asleep) return;
  asleep = sleep;
  tft.enableDisplay(!sleep);
}
