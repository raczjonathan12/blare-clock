"""Renders the Blare screens the way the firmware draws them, without hardware.

Reads the generated firmware/blare/fonts.h (same 4-bit glyphs and icons) and mirrors gfx.cpp and the
layout code in ui.cpp, so the PNGs match the 284x76 panel pixel for pixel (RGB565 blending included).
Run: python render_firmware.py   -> firmware_screens.png
"""
import math, os, re, struct, zlib

HERE = os.path.dirname(os.path.abspath(__file__))
FONTS_H = os.path.join(HERE, "..", "blare", "fonts.h")
W, H, M = 284, 76, 10
TIME_BASE, LABEL_BASE, ROW_TOP, ROW_H = 47, 70, 62, 10
AMPM_BASE, WORD_BASE, NAME_BASE, GAP_ROW = 50, 39, 37, 3
DAY_GAP, DAY_BASE, DAY_LINE_Y = 14, 34, 40
A_FULL, A_LABEL, A_DIM, A_BRIGHT = 255, 107, 51, 191
MID = "\x7f"

# ------------------------------------------------------------------ fonts.h

src = open(FONTS_H).read()
arrays = {m.group(1): [int(x, 16) for x in re.findall(r"0x([0-9A-F]{2})", m.group(2))]
          for m in re.finditer(r"static const uint8_t (\w+)\[\] PROGMEM = \{(.*?)\};", src, re.S)}
FONTS, ICONS = {}, {}
for m in re.finditer(r"static const AAGlyph (\w+)_GLYPHS\[\] PROGMEM = \{(.*?)\};", src, re.S):
    gl = [tuple(int(v) for v in g) for g in re.findall(r"\{(-?\d+), (-?\d+), (-?\d+), (-?\d+), (-?\d+), (-?\d+)\}", m.group(2))]
    FONTS[m.group(1)] = {"bmp": arrays[m.group(1) + "_BMP"], "glyphs": gl}
for m in re.finditer(r"static const AAFont (\w+) = \{\w+, \w+, (\d+), (\d+), (\d+)\}", src):
    FONTS[m.group(1)]["first"] = int(m.group(2))
    FONTS[m.group(1)]["phases"] = int(m.group(4))
for m in re.finditer(r"static const AAIcon (\w+) = \{\w+, (\d+), (\d+)\}", src):
    ICONS[m.group(1)] = {"bmp": arrays[m.group(1) + "_BMP"], "w": int(m.group(2)), "h": int(m.group(3))}

# ------------------------------------------------------------------ gfx.cpp

def rgb565(rgb):
    r, g, b = rgb >> 16 & 255, rgb >> 8 & 255, rgb & 255
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)

def to_rgb(c):
    r, g, b = (c >> 11) & 0x1F, (c >> 5) & 0x3F, c & 0x1F
    return (r << 3 | r >> 2, g << 2 | g >> 4, b << 3 | b >> 2)

def blend(d, s, a):
    if a == 0: return d
    if a == 255: return s
    d = (d | (d << 16)) & 0x07E0F81F
    s = (s | (s << 16)) & 0x07E0F81F
    a5 = (a + 4) >> 3
    r = ((s * a5 + d * (32 - a5)) >> 5) & 0x07E0F81F
    return (r | (r >> 16)) & 0xFFFF

