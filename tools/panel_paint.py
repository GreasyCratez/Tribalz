"""panel_paint.py - the print on Tribalz's panel, one picture per page (3 x screen pixels), in three states of its keys.

    python tools/panel_paint.py          writes tools/chassis/print_<page>_<panel|rest|lit|play>.png (panel = without the keys)

Brushed aluminium, the royal blue corner, black title bars with white serif capitals, dots round the knobs, wave pictures, the names.
The faces of the keys are painted here too, because render_plates.py projects this picture on them: white rubber at rest, pink when lit,
red when the sequencer is on them. All lettering and drawing is ours; the only mark is the Greasy.wtf mark (gc_mark.stamp).
"""
import math
import sys
from functools import lru_cache
from itertools import groupby
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import gc_mark  # noqa: E402
import panel  # noqa: E402
import panel_geom as G  # noqa: E402

S = 3
OUT = HERE / "chassis"
INK = (4, 4, 5)
STATES = ("rest", "lit", "play")


@lru_cache(None)
def font(size, bold=True, digits=False):
    if digits:                      # the letters' own digits are old-fashioned; these stand like print on a panel
        return ImageFont.truetype(str(HERE / "fonts" / ("LinLibertine_%s_G.ttf" % ("RB" if bold else "R"))), int(round(size * S * 0.99)))
    return ImageFont.truetype(str(HERE / "fonts" / ("DavidLibre-%s.ttf" % ("Bold" if bold else "Regular"))), int(round(size * S)))


class Page:
    def __init__(self, name, state):
        self.name, self.state = name, state
        self.im = aluminium().copy()
        self.d = ImageDraw.Draw(self.im)

    # ---- drawing in screen pixels -------------------------------------------------------------------------------------
    def rect(self, q, fill, r=0):
        x0, y0, x1, y1 = (v * S for v in q)
        if r:
            self.d.rounded_rectangle((x0, y0, x1 - 1, y1 - 1), r * S, fill=fill)
        else:
            self.d.rectangle((x0, y0, x1 - 1, y1 - 1), fill=fill)

    def frame(self, q, w=1.6, col=INK):
        x0, y0, x1, y1 = q
        for a in ((x0, y0, x1, y0 + w), (x0, y1 - w, x1, y1), (x0, y0, x0 + w, y1), (x1 - w, y0, x1, y1)):
            self.rect(a, col)

    def line(self, pts, w=1.5, col=INK):
        self.d.line([(x * S, y * S) for x, y in pts], fill=col, width=max(1, int(round(w * S))), joint="curve")

    def dot(self, x, y, r, col=INK):
        self.d.ellipse(((x - r) * S, (y - r) * S, (x + r) * S, (y + r) * S), fill=col)

    def text(self, x, y, s, size=17, col=INK, bold=True, at="m", track=0.0, squeeze=1.0, slant=0.0):
        """Text whose capitals are centred on y; at = l, m or r. squeeze narrows it, slant leans it."""
        f, num = font(size, bold), font(size, bold, True)
        runs = [(c, num if c.isdigit() else f) for c in s] if track else [("".join(g), num if k else f) for k, g in groupby(s, str.isdigit)]
        wide = sum(q.getlength(c) for c, q in runs) + (track * S * (len(s) - 1) if track else 0)
        up = f.getbbox("H", anchor="ls")
        h = -up[1]
        im = Image.new("L", (int(wide) + 40, int(h * 2.2)), 0)
        d = ImageDraw.Draw(im)
        base = int(h * 1.5)
        cx = 20.0
        for c, q in runs:
            d.text((cx, base), c, font=q, fill=255, anchor="ls")
            cx += q.getlength(c) + track * S
        if slant:
            im = im.transform((im.width + int(slant * im.height), im.height), Image.AFFINE, (1, slant, -slant * base, 0, 1, 0), Image.BICUBIC)
        if squeeze != 1.0:
            im = im.resize((max(1, int(im.width * squeeze)), im.height), Image.LANCZOS)
        w = wide * squeeze
        x0 = x * S - (0 if at == "l" else w / 2.0 if at == "m" else w) - 20 * squeeze
        self.im.paste(Image.new("RGB", im.size, tuple(col)), (int(round(x0)), int(round(y * S + h / 2.0 - base))), im)
        return w / S

    # ---- parts of the panel ---------------------------------------------------------------------------------------------
    def bar(self, x0, y0, x1, h, title, size=17):
        self.rect((x0, y0, x1, y0 + h), INK)
        if title:
            self.text((x0 + x1) / 2.0, y0 + h / 2.0, title, size, G.WHITE, track=0.6)

    def groove(self, x0, y, x1):
        self.rect((x0, y - 1.6, x1, y + 1.6), INK)
        self.rect((x0, y + 1.6, x1, y + 2.6), (236, 236, 238))

    def dots(self, x, y, r=G.RING, col=INK, zero=False, size=1.9):
        for i in range(11):
            a = math.radians(-G.SWEEP / 2.0 + G.SWEEP * i / 10.0)
            if zero and i == 5:
                continue
            self.dot(x + r * math.sin(a), y - r * math.cos(a), size, col)

    def wave(self, x, y, kind, w=24, h=12):
        a, b = y + h / 2.0, y - h / 2.0
        if kind == 0:
            pts = [(x, a), (x, b), (x + w / 2, a), (x + w / 2, b), (x + w, a)]
        elif kind == 1:
            q = w / 5.0
            pts = [(x, a), (x, b), (x + q, b), (x + q, a), (x + 2 * q, a), (x + 2 * q, b), (x + 3 * q, b), (x + 3 * q, a), (x + 4 * q, a), (x + 4 * q, b), (x + w, b), (x + w, a)]
        else:
            pts = [(x, y), (x + w / 8, b), (x + 3 * w / 8, a), (x + 5 * w / 8, b), (x + 7 * w / 8, a), (x + w, y)]
        self.line(pts, 1.9)

    def arrow(self, x0, y0, x1, y1, w=1.2, h=4.0):
        self.line([(x0, y0), (x1, y1)], w)
        dx, dy = x1 - x0, y1 - y0
        n = math.hypot(dx, dy)
        dx, dy = dx / n, dy / n
        self.d.polygon([(px * S, py * S) for px, py in ((x1, y1), (x1 - h * dx - h * 0.5 * dy, y1 - h * dy + h * 0.5 * dx), (x1 - h * dx + h * 0.5 * dy, y1 - h * dy - h * 0.5 * dx))], fill=INK)


