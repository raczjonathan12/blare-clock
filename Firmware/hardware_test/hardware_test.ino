#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include <SPI.h>

// Pins match the Blare PCB schematic (XIAO ESP32-C3).
// Use the D-names: on the C3, D0 is GPIO2, D4 is GPIO6, etc., so plain 0..5 would be the wrong pins.
#define TFT_SCLK D9   // J1 pin 3, labeled SCL on the screen (D9 is also the BOOT pin)
#define TFT_MOSI D10  // J1 pin 4, labeled SDA on the screen
#define TFT_RST  D8   // J1 pin 5
#define TFT_DC   D4   // J1 pin 6
#define TFT_CS   D5   // J1 pin 7
#define TFT_BL   D6   // J1 pin 8, backlight

#define BUZZER   D7   // BZ1 +

// Switches connect the pin to GND when pressed, so read them with INPUT_PULLUP (pressed = LOW).
const uint8_t BUTTONS[4] = {D0, D1, D2, D3};  // SW1..SW4, left to right on the PCB

// Hardware SPI routed to the display pins (much faster than bit-banged software SPI).
Adafruit_ST7789 tft = Adafruit_ST7789(&SPI, TFT_CS, TFT_DC, TFT_RST);

void setup() {
  Serial.begin(115200);

  pinMode(TFT_BL, OUTPUT);
  digitalWrite(TFT_BL, HIGH);  // HIGH turns the backlight on

  for (uint8_t i = 0; i < 4; i++) pinMode(BUTTONS[i], INPUT_PULLUP);
  pinMode(BUZZER, OUTPUT);

  SPI.begin(TFT_SCLK, -1, TFT_MOSI, TFT_CS);
  tft.init(76, 284);  // for 76x284 the library sets the 82/18 offsets automatically
  tft.invertDisplay(false);
  tft.setRotation(1);  // landscape: 284 wide, 76 tall
  tft.fillScreen(ST77XX_BLACK);
  Serial.println("TFT Initialized!");

  tft.setTextColor(ST77XX_WHITE, ST77XX_BLACK);
  tft.setTextSize(6);  // 36x48 px per character
  tft.setCursor(52, 14);
  tft.print("BLARE");
}

// Hardware test: each button shows its number on screen and beeps at a different pitch.
void loop() {
  for (uint8_t i = 0; i < 4; i++) {
    if (digitalRead(BUTTONS[i]) == LOW) {
      Serial.printf("SW%d pressed\n", i + 1);
      tft.fillScreen(ST77XX_BLACK);
      tft.setCursor(52, 14);
      tft.printf("SW %d", i + 1);
      tone(BUZZER, 1000 + i * 500, 120);
      while (digitalRead(BUTTONS[i]) == LOW) delay(10);  // wait for release
      delay(30);                                         // debounce
    }
  }
}