class Canvas:
    def __init__(self, bg):
        self.buf = [bg] * (W * H)
        self.fg = 0xFFFF

    def rect(self, x, y, w, h, c, a=255):
        for yy in range(max(y, 0), min(y + h, H)):
            for xx in range(max(x, 0), min(x + w, W)):
                self.buf[yy * W + xx] = blend(self.buf[yy * W + xx], c, a)

    def blit4(self, bmp, off, w, h, x0, y0, c, alpha):
        rb = (w + 1) >> 1
        for y in range(h):
            yy = y0 + y
            if not 0 <= yy < H: continue
            for x in range(w):
                xx = x0 + x
                if not 0 <= xx < W: continue
                byte = bmp[off + y * rb + (x >> 1)]
                v = byte & 15 if x & 1 else byte >> 4
                if v:
                    self.buf[yy * W + xx] = blend(self.buf[yy * W + xx], c, v * 17 * alpha // 255)

def glyph(f, ch, pen16):
    """Mirrors glyphOf() in gfx.cpp: returns (glyph, pixel x of the pen)."""
    n = f["phases"]
    i = ord(ch) - f["first"]
    if not 0 <= i * n < len(f["glyphs"]): return None, 0
    q = (pen16 * n + 8) >> 4
    return f["glyphs"][i * n + q % n], q // n

def measure(f, s):
    l, r, pen = 1 << 30, -(1 << 30), 0
    for ch in s:
        g, px = glyph(f, ch, pen)
        if not g: continue
        off, w, h, xo, yo, adv = g
        if w:
            l, r = min(l, px + xo), max(r, px + xo + w)
        pen += adv
    if l > r: l = r = 0
    return l, r, (pen + 8) >> 4

def text(cv, f, x, base, s, a=255, alphas=None):
    pen = x * 16
    for i, ch in enumerate(s):
        g, px = glyph(f, ch, pen)
        if not g: continue
        off, w, h, xo, yo, adv = g
        aa = a * alphas[i] // 255 if alphas else a
        if w and aa: cv.blit4(f["bmp"], off, w, h, px + xo, base + yo, cv.fg, aa)
        pen += adv

def icon(cv, ic, x, y, a):
    cv.blit4(ic["bmp"], 0, ic["w"], ic["h"], x, y, cv.fg, a)

# ------------------------------------------------------------------ ui.cpp layout

T, L, SM, U, N, WD = (FONTS[k] for k in ("FONT_TIME", "FONT_LABEL", "FONT_SMALL", "FONT_UNIT", "FONT_NAME", "FONT_WORD"))
I = ICONS

def centered(cv, f, base, s, a=255, alphas=None):
    l, r, adv = measure(f, s)
    text(cv, f, (W - (r - l)) // 2 - l, base, s, a, alphas)

def c_div(a, b):  # C integer division (truncates toward zero)
    q = abs(a) // abs(b)
    return q if (a >= 0) == (b > 0) else -q

def value(cv, val, suffix=None, alphas=None, a=255, sf=None, gap=3):
    sf = sf or L
    if not suffix:
        centered(cv, T, TIME_BASE, val, a, alphas); return
    l, r, adv = measure(T, val)
    sl, sr, sadv = measure(sf, suffix)
    sx = adv + gap
    x = c_div(W - (sx + sr - l), 2) - l
    text(cv, T, x, TIME_BASE, val, a, alphas)
    text(cv, sf, x + sx, AMPM_BASE, suffix, a)

# rows: list of ("i", icon) / ("t", text)
def item_w(it): return it[1]["w"] if it[0] == "i" else measure(L, it[1])[2]
def row_w(r): return sum(item_w(it) for it in r) + GAP_ROW * max(len(r) - 1, 0)
def row_ink(r):
    x, l, rr = 0, 1 << 30, -(1 << 30)
    for it in r:
        if it[0] == "i":
            l, rr = min(l, x), max(rr, x + it[1]["w"]); x += it[1]["w"]
        else:
            a, b, adv = measure(L, it[1]); l, rr = min(l, x + a), max(rr, x + b); x += adv
        x += GAP_ROW
    return (0, 0) if not r else (l, rr)
def draw_row(cv, r, x, a):
    for it in r:
        if it[0] == "i":
            icon(cv, it[1], x, ROW_TOP + c_div(ROW_H - it[1]["h"], 2), a); x += it[1]["w"]
        else:
            text(cv, L, x, LABEL_BASE, it[1], a); x += measure(L, it[1])[2]
        x += GAP_ROW
def row_left(cv, r, a): draw_row(cv, r, M - row_ink(r)[0], a)
def row_right(cv, r, a): draw_row(cv, r, W - M - row_ink(r)[1], a)
def t(s): return [("t", s)]

def guide(cv, slots, a=A_LABEL):
    vis = [i for i, s in enumerate(slots) if s]
    if not vis: return
    first, last = vis[0], vis[-1]
    ws = [row_w(s) for s in slots]
    l1 = row_ink(slots[first])[0]; r2 = row_ink(slots[last])[1]
    start, end = M - l1, W - M - r2 + ws[last]
    inner = sum(ws[first:last + 1])
    gap = (end - start - inner) / (last - first) if last > first else 0
    pos = start
    for i in range(first, last + 1):
        if slots[i]: draw_row(cv, slots[i], W - M - r2 if i == last else int(math.floor(pos + 0.5)), a)
        pos += ws[i] + gap

UP, DOWN = [("i", I["ICON_UP"]), ("t", "Up")], [("i", I["ICON_DOWN"]), ("t", "Down")]
SAVE = [("i", I["ICON_CHECK"]), ("t", "Save")]

def time_alphas(s, part):
    n = len(s)
    return [A_FULL if (i < n - 3 if part == 0 else i >= n - 2) else A_DIM for i in range(n)]

def days(cv, mask, cursor):
    bx = [measure(U, ch) for ch in "MTWTFSS"]
    cw = [max(b[2], 8) for b in bx]
    total = sum(cw) + DAY_GAP * 6
    inkl = c_div(cw[0] - bx[0][2], 2) + bx[0][0]
    inkr = total - cw[6] + c_div(cw[6] - bx[6][2], 2) + bx[6][1]
    x = c_div(W - (inkr - inkl), 2) - inkl
    for k, ch in enumerate("MTWTFSS"):
        on = mask >> ((k + 1) % 7) & 1
        text(cv, U, x + c_div(cw[k] - bx[k][2], 2), DAY_BASE, ch, A_FULL if on else A_DIM)
        if k == cursor: cv.rect(x + c_div(cw[k] - 8, 2), DAY_LINE_Y, 8, 1, cv.fg)
        x += cw[k] + DAY_GAP

# ------------------------------------------------------------------ screens (same states as the Figma frames)

def screen(build, fg=0xFFFFFF, bg=0x000000):
    cv = Canvas(rgb565(bg)); cv.fg = rgb565(fg); build(cv); return cv

def bell(s): return [("i", I["ICON_BELL"]), ("t", s)]
SCREENS = [
    ("1 Clock", lambda c: (value(c, "14:35"), row_left(c, t("Sun 6 Dec"), A_LABEL), row_right(c, bell("07:00"), A_LABEL))),
    ("2 Clock, 12h", lambda c: (value(c, "2:35", "PM"), row_left(c, t("Sun 6 Dec"), A_LABEL), row_right(c, bell("7:00 AM"), A_LABEL))),
    ("3 Clock, no alarm set", lambda c: (value(c, "14:35"), row_left(c, t("Sun 6 Dec"), A_LABEL))),
    ("4 Snoozed", lambda c: (value(c, "07:03"), row_left(c, t("Mon 7 Dec"), A_LABEL), row_right(c, t("Snooze 4:22"), A_BRIGHT))),
    ("5 Key guide", lambda c: (value(c, "14:35"), guide(c, [t("Menu"), [], [], t("Hold " + MID + " Screen off")]))),
    ("6 Ringing", lambda c: (value(c, "07:00"), row_left(c, t("Alarm 1"), A_LABEL), row_right(c, t("Tap stop " + MID + " Hold snooze"), A_BRIGHT))),
    ("7 Alarm", lambda c: (value(c, "07:00"), row_left(c, t("Alarm 1 " + MID + " Weekdays"), A_LABEL), row_right(c, t("On"), A_LABEL))),
    ("8 Alarm, off", lambda c: (value(c, "09:30", a=A_DIM), row_left(c, t("Alarm 2 " + MID + " Every day"), A_LABEL), row_right(c, t("Off"), A_LABEL))),
    ("9 Edit alarm 1/4: on/off", lambda c: (centered(c, WD, WORD_BASE, "On"), guide(c, [t("Cancel"), UP, DOWN, t("Next")]))),
    ("10 Step 2/4: hours", lambda c: (value(c, "07:00", alphas=time_alphas("07:00", 0)), guide(c, [t("Back"), UP, DOWN, t("Next")]))),
    ("11 Step 3/4: minutes", lambda c: (value(c, "07:00", alphas=time_alphas("07:00", 1)), guide(c, [t("Back"), UP, DOWN, t("Next")]))),
    ("12 Step 4/4: days", lambda c: (days(c, 0b0111110, 5), guide(c, [t("Select"), [("i", I["ICON_LEFT"]), ("t", "Left")], [("t", "Right"), ("i", I["ICON_RIGHT"])], SAVE]))),
    ("13 Set time", lambda c: (value(c, "14:35"), row_left(c, t("Set time"), A_LABEL), row_right(c, t("Synced"), A_LABEL))),
    ("14 Set time, hours", lambda c: (value(c, "14:35", alphas=time_alphas("14:35", 0)), guide(c, [t("Cancel"), UP, DOWN, t("Next")]))),
    ("15 Setting", lambda c: (value(c, "20", "%", sf=U, gap=2), row_left(c, t("Night brightness"), A_LABEL), row_right(c, t("5 / 5"), A_LABEL))),
    ("16 Wi-Fi", lambda c: (centered(c, N, NAME_BASE, "HomeWiFi"), row_left(c, [("i", I["ICON_WIFI"]), ("t", "Wi-Fi")], A_LABEL), row_right(c, t("blare.local"), A_LABEL))),
    ("17 First start", lambda c: (centered(c, SM, 25, "Join the Wi-Fi network", A_LABEL), centered(c, N, 45, "Blare-Setup"))),
    ("18 Your colours, day", lambda c: (value(c, "14:35"), row_left(c, t("Sun 6 Dec"), A_LABEL), row_right(c, bell("07:00"), A_LABEL)), 0xFFD13F, 0x1A2B52),
    ("19 Your colours, night", lambda c: (value(c, "23:10"), row_left(c, t("Sun 6 Dec"), A_LABEL), row_right(c, bell("07:00"), A_LABEL)), 0xFFD13F, 0x000000),
]

# ------------------------------------------------------------------ output

def write_png(path, rows):
    h, w = len(rows), len(rows[0])
    raw = b"".join(b"\x00" + bytes(v for p in row for v in p) for row in rows)
    chunk = lambda t, d: struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
                + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))