@lru_cache(None)
def aluminium():
    """Brushed along the panel: long fine streaks, no two rows alike."""
    rng = np.random.default_rng(16)
    w, h = G.W * S, G.H * S
    img = np.zeros((h, w), np.float32)
    for grainlen, amount in ((60, 3.4), (320, 4.2), (1500, 3.2)):
        n = max(4, w // grainlen + 3)
        coarse = rng.normal(0, 1, (h, n)).astype(np.float32)
        img += amount * np.asarray(Image.fromarray(coarse).resize((w, h), Image.BICUBIC))
    img = np.clip(img, -16, 16)
    base = np.array(G.ALU, np.float32)
    sheen = 6 * np.sin(np.linspace(0.3, 2.6, w, dtype=np.float32))[None, :]
    return Image.fromarray(np.clip(base[None, None, :] + (img + sheen)[:, :, None], 0, 255).astype(np.uint8), "RGB")


def shade(im, q, col, r, deep=0.0):
    """A key's face: lighter in the middle when it is lit from below, plain rubber otherwise."""
    x0, y0, x1, y1 = (int(v * S) for v in q)
    w, h = x1 - x0, y1 - y0
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    d = np.minimum(1, np.hypot((xx - w / 2) / (0.62 * w), (yy - h * 0.55) / (0.62 * h)))
    c = np.array(col, np.float32)
    hot = np.minimum(255, c * 0.55 + 255 * 0.45) if deep else c
    a = (hot[None, None, :] * (1 - d[:, :, None]) + c[None, None, :] * d[:, :, None]) * (1 - deep * 0.16 * (d[:, :, None] ** 3))
    face = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8), "RGB")
    im.paste(face, (x0, y0))


