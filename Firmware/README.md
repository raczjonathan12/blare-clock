# Firmware

Arduino firmware for the Seeed XIAO ESP32-C3.

- [`blare/`](blare) is the clock firmware.
- [`hardware_test/`](hardware_test) is a small sketch for checking a freshly built board. The screen shows "BLARE", and each key shows its number and beeps.
- [`fonts/`](fonts) has the two fonts and the script that turns them into [`blare/fonts.h`](blare/fonts.h).
- [`preview/`](preview) renders the screens to a PNG on a PC, using the same glyphs and layout code as the clock.

> The firmware compiles, but it hasn't been tested on a built clock yet.

## Screens

![Blare screens](../images/firmware_screens.png)

I wanted a clock you can glance at without it shouting at you. Each screen has one big value in the middle and two small, faded labels in the bottom corners, 10 px from each edge. The 10 px is measured to the visible ink, not the text box, so both sides really do match. When the keys do something, the bottom row turns into a key guide with one label above each key. It stays up the whole time you're editing, and for 3 seconds after any key press.

The time is in [Digital Numbers](https://github.com/s-a/digital-numbers-font) and everything else is in [Inter](https://github.com/rsms/inter). Both are drawn anti-aliased from 4-bit glyphs, which is what keeps the tiny faded labels from looking jagged.

## Building

1. In Arduino IDE, install **esp32 by Espressif Systems** from the Boards Manager.
2. From the Library Manager, install **Adafruit GFX Library** and **Adafruit ST7735 and ST7789 Library**.
3. Open `blare/blare.ino` and choose the board **XIAO_ESP32C3**.
4. Set **Tools > Partition Scheme > Minimal SPIFFS (1.9MB APP with OTA)**. On the default scheme the firmware fills over 90% of the app space, which leaves little room to grow.
5. Upload.

You can also build it with arduino-cli:

```
arduino-cli compile --fqbn esp32:esp32:XIAO_ESP32C3:PartitionScheme=min_spiffs Firmware/blare
```

If your sketchbook or libraries are in a folder whose path has non-English characters, the ESP32 compiler can fail with `Adafruit_GFX.h: No such file`. Move the sketchbook to a plain path such as `C:\Arduino` to fix it.

## First start

The first time the clock starts, it opens a Wi-Fi network called **Blare-Setup**. Join it with your phone and a setup page opens. If it doesn't, go to http://192.168.4.1. Pick your Wi-Fi and time zone, then press Save. The clock gets its time from the internet and handles daylight saving on its own.

After that, open **http://blare.local**, or the clock's IP address from your router. That page lets you edit the alarms, time format, time zone, dimming and colours. It also has a button for changing the Wi-Fi network.

With no Wi-Fi you can still set the time by hand on the Set time screen. Without Wi-Fi, though, the time is lost when the power goes out, because the board has no backup clock chip.

## Keys

From the front, the keys are Mode, Up, Down and Snooze, left to right.

| Key | Browsing | While editing | While ringing |
|---|---|---|---|
| Mode | Next screen: Clock, Alarms, Set time, Settings, Wi-Fi | Cancel on the first step, Back after that | does nothing |
| Up / Down | Pick an alarm or a setting | Change the value (hold to repeat) | does nothing |
| Snooze | Edit. On the clock it ends a snooze; on the Wi-Fi screen it starts Wi-Fi setup | Next, and Save on the last step | Tap to stop, hold to snooze for 5 min |

Editing goes step by step. An alarm goes on/off, hours, minutes, then days. On the days step, Up and Down move left and right, Mode turns the selected day on or off, and Snooze saves. If you switch an alarm off on the first step, Snooze saves right away. Setting the time goes hours, minutes, day, month, year.

Holding **Mode** or **Snooze** turns the screen off (standby). Alarms still ring in standby, and pressing any key turns the screen back on. If you leave a menu alone for 30 seconds, the clock goes back to the time screen and drops any unsaved changes.

## Features

- Up to 6 alarms, each with its own days of the week. If you tick no days, the alarm rings once and then switches itself off.
- The alarm sound starts with single soft beeps. Every 30 seconds it moves to faster, higher beeps, and it stops on its own after 10 minutes. While it rings, the time pulses slowly.
- You pick the text and background colours on a colour wheel on the web page. During the dim hours the background goes black anyway.
- 12 or 24-hour format.
- The screen dims at night. The default is 22:00 to 07:00, and you can change it. It brightens for a few seconds whenever you press a key.

## Code layout

| File | What it does |
|---|---|
| `config.h` | Pins, timings and colours |
| `settings.*` | Alarms and settings, saved in flash |
| `buttons.*` | Debounced short, long and repeat presses |
| `buzzer.*` | Alarm sound that gets more urgent |
| `timekeeping.*` | Internet time (NTP) and manual time |
| `alarms.*` | When to ring, snooze and stop |
| `display.*` | Screen and backlight |
| `gfx.*` | Anti-aliased text and icons, blended into the screen buffer |
| `fonts.h` | Generated glyphs and icons (don't edit by hand) |
| `ui.*` | Screens and what each key does |
| `net.*` | Wi-Fi, setup page and the blare.local web page |
| `timezones.*` | Time zone list, with daylight saving rules |

If the screen colours look inverted (a white background instead of black), change `tft.invertDisplay(false)` to `true` in `display.cpp`.

## Fonts

`fonts/make_fonts.py` turns the TTF files in `fonts/src` into `blare/fonts.h`. It needs Python and Pillow (`pip install pillow`). The script draws every glyph 4× larger and scales it down, and it stores four sub-pixel positions per character. Without those the small text came out with uneven gaps between letters. Run it again after changing the sizes or the characters in its `FONTS` list.

Both fonts are under the SIL Open Font License 1.1. The licence texts are in `fonts/src`.

- Digital Numbers © 2015 Stephan Ahlf, from [s-a/digital-numbers-font](https://github.com/s-a/digital-numbers-font)
- Inter © 2020 The Inter Project Authors, from [google/fonts](https://github.com/google/fonts/tree/main/ofl/inter)

## Previewing the screens

`python preview/render_firmware.py` writes `preview/firmware_screens.png`. It reads `blare/fonts.h`, copies the layout code from `ui.cpp` and prints the left and right margin of every screen, which is how I checked the 10 px edges. If you change the layout in `ui.cpp`, make the same change in the script.
