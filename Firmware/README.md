# Firmware

Arduino firmware for the Seeed XIAO ESP32-C3.

- [`blare/`](blare) is the clock firmware.
- [`hardware_test/`](hardware_test) is a small sketch for checking a freshly built board. The screen shows "BLARE", and each key shows its number and beeps.

> The firmware compiles, but it hasn't been tested on a built clock yet.

## Building

1. In Arduino IDE, install **esp32 by Espressif Systems** from the Boards Manager.
2. From the Library Manager, install **Adafruit GFX Library** and **Adafruit ST7735 and ST7789 Library**.
3. Open `blare/blare.ino` and choose the board **XIAO_ESP32C3**.
4. Set **Tools > Partition Scheme > Minimal SPIFFS (1.9MB APP with OTA)**. On the default scheme the firmware fills 89% of the app space, which leaves little room to grow.
5. Upload.

You can also build it with arduino-cli:

```
arduino-cli compile --fqbn esp32:esp32:XIAO_ESP32C3:PartitionScheme=min_spiffs Firmware/blare
```

If your sketchbook or libraries are in a folder whose path has non-English characters, the ESP32 compiler can fail with `Adafruit_GFX.h: No such file`. Move the sketchbook to a plain path such as `C:\Arduino` to fix it.

## First start

The first time the clock starts, it opens a Wi-Fi network called **Blare-Setup**. Join it with your phone and a setup page opens. If it doesn't, go to http://192.168.4.1. Pick your Wi-Fi and time zone, then press Save. The clock gets its time from the internet and handles daylight saving on its own.

After that, open **http://blare.local**, or the IP address shown on the clock's Wi-Fi screen. That page lets you edit the alarms, time format, time zone and dimming. It also has a button for changing the Wi-Fi network.

With no Wi-Fi you can still set the time by hand on the Set time screen. Without Wi-Fi, though, the time is lost when the power goes out, because the board has no backup clock chip.

## Keys

| Key | Normal | While editing | While ringing |
|---|---|---|---|
| SW1 Mode | Next screen: Clock, Alarms, Set time, Settings, Wi-Fi | Next field | does nothing |
| SW2 Up | Next alarm / setting | Change value (hold to repeat) | does nothing |
| SW3 Down | Previous alarm / setting | Change value (hold to repeat) | does nothing |
| SW4 Snooze | Edit (OK). On the clock screen it cancels a snooze. On the Wi-Fi screen it starts Wi-Fi setup. | Save | Tap to stop, hold to snooze for 5 min |

Holding **Mode** or **Snooze** turns the screen off (standby). Alarms still ring in standby, and pressing any key turns the screen back on. If you leave a menu alone for 30 seconds, the clock goes back to the time screen and drops any unsaved changes.

## Features

- Up to 6 alarms, each with its own days of the week. If you tick no days, the alarm rings once and then switches itself off.
- The alarm sound starts with single soft beeps. Every 30 seconds it moves to faster, higher beeps, and it stops on its own after 10 minutes.
- The time is shown large in flame colours, with the date and the next alarm (or the snooze countdown) underneath.
- While the alarm rings, a flickering fire fills the screen behind the time.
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
| `ui.*` | Screens and what each key does |
| `net.*` | Wi-Fi, setup page and the blare.local web page |
| `timezones.*` | Time zone list, with daylight saving rules |

If the screen colours look inverted (a white background instead of black), change `tft.invertDisplay(false)` to `true` in `display.cpp`.