def key_face(p, name, q, kind):
    x0, y0, x1, y1 = q
    cx, cy = (x0 + x1) / 2.0, (y0 + y1) / 2.0
    lit = p.state != "rest"
    if kind == "black":
        rim = G.WHITE if not lit else G.GREEN if name == "play" else G.LED_RED if name == "rec" else G.WHITE
        p.rect((x0 - 4, y0 - 4, x1 + 4, y1 + 4), rim)
        p.rect((x0 + 4.5, y0 + 4.5, x1 - 4.5, y1 - 4.5), (12, 12, 13), 3)
        if name == "rec":
            p.dot(cx, cy, 10, G.WHITE if not lit else G.LED_RED)
        elif name == "stop":
            p.rect((cx - 9, cy - 9, cx + 9, cy + 9), G.WHITE)
        else:
            p.d.polygon([(v * S, u * S) for v, u in ((cx - 17, cy - 10), (cx - 17, cy + 10), (cx + 1, cy))], fill=rim)
            for dx in (6, 13):
                p.rect((cx + dx, cy - 9, cx + dx + 4, cy + 9), rim)
        return
    col = G.RUBBER if not lit else G.RED if p.state == "play" else G.PINK
    shade(p.im, (x0 - 4, y0 - 4, x1 + 4, y1 + 4), col, 0, 1.0 if lit else 0.0)
    ink = INK
    if kind == "step":
        k = int(name[1:]) - 1
        if k in G.BLACKS:
            p.rect((cx - 17, y0 + 11, cx + 17, y0 + 57), (20, 19, 20), 3)
            p.rect((cx - 16, y0 + 12, cx + 16, y0 + 13.4), (74, 72, 74))
            ink = G.WHITE if not lit else (255, 214, 214)
        p.text(cx, y0 + 28, str(k + 1), 25, ink)
    elif name in ("left", "right", "up", "down"):
        t = 6.5
        tri = {"left": ((t, -t), (t, t), (-t, 0)), "right": ((-t, -t), (-t, t), (t, 0)), "up": ((-t, t * 0.8), (t, t * 0.8), (0, -t)), "down": ((-t, -t * 0.8), (t, -t * 0.8), (0, t))}[name]
        p.d.polygon([((cx + a) * S, (cy + b) * S) for a, b in tri], fill=INK)
    elif name == "tap":
        p.text(cx, cy, "TAP", 24, INK, track=0.5)
    elif name == "shift":
        p.text(cx, cy, "Shift", 20, INK)
    elif kind == "tab":
        s = {"mute": "Mute", "kq": "Motion", "song": "Play Song"}.get(name)
        if s is None:
            s = (panel.SLANES if p.name == "SONG" else panel.LANES)[int(name[4:])]
        f = p.text(-900, 0, s, 20)                       # measured off the page
        p.text(cx, cy, s, 20, INK, squeeze=min(1.0, (x1 - x0 - 10) / f))


def header(p, tag):
    """The boxed name with one letter turned black, the blue line of words, our mark."""
    x0, y0, x1, y1 = 32, 16, 318, 44
    p.frame((x0, y0, x1, y1), 1.5)
    word, cell = "TRIBALZ", (x1 - x0) / 7.0
    p.rect((x0 + 3 * cell + 1, y0, x0 + 4 * cell + 1, y1), INK)
    for i, c in enumerate(word):
        p.text(x0 + (i + 0.5) * cell + (0.5 if i == 3 else 0), (y0 + y1) / 2.0, c, 28, G.WHITE if i == 3 else INK)
    p.text(326, 27.5, "A", 45, G.BLUE, at="l", slant=0.32)
    p.text(371, 37, "ANALOG GROOVE SYNTHESIZER", 17, G.BLUE, at="l", track=4.2, slant=0.18)
    p.text(1150, 33, tag, 23, INK, at="r")
    gc_mark.stamp(p.im, 1162 * S, int(13 * S), 92 * S, INK)


def step_row(p, functions=True):
    """Select, the bar lamps, the read-out, the sixteen keys and what is printed round them."""
    p.text(56, 447, "Select", 17)
    p.line([(80, 447), (91, 447)], 1.2)
    for i, x in enumerate((168, 184, 200, 216)):
        p.line([(x, 439), (x, 455)], 1.0)
        if i < 3:
            for y in (439, 455):
                for q in range(3):
                    p.dot(x + 6 + 2.6 * q, y, 0.7)
    p.rect(G.INFO, (10, 10, 11), 5)
    p.rect((95, 467.5, 1256, 471), INK)
    if functions:
        p.text(1062, 449, "KEYBOARD", 19, track=0.6)
        groups = [(0, 3, "PATTERN LENGTH"), (4, 6, "PATTERN SCALE / BEAT"), (7, 7, ""), (8, 11, "PART FUNCTION"), (12, 15, "PATTERN FUNCTION")]
        for a, b, t in groups:
            p.bar(G.step_x(a), 569, G.step_x(b) + G.KEY_W, 14, t, 15)
        words = ["1", "2", "3", "4", "x16", "x16", "x12", "Swing", "Move Data", "Copy Part", "Clear Motion", "Clear Part", "Paste Part", "Random Part", "Undo", "Reload Pattern"]
        for k, w in enumerate(words):
            cx = G.step_x(k) + G.KEY_W / 2.0
            if 4 <= k < 7:
                note(p, cx - 17, 593, k - 4)
                p.text(cx + 8, 593, w, 17)
                continue
            for i, t in enumerate(w.split()):
                p.text(cx, 593 + 14 * i, t, 17 if len(w.split()) == 1 else 16)
        p.text(55, 465, "Keyboard", 14.5)


