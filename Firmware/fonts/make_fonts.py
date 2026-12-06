"""Converts the TTF fonts and the UI icons into 4-bit anti-aliased bitmaps for the firmware.

Output: ../blare/fonts.h  (AAFont / AAIcon tables, drawn with alpha blending by gfx.cpp)
Needs Pillow:  pip install pillow
Fonts (SIL Open Font License, see src/OFL-*.txt):
  src/DigitalNumbers-Regular.ttf  github.com/s-a/digital-numbers-font
  src/Inter.ttf                    github.com/google/fonts (ofl/inter, variable)
"""
import os
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, "src")
OUT = os.path.join(HERE, "..", "blare", "fonts.h")

ASCII = "".join(chr(c) for c in range(32, 127))
MIDDOT = "·"  # stored as code 127, written "\x7f" in firmware strings

# name, file, size(px), weight (Inter only), characters
FONTS = [
    ("FONT_TIME", "DigitalNumbers-Regular.ttf", 40, None, " -0123456789:"),
    ("FONT_LABEL", "Inter.ttf", 8, 400, ASCII + MIDDOT),
    ("FONT_SMALL", "Inter.ttf", 9, 400, ASCII),
    ("FONT_UNIT", "Inter.ttf", 14, 500, ASCII),
    ("FONT_NAME", "Inter.ttf", 16, 500, ASCII),
    ("FONT_WORD", "Inter.ttf", 26, 500, " AOFNnf"),
]


def load(file, size, weight):
    f = ImageFont.truetype(os.path.join(SRC, file), size)
    if weight is not None:
        axes = f.get_variation_axes()
        vals = []
        for a in axes:
            name = a["name"].decode() if isinstance(a["name"], bytes) else str(a["name"])
            if "eight" in name:
                vals.append(weight)
            elif "ptical" in name or "opsz" in name.lower():
                vals.append(14)  # text optical size, like Figma's Inter
            else:
                vals.append(a["default"])
        f.set_variation_by_axes(vals)
    return f


SS = 4  # supersampling: glyphs are drawn 4x larger and box-filtered down (unhinted, like Figma)


def glyph(font4, big, ch, phase, phases):
    """One character at a sub-pixel pen offset of phase/phases px, cropped to its ink.
    Returns (w, h, xo, yo, adv16, alpha rows 0-15). The advance comes from a 32x larger copy of the
    font, so it is never rounded by hinting."""
    adv16 = round(big.getlength(ch) / 2)
    x0, y0, x1, y1 = font4.getbbox(ch, anchor="ls")
    if x1 <= x0 or y1 <= y0:
        return 0, 0, 0, 0, adv16, []
    ox = phase * SS // phases  # sub-pixel offset in supersampled pixels
    cl, cr = (x0 + ox) // SS - 1, -(-(x1 + ox) // SS) + 1
    ct, cb = y0 // SS - 1, -(-y1 // SS) + 1
    img = Image.new("L", ((cr - cl) * SS, (cb - ct) * SS), 0)
    ImageDraw.Draw(img).text((ox - cl * SS, -ct * SS), ch, font=font4, fill=255, anchor="ls")
    img = img.resize((cr - cl, cb - ct), Image.BOX)
    q = img.point(lambda v: round(v * 15 / 255))
    box = q.getbbox()
    if not box:
        return 0, 0, 0, 0, adv16, []
    bl, bt, br, bb = box
    rows = [[q.getpixel((x, y)) for x in range(bl, br)] for y in range(bt, bb)]
    return br - bl, bb - bt, cl + bl, ct + bt, adv16, rows


def pack(rows):
    out = []
    for r in rows:
        r = r + [0] * (len(r) & 1)
        for i in range(0, len(r), 2):
            out.append(r[i] << 4 | r[i + 1])
    return out


# ------------------------------------------------------------------ icons (same shapes as the Figma icon components)

S = 8  # supersampling


def cubic(p0, p1, p2, p3, n=16):
    pts = []
    for i in range(n + 1):
        t = i / n
        a, b, c, d = (1 - t) ** 3, 3 * t * (1 - t) ** 2, 3 * t * t * (1 - t), t ** 3
        pts.append((a * p0[0] + b * p1[0] + c * p2[0] + d * p3[0], a * p0[1] + b * p1[1] + c * p2[1] + d * p3[1]))
    return pts


def icon(w, h, draw_fn):
    img = Image.new("L", (w * S, h * S), 0)
    d = ImageDraw.Draw(img)
    sc = lambda pts: [(x * S, y * S) for x, y in pts]
    draw_fn(d, sc)
    img = img.resize((w, h), Image.BOX)
    return w, h, [[round(img.getpixel((x, y)) * 15 / 255) for x in range(w)] for y in range(h)]


