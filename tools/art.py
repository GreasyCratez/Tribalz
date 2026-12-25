"""Tribalz's drawn parts (Pillow only): the red digits, the knobs' white wedge, and the tile's background."""
import math
from functools import lru_cache
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter, ImageFont

import panel
import panel_geom as G

HERE = Path(__file__).resolve().parent
SEGS = {" ": "", "0": "abcdef", "1": "bc", "2": "abged", "3": "abgcd", "4": "fgbc", "5": "afgcd", "6": "afgedc", "7": "abc", "8": "abcdefg", "9": "abcdfg",
        "A": "abcefg", "b": "cdefg", "C": "adef", "d": "bcdeg", "E": "adefg", "F": "aefg", "G": "acdef", "H": "bcefg", "i": "c", "J": "bcde", "L": "def",
        "n": "ceg", "o": "cdeg", "P": "abefg", "r": "eg", "S": "acdfg", "t": "defg", "U": "bcdef", "u": "cde", "y": "bcdfg", "-": "g", "=": "dg"}


@lru_cache(None)
def font(size):
    return ImageFont.truetype(str(HERE / "fonts" / "TitilliumWeb-Bold.ttf"), size)


def strip(frames):
    w, h = frames[0].size
    im = Image.new("RGBA", (w, h * len(frames)))
    for i, f in enumerate(frames):
        im.paste(f, (0, i * h))
    return im


def digit(ch, dot):
    """One leaning seven-segment digit: the segments that are off just show, the lit ones glow."""
    s = 6
    w, h = G.DIGIT[0] * s, G.DIGIT[1] * s
    x0, x1, y0, y1 = 9 * s, 33 * s, 9 * s, 53 * s
    ym, t, gap = (y0 + y1) / 2.0, 5.4 * s, 0.9 * s
    lean = lambda x, y: (x + (y1 - y) * 0.14 - 1.5 * s, y)

    def bar(ax, ay, bx, by):
        if ay == by:
            a, b = ax + gap, bx - gap
            q = [(a, ay), (a + t / 2, ay - t / 2), (b - t / 2, ay - t / 2), (b, ay), (b - t / 2, ay + t / 2), (a + t / 2, ay + t / 2)]
        else:
            a, b = ay + gap, by - gap
            q = [(ax, a), (ax + t / 2, a + t / 2), (ax + t / 2, b - t / 2), (ax, b), (ax - t / 2, b - t / 2), (ax - t / 2, a + t / 2)]
        return [lean(*p) for p in q]
    shape = {"a": bar(x0, y0, x1, y0), "b": bar(x1, y0, x1, ym), "c": bar(x1, ym, x1, y1), "d": bar(x0, y1, x1, y1), "e": bar(x0, ym, x0, y1),
             "f": bar(x0, y0, x0, ym), "g": bar(x0, ym, x1, ym)}
    px, py = lean(x1 + 7.5 * s, y1)
    pt = (px - 2.9 * s, py - 2.9 * s, px + 2.9 * s, py + 2.9 * s)
    im = Image.new("RGBA", (w, h))
    d = ImageDraw.Draw(im)
    for k, q in shape.items():
        d.polygon(q, fill=(70, 12, 18, 60))
    lit = Image.new("L", (w, h))
    d = ImageDraw.Draw(lit)
    for k in SEGS[ch]:
        d.polygon(shape[k], fill=255)
    if dot:
        d.ellipse(pt, fill=255)
    halo = lit.filter(ImageFilter.GaussianBlur(3.2 * s)).point(lambda v: int(v * 0.55))
    im = Image.alpha_composite(im, Image.merge("RGBA", [Image.new("L", (w, h), v) for v in (255, 20, 44)] + [halo]))
    im = Image.alpha_composite(im, Image.merge("RGBA", [Image.new("L", (w, h), v) for v in (255, 38, 58)] + [lit]))
    core = lit.filter(ImageFilter.GaussianBlur(1.3 * s)).point(lambda v: max(0, v - 215) * 5)
    im = Image.alpha_composite(im, Image.merge("RGBA", [Image.new("L", (w, h), v) for v in (255, 118, 118)] + [core]))
    return im.resize(G.DIGIT, Image.LANCZOS)


def digit_strip():
    out = [digit(c, False) for c in panel.SEG_CHARS] + [digit(c, True) for c in panel.SEG_DOTS]
    assert len(out) == panel.SEG_FRAMES
    return strip(out)


def seg_index(c, dot=False):
    return len(panel.SEG_CHARS) + panel.SEG_DOTS.index(c) if dot else panel.SEG_CHARS.index(c)


def wedge_strip(box, k, frames):
    """The white wedge on a knob's top, in the plates' own tilt: round at the middle, narrower at the rim."""
    s = 6
    c = box * s / 2.0
    R, H = G.KNOB_R * G.PPU * k, G.KNOB_H * G.PPU * k
    out = []
    for f in range(frames):
        a = math.radians(-G.SWEEP / 2.0 + G.SWEEP * f / (frames - 1.0))

        def at(r, off):
            z = H if r < 0.77 * R else H * (1 - 0.14 * (r - 0.77 * R) / (0.115 * R))
            return (c + s * (r * math.sin(a) + off * math.cos(a)), c + s * (-(r * math.cos(a) - off * math.sin(a)) * G.CT - z * G.ST))

        def wedge(grow):
            w0, w1 = 0.150 * R + grow, 0.098 * R + grow
            tip = 0.885 * R + grow
            pts = [at(-w0 * math.cos(q) * 1.0, w0 * math.sin(q)) for q in (math.radians(v) for v in range(-90, 91, 10))]
            pts += [at(0.77 * R, w1 + 0.006 * R), at(tip, w1), at(tip, -w1), at(0.77 * R, -w1 - 0.006 * R)]
            return pts
        im = Image.new("RGBA", (box * s, box * s), (0, 0, 0, 0))
        m = Image.new("L", im.size)
        ImageDraw.Draw(m).polygon([(x, y + 0.7 * s) for x, y in wedge(0.9)], fill=190)
        im.putalpha(m.filter(ImageFilter.GaussianBlur(0.7 * s)))
        ImageDraw.Draw(im).polygon(wedge(0), fill=(244, 245, 244, 255))
        out.append(im.resize((box, box), Image.LANCZOS))
    return strip(out)


def tile_art(rest, lit, play):
    """Background of the Sounds mode tile, 3 x its size: the blue corner over a row of step keys, some of them on."""
    w, h = 810, 330
    im = Image.new("RGB", (w, h), G.BLUE)
    d = ImageDraw.Draw(im)
    for y in range(h):
        t = y / float(h)
        d.line((0, y, w, y), fill=tuple(int(v * (1.12 - 0.35 * t)) for v in (6, 44, 190)))
    top = 246
    y0, y1 = G.KEY_T - 6, G.KEY_B + 8
    x0 = int(G.step_x(0)) - 3
    for k in range(12):
        src = play if k == 6 else lit if k in (0, 3, 5, 8, 9, 11) else rest
        a, b = int(round(G.step_x(k) - 3)), int(round(G.step_x(k + 1) - 3))
        im.paste(src.convert("RGB").crop((a, y0, b, y1)), (a - x0 - 30, top + 8))
    d = ImageDraw.Draw(im)
    d.rectangle((0, top, w, top + 9), fill=(6, 6, 7))
    return im