def note(p, x, y, kind):
    """A sixteenth, a thirty-second, and an eighth with a 3 for triplets."""
    p.d.ellipse(((x - 4) * S, (y + 2.5) * S, (x + 2.4) * S, (y + 7.4) * S), fill=INK)
    p.line([(x + 1.8, y + 5), (x + 1.8, y - 8)], 1.3)
    for i in range((2, 3, 1)[kind]):
        p.line([(x + 1.8, y - 8 + 3.6 * i), (x + 6.4, y - 4.4 + 3.6 * i)], 1.6)
    if kind == 2:
        p.text(x + 9, y - 5, "3", 11)


def part_page(p):
    n = G.part_of(p.name)
    x0, y0, x1, y1 = G.BODY
    p.frame((x0, y0, x1, y1), 2)
    # the blue corner
    p.rect(G.BLUE_BOX, G.BLUE)
    p.rect(G.STRIP_BOX, G.STRIP)
    W = G.WHITE
    p.text(30, 67, "MASTER VOLUME", 15.5, W, at="l", squeeze=0.76)
    p.dots(*G.VOLUME, col=W)
    p.rect(G.WINDOW, (6, 5, 6), 6)
    for i, t in enumerate(("PATTERN", "SET")):
        p.text(65, 206 + 14 * i, t, 16, W, squeeze=0.92)
    p.text(G.PEAK[0] - 11, G.PEAK[1], "Peak", 16, W, at="r")
    p.text(G.BEAT[0] + 11, G.BEAT[1], "Beat", 16, W, at="l")
    top = G.MATRIX_Y - G.MATRIX_PITCH / 2.0
    for i in range(6):
        y = top + G.MATRIX_PITCH * i
        p.line([(116, y), (398, y)], 1.0, W)
    words = [["Pattern", "Tempo", "Gate Time", "Pitch", "Step Rec"], ["Song", "Position", "Pattern", "Repeats", "Pitch Ofs"],
             ["Metronome", "Tune", "Start", "Protect", "Follow"], ["Keys", "P1 ch", "P2 ch", "Velo", "Bend"]]
    for c, col in enumerate(words):
        for r, t in enumerate(col):
            p.text(G.MATRIX[c], G.MATRIX_Y + G.MATRIX_PITCH * r, t, 16.5, W, at="l", squeeze=0.93, bold=False)
    p.text(421, 263, "WRITE", 15.5, W, squeeze=0.95)
    for x, t in zip(G.MODE_X, ("PATTERN", "SONG", "GLOBAL", "MIDI")):
        p.text(x, 341, t, 15.5, W, squeeze=0.95)
    # the silver part
    p.rect((G.FILT_X - 2, 54, G.FILT_X + 2, 422), INK)
    p.rect((G.AMP_X - 2, 54, G.AMP_X + 2, 422), INK)
    p.rect((446, 52, 449, 424), INK)
    p.bar(454, 58, 796, 19, "OSCILLATOR", 18)
    p.bar(808, 58, 950, 19, "FILTER", 18)
    p.bar(962, 58, 1256, 19, "AMP", 18)
    names = {"porta": "Portamento", "bal": "OSC Balance", "ofs": "OSC2 Pitch Ofs", "fine": "OSC2 Fine", "cut": "Cutoff", "res": "Resonance", "eg": "EG Int", "dec": "Decay",
             "lev": "Level", "drv": "Drive", "dep": "Depth", "time": "Time"}
    for pid, (x, y, _) in G.part_knobs(n).items():
        if pid == "volume":
            continue
        k = pid[3:]
        p.dots(x, y, zero=k in ("fine", "eg"))
        if k in ("fine", "eg"):
            p.text(x, y - G.RING, "0", 15)
        w = p.text(-900, 0, names[k], 17.5)
        p.text(x, y + 40, names[k], 17.5, squeeze=min(1.0, 94.0 / w))
        if k == "bal":
            p.text(x - 24, y + 28, "1", 14, at="r")
            p.text(x + 24, y + 28, "2", 14, at="l")
        if k == "eg":
            p.line([(x - 44, y + 20), (x - 44, y + 30), (x - 38, y + 22), (x - 28, y + 20)], 1.2)
            p.line([(x + 44, y + 30), (x + 44, y + 20), (x + 38, y + 28), (x + 28, y + 30)], 1.2)
    A, B = G.OSC_A, G.OSC_B
    p.text(A + 29, 143, "OSC1", 17.5)
    p.text(B + 29, 143, "OSC2", 17.5)
    for i, (x, y) in enumerate(G.PART_LEDS["osc1"][:3]):
        p.wave(x + 11, y, i)
    p.text(645, 156, "Noise", 16, at="l", squeeze=0.8)
    for i, (x, y) in enumerate(G.PART_LEDS["osc2"]):
        p.wave(x + 11, y, i)
    p.bar(560, 197, 668, 22, "", 16)
    p.text(584, 208, "Original Value", 16.5, W, at="l", squeeze=0.80)
    p.text(B + 29, 233, "OSC Mod", 17.5)
    for (x, y), t in zip(G.PART_LEDS["mod"], ("Ring", "Sync", "Deci")):
        p.text(x + 10, y, t, 16.5, at="l", squeeze=0.92)
    p.groove(560, 253, 794)
    p.text(A + 29, 321, "Part Mute", 17.5, squeeze=0.95)
    for (x, y), t in zip(G.PART_LEDS["part"], ("P 1", "P 2")):
        p.text(x + 10, y, t, 16.5, at="l")
    p.text(B + 29, 321, "Motion Seq", 17.5, squeeze=0.95)
    p.text(760, 279, "Smooth", 16, at="l", squeeze=0.70)
    p.text(760, 301, "Hold", 16, at="l", squeeze=0.94)
    p.groove(560, 340, 794)
    diagram(p)
    # AMP and EFFECT
    p.text(1160, 177, "Distortion", 17.5)
    p.line([(1206, 157), (1212, 157), (1219, 135), (1229, 135), (1236, 157), (1242, 157)], 1.8)
    p.groove(960, 247, 1258)
    p.bar(1078, 254, 1256, 19, "EFFECT", 18)
    p.text(1160, 333, "Type Select", 17.5)
    for (x, y), t in zip(G.PART_LEDS["fx"], ("Tempo Delay", "Chorus / Flanger")):
        p.text(x + 12, y, t, 17, at="l")
    # under the strip: what TAP and its neighbour also do
    p.text(332, 436, "Rest", 15.5)
    p.text(406, 436, "Transpose / Tie", 15.5, squeeze=0.92)


