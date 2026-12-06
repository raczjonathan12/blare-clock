# Blare Clock

**The Leaning BLARE** is a small desk alarm clock built around a Seeed XIAO ESP32-C3. It has four Cherry MX switches on top, a display on the front, a buzzer inside, and USB-C power at the back. It also has an optional **Flame Stand** accessory: a base the clock drops into, with a three-colour flame rising behind it.

Built for Hack Club [Fabricate: Blare](https://fabricate.hackclub.com/docs/blare/submitting-your-project).

![Clock with the flame stand](images/clock_with_flame_stand.png)

## The clock

| Front | Back |
|---|---|
| ![Clock front](images/clock_case.png) | ![Clock back](images/clock_case_back.png) |

### How the electronics fit in the case

The case is shown see-through below so you can see the PCB, switches and display inside.

| Angled | Top |
|---|---|
| ![Case fit](images/case_fit.png) | ![Case fit, top view](images/case_fit_top.png) |

## Flame Stand accessory

The stand is an L shape:

- **Base:** the clock drops in between raised lips.
- **Flame upright:** stands behind the USB-C side, opposite the screen. It has an opening so the USB-C cable passes through it.

The upright slots into the base, so you can swap in other designs later (horns, wings and so on).

![Flame stand from behind](images/clock_with_flame_stand_back.png)

Each colour layer of the flame is its own body: panel, red, orange and yellow. You can print it as one multi-colour print, or print each colour separately and glue them together. The colours match the reference art in [`Art/flame_reference`](Art/flame_reference): red `#E01B1B`, orange `#F7891F` and yellow `#FFD23F`. The panel and tab are the same colour as the case.

## Schematic

![Schematic](images/schematic.svg)

PDF version: [`PCB/blare_schematic.pdf`](PCB/blare_schematic.pdf)

## PCB

2-layer board, 93.25 × 54.45 mm, 1.6 mm thick.

| Top | Bottom |
|---|---|
| ![PCB top](images/pcb_top.png) | ![PCB bottom](images/pcb_bottom.png) |

- **ERC:** 0 errors, 0 warnings.
- **DRC:** 0 errors and 0 unconnected items. The only warnings are 15 silkscreen warnings.

## Bill of materials

| Qty | Part | Notes |
|---|---|---|
| 1 | Seeed Studio XIAO ESP32-C3 | U1, through-hole footprint |
| 4 | Cherry MX compatible switch | SW1–SW4, 1u PCB-mount |
| 4 | Keycaps (1u, MX) | optional |
| 1 | Buzzer, 12 × 9.5 mm, 7.6 mm pin pitch | BZ1 |
| 1 | 8-pin display module | plugs into J1 (1×8 2.54 mm pin socket) |
| 1 | 1×8 2.54 mm female pin socket | J1 |
| 4 | M3 screws | PCB and top plate mounting (H1–H4) |
| 1 | Custom PCB | made from [`Production/gerbers.zip`](Production/gerbers.zip) |
| — | PLA filament | case colour, plus red, orange and yellow for the flame stand |

The PCB-only BOM that KiCad generated is in [`PCB/blare_bom.csv`](PCB/blare_bom.csv).

## Repository layout

```
CAD/
  Blare_Clock.step                 Full assembly: case, PCB, switches, display
  Accessories/Flame_Stand.step     Flame stand only (base + flame), no case
Production/
  gerbers.zip                      Gerbers + drill files, ready for a PCB fab
  Case/                            Case_Body.step, Top_Plate.step
  Accessories/Flame_Stand/         Base, Flame_Panel, Flame_Red, Flame_Orange, Flame_Yellow (STEP)
PCB/                               KiCad 10 project (schematic + board), schematic PDF, BOM
Art/flame_reference/               Flame artwork the stand is based on
Firmware/                          Coming soon
images/                            Renders used in this README
```

## Printing notes

- Print the case body and the top plate in the orientation they have in their STEP files.
- Print the base flat on its floor.
- Print the flame parts flat on their back face.
- The case and stand have a 0.3 mm fit clearance. If your printer runs tight, scale the parts slightly or sand the lips.

## Notes

- The XIAO 3D model isn't included in the STEP assembly (the KiCad model path couldn't be resolved), so it doesn't appear in the CAD renders. The footprint and the PCB itself are correct.
- The gerbers were exported from the final KiCad board with KiCad 10.
- The firmware will be added later.

## Credits

- Flame artwork (`flicker_flame_C`): made for this project.
- `layered_flames_openclipart_5556.png`: ["Flames" on Openclipart](https://openclipart.org/detail/5556/flames), public domain. Used only as a style reference.