def ink_report(cv, bg, y0=0, y1=H):
    cols = [x for x in range(W) if any(cv.buf[y * W + x] != bg for y in range(y0, y1))]
    return (cols[0], W - 1 - cols[-1]) if cols else None

S, PAD, GAP, BG = 3, 10, 14, (28, 28, 30)
cols = 3
tw, th = W * S, H * S
rows_n = (len(SCREENS) + cols - 1) // cols
sw, sh = cols * tw + (cols + 1) * GAP, rows_n * th + (rows_n + 1) * GAP
img = [[BG] * sw for _ in range(sh)]
for i, spec in enumerate(SCREENS):
    name, fn = spec[0], spec[1]
    fg, bg = (spec[2], spec[3]) if len(spec) > 2 else (0xFFFFFF, 0)
    cv = screen(fn, fg, bg)
    print("%-26s big value L/R: %-11s bottom row L/R: %s" % (name, ink_report(cv, rgb565(bg), 0, 58), ink_report(cv, rgb565(bg), 58, H)))
    ox, oy = GAP + (i % cols) * (tw + GAP), GAP + (i // cols) * (th + GAP)
    for y in range(H):
        for x in range(W):
            c = to_rgb(cv.buf[y * W + x])
            for dy in range(S):
                img[oy + y * S + dy][ox + x * S: ox + x * S + S] = [c] * S
write_png(os.path.join(HERE, "firmware_screens.png"), img)
print("wrote firmware_screens.png")