def diagram(p):
    """The way the signal goes."""
    y = 398

    def block(x0, x1, yy, t):
        p.frame((x0, yy - 9, x1, yy + 9), 1.2)
        p.text((x0 + x1) / 2.0, yy, t, 13.5, squeeze=0.92)
    block(570, 608, y, "OSC1")
    block(570, 608, 362, "OSC2")
    p.arrow(589, y - 9, 589, 372)
    p.text(584, 381, "Mod", 12.5, at="r")
    p.line([(608, 362), (618, 362), (618, y - 5)], 1.2)
    p.arrow(618, y - 9, 618, y - 1)
    p.arrow(608, y, 627, y)
    block(628, 664, y, "Filter")
    p.arrow(664, y, 675, y)
    p.line([(676, y - 17), (676, y + 17), (712, y), (676, y - 17)], 1.3)
    p.text(688, y, "Amp", 12.5, squeeze=0.9)
    p.arrow(712, y, 723, y)
    block(724, 762, y, "Effect")
    p.arrow(762, y, 772, y)
    p.text(783, y, "Out", 13)


def fader_page(p):
    song = p.name == "SONG"
    p.frame((18, 52, G.W - 18, 424), 2)
    if song:
        p.text(55, G.LANE_T1 + 22, "Show", 18)
    else:
        p.text(55, G.LANE_T1 + 22, "Step", 18)
        p.text(55, G.LANE_T2 + 14, "Motion", 18)
        p.text(55, G.LANE_T2 + 31, "of", 16)
        x, y = G.LAST_KNOB
        p.dots(x, y, 25, size=1.5)
        p.text(744, 69, "Last Step", 17, at="l")
        for (lx, ly), t in zip(G.STEPS_LEDS["mot"], ("Smooth", "Trig Hold")):
            p.text(lx + 12, ly, t, 17, at="l")
        p.text(1176, 82, "Part %d" % G.part_of(p.name), 18, at="r")
    for g in G.fader_frames(p.name):
        p.rect(g, (28, 29, 31), 6)
    for k in range(16):
        x, y, w, h = G.fader_track(p.name, k)
        cx = x + w / 2.0
        for i in range(9):
            yy = y + G.CAP_H / 2.0 + (h - G.CAP_H) * i / 8.0
            long = i % 4 == 0
            for s in (-1, 1):
                p.line([(cx + s * 9, yy), (cx + s * (22 if long else 16), yy)], 1.2, (170, 171, 174) if long else (112, 113, 117))
        p.rect((cx - 4, y + 6, cx + 4, y + h - 6), (4, 4, 5), 4)
        p.rect(G.fader_window(p.name, k), (6, 5, 6), 4)
    top = G.fader_top(p.name) + G.VALUE_H + 8 + G.CAP_H / 2.0
    bot = G.FADER_B - 6 - G.CAP_H / 2.0
    p.text(55, top, "Max", 16)
    p.text(55, bot, "Min", 16)
    p.line([(55, top + 14), (55, bot - 14)], 1.2)
    p.d.polygon([(v * S, u * S) for v, u in ((55, top + 9), (51, top + 18), (59, top + 18))], fill=INK)
    if song:
        p.text(1062, 449, "PLACES IN THE SONG", 19, track=0.6)
        p.bar(95, 569, 1252, 14, "", 15)
        p.text(674, 594, "Each place plays a pattern a number of times, up to End.  Tap a key to choose where PLAY begins.", 18.5)
        p.text(55, 517, "Place", 18)


