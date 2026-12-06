# Blare Clock

The Leaning BLARE is a small desk alarm clock built around a Seeed XIAO ESP32-C3. It has four Cherry MX switches on top, a display on the front, a buzzer inside and USB-C power at the back.

I also made a Flame Stand for it: a base the clock drops into, with a three-colour flame rising up behind it.

Made for Hack Club [Fabricate: Blare](https://fabricate.hackclub.com/docs/blare/submitting-your-project).

![Clock with the flame stand](images/clock_with_flame_stand.png)

## The clock

| Front | Back |
|---|---|
| ![Clock front](images/clock_case.png) | ![Clock back](images/clock_case_back.png) |

### How it fits in the case

These renders make the case see-through so you can see where the PCB, switches and display sit.

| Angled | Top |
|---|---|
| ![Case fit](images/case_fit.png) | ![Case fit, top view](images/case_fit_top.png) |

## Flame stand

The stand is L-shaped. The clock sits in the base, held in place by raised lips. The flame upright stands behind the USB-C side, opposite the screen, and has a hole so the cable can pass through.

The upright slots into the base rather than being part of it, so I can make other designs later (horns, wings, whatever) and swap them in.

![Flame stand from behind](images/clock_with_flame_stand_back.png)

The flame is split into four bodies: the panel, red, orange and yellow. You can print it as one multi-colour print, or print each colour on its own and glue them together. The colours match the reference art in [`Art/flame_reference`](Art/flame_reference): red `#E01B1B`, orange `#F7891F` and yellow `#FFD23F`. The panel and tab are the same colour as the case.

## Firmware

The clock shows the time big and centred, with the date and next alarm in small, faded text underneath. Press a key and a little guide fades in above the keys so you know what each one does. You can set alarms with the keys or from your phone at http://blare.local, and that page is also where you pick the text and background colours.

![Clock screens](images/firmware_screens.png)

How to build and flash it, and what every key does, is in [`Firmware/README.md`](Firmware/README.md).

## Schematic

![Schematic](images/schematic.svg)

There's also a PDF: [`PCB/blare_schematic.pdf`](PCB/blare_schematic.pdf)

## PCB

The board is 2 layers, 93.25 × 54.45 mm and 1.6 mm thick.

| Top | Bottom |
|---|---|
| ![PCB top](images/pcb_top.png) | ![PCB bottom](images/pcb_bottom.png) |

ERC passes with no errors or warnings. DRC has no errors and no unconnected items. Its only warnings are 15 silkscreen ones.

## Bill of materials

| Qty | Part | Notes |
|---|---|---|
| 1 | Seeed Studio XIAO ESP32-C3 | U1, through-hole footprint |
| 4 | Cherry MX compatible switch | SW1 to SW4, 1u PCB mount |
| 4 | 1u MX keycaps | optional |
| 1 | Buzzer, 12 × 9.5 mm, 7.6 mm pin pitch | BZ1 |
| 1 | 8-pin display module | plugs into J1 |
| 1 | 1×8 2.54 mm female pin socket | J1 |
| 4 | M3 screws | mount the PCB and top plate (H1 to H4) |
| 1 | PCB | order it with [`Production/gerbers.zip`](Production/gerbers.zip) |
| | PLA filament | case colour, plus red, orange and yellow for the flame stand |

KiCad's own BOM for the board is in [`PCB/blare_bom.csv`](PCB/blare_bom.csv).

## Repository layout

```
CAD/
  Blare_Clock.step                 Full assembly: case, PCB, switches, display
  Accessories/Flame_Stand.step     Flame stand only (base + flame), no case
Production/
  gerbers.zip                      Gerbers and drill files, ready for a PCB fab
  Case/                            Case_Body.step, Top_Plate.step
  Accessories/Flame_Stand/         Base, Flame_Panel, Flame_Red, Flame_Orange, Flame_Yellow (STEP)
PCB/                               KiCad 10 project, schematic PDF, BOM
Art/flame_reference/               Flame artwork the stand is based on
Firmware/
  blare/                           Clock firmware (XIAO ESP32-C3)
  hardware_test/                   Sketch for checking a freshly built board
  fonts/                           Fonts and the script that converts them for the firmware
  preview/                         Renders the clock screens to a PNG on a PC
images/                            Renders used in this README
```

## Printing

Print the case body and top plate in the orientation they have in their STEP files. The base prints flat on its floor, and the flame parts print flat on their back face.

The case and stand are designed with 0.3 mm of clearance. If your printer runs tight, scale the parts up a little or sand the lips.


## Credits

I made the flame artwork (`flicker_flame_C`) for this project. `layered_flames_openclipart_5556.png` is ["Flames" from Openclipart](https://openclipart.org/detail/5556/flames). It's public domain and I only used it as a style reference.

The clock face uses the fonts [Digital Numbers](https://github.com/s-a/digital-numbers-font) by Stephan Ahlf and [Inter](https://github.com/rsms/inter), both under the SIL Open Font License. See [`Firmware/README.md`](Firmware/README.md#fonts).