def stroke(d, sc, pts, width):
    p = sc(pts)
    d.line(p, fill=255, width=round(width * S), joint="curve")
    r = width * S / 2
    for x, y in (p[0], p[-1]):
        d.ellipse((x - r, y - r, x + r, y + r), fill=255)


ICONS = [
    ("ICON_UP", lambda: icon(7, 5, lambda d, sc: d.polygon(sc([(3.5, 0), (7, 5), (0, 5)]), fill=255))),
    ("ICON_DOWN", lambda: icon(7, 5, lambda d, sc: d.polygon(sc([(0, 0), (7, 0), (3.5, 5)]), fill=255))),
    ("ICON_LEFT", lambda: icon(5, 7, lambda d, sc: d.polygon(sc([(0, 3.5), (5, 0), (5, 7)]), fill=255))),
    ("ICON_RIGHT", lambda: icon(5, 7, lambda d, sc: d.polygon(sc([(5, 3.5), (0, 0), (0, 7)]), fill=255))),
    ("ICON_BELL", lambda: icon(7, 8, lambda d, sc: (
        d.polygon(sc(cubic((3.5, .5), (2, .5), (1.2, 1.6), (1.2, 3)) + [(1.2, 5), (.3, 6), (6.7, 6), (5.8, 5)]
                     + cubic((5.8, 3), (5.8, 1.6), (5, .5), (3.5, .5))), fill=255),
        d.rounded_rectangle(sc([(2.6, 6.7), (4.4, 7.8)]), radius=.5 * S, fill=255)))),
    ("ICON_CHECK", lambda: icon(8, 6, lambda d, sc: stroke(d, sc, [(.8, 3), (3, 5.2), (7.2, .8)], 1.3))),
    ("ICON_WIFI", lambda: icon(9, 7, lambda d, sc: (
        stroke(d, sc, cubic((.6, 2.6), (2.8, .5), (6.2, .5), (8.4, 2.6)), 1.1),
        stroke(d, sc, cubic((2.3, 4.3), (3.6, 3.1), (5.4, 3.1), (6.7, 4.3)), 1.1),
        d.ellipse(sc([(3.6, 5.2), (5.4, 7.0)]), fill=255)))),
]


def c_array(name, data):
    lines = []
    for i in range(0, len(data), 24):
        lines.append("  " + ",".join("0x%02X" % b for b in data[i:i + 24]) + ",")
    return "static const uint8_t %s[] PROGMEM = {\n%s\n};\n" % (name, "\n".join(lines) or "  0")


def main():
    out = ["// Generated by firmware/fonts/make_fonts.py - do not edit.",
           "// 4-bit anti-aliased glyphs. Fonts: Digital Numbers (Stephan Ahlf) and Inter (The Inter Project Authors),",
           "// both SIL Open Font License 1.1.",
           "#pragma once", '#include "gfx.h"', ""]
    total = 0
    for name, file, size, weight, chars in FONTS:
        f4 = load(file, size * SS, weight)
        big = load(file, size * 32, weight)
        phases = 1 if file.startswith("Digital") else 4  # Digital Numbers advances are whole pixels
        codes = sorted(127 if c == MIDDOT else ord(c) for c in chars)
        first, last = codes[0], codes[-1]
        bmp, gl = [], []
        for code in range(first, last + 1):
            ch = MIDDOT if code == 127 else chr(code)
            for ph in range(phases):
                if code in codes:
                    w, h, xo, yo, adv, rows = glyph(f4, big, ch, ph, phases)
                else:
                    w = h = xo = yo = adv = 0; rows = []
                gl.append((len(bmp), w, h, xo, yo, adv))
                bmp += pack(rows)
        total += len(bmp) + len(gl) * 10
        out.append(c_array(name + "_BMP", bmp))
        out.append("static const AAGlyph %s_GLYPHS[] PROGMEM = {" % name)
        for i, g in enumerate(gl):
            c = first + i // phases
            sub = " +%d/%d px" % (i % phases, phases) if phases > 1 else ""
            out.append("  {%d, %d, %d, %d, %d, %d},  // %r%s" % (*g, MIDDOT if c == 127 else chr(c), sub))
        out.append("};")
        out.append("static const AAFont %s = {%s_BMP, %s_GLYPHS, %d, %d, %d};  // %s %dpx, %d sub-pixel positions\n"
                   % (name, name, name, first, last, phases, file, size, phases))
    for name, fn in ICONS:
        w, h, rows = fn()
        data = pack(rows)
        total += len(data)
        out.append(c_array(name + "_BMP", data))
        out.append("static const AAIcon %s = {%s_BMP, %d, %d};\n" % (name, name, w, h))
    with open(OUT, "w", newline="\n") as fh:
        fh.write("\n".join(out))
    print("wrote", os.path.normpath(OUT), "-", total, "bytes of font data")


if __name__ == "__main__":
    main()