def mod_page(p):
    for c in range(4):
        q = G.mod_box(c)
        p.frame(q, 2)
        p.bar(q[0] + 5, q[1] + 5, q[2] - 5, 21, G.MOD_TITLES[c], 19)
        for r in range(4):
            x, y = G.mod_knob(c, r)
            nm = G.MOD_NAMES[c % 2][r]
            p.dots(x, y, zero=(c % 2 == 0 and r == 1) or (c % 2 == 1 and r == 3))
            if (c % 2 == 0 and r == 1) or (c % 2 == 1 and r == 3):
                p.text(x, y - G.RING, "0", 15)
            p.text(x + 52, y - 22, nm, 20, at="l")
            if r < 3:
                yy = (G.MOD_Y[r] + G.MOD_Y[r + 1]) / 2.0 + 3
                p.groove(q[0] + 12, yy, q[2] - 12)
    for name, (q, _) in G.mod_keys().items():
        for i, t in enumerate(("Tempo", "Sync") if name.endswith("sync") else ("Restart", "by note")):
            p.text((q[0] + q[2]) / 2.0, q[3] + 13 + 15 * i, t, 16.5)


def paint(name, state):
    p = Page(name, state)
    if name.startswith("PART"):
        part_page(p)
    elif name == "MOD":
        mod_page(p)
    else:
        fader_page(p)
    header(p, {"MOD": "LFO & AMP", "SONG": "SONG"}.get(name, "PART %d" % G.part_of(name)))
    if name != "MOD":
        step_row(p, name != "SONG")
    if state != "panel":
        for k, (q, kind) in G.keys(name).items():
            key_face(p, k, q, kind)
    return p.im


if __name__ == "__main__":
    from concurrent.futures import ProcessPoolExecutor
    OUT.mkdir(exist_ok=True)
    only = sys.argv[1:] or G.PAGES
    jobs = [(n, s) for n in only for s in ("panel",) + STATES]
    with ProcessPoolExecutor(6) as pool:
        for (n, s), im in zip(jobs, pool.map(paint, *zip(*jobs))):
            im.save(OUT / ("print_%s_%s.png" % (G.slug(n), s)))
    print("print: %d pictures" % len(jobs))
