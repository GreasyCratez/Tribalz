"""The factory patterns: python tools/bank.py [--no-level]   writes src/tb_factory.h

A pattern is a name, its sound (only what differs from the panel's defaults) and two tracks of steps. A step is a word:

    C2        a note, 3/4 of a step long          .         a rest
    C2!       accented (!! harder)                C2~       slides into this note
    C2:2      gate 2 steps (1/4 .. 64)            C2*3      a roll of 3        C2%50   plays half the time

A track of 16 words with "x4" repeats four times; "|" is only for the eye. Motion: knob -> list of 0..127 or None.
Every pattern here is our own; none is taken from a record or from another machine's memory.
"""
import json
import math
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import panel  # noqa: E402

root = Path(__file__).resolve().parents[1]
LEVELS = root / "tools/bank_levels.json"
NOTE = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}
KNOB = [k[0] for k in panel.KNOBS]
SMOOTH, TRIG = 1, 2
SAW, SQR, TRI, NOISE = 0, 1, 2, 3
RING, SYNC, DECI = 1, 2, 3
PATTERNS = []


def step(word):
    if word == ".":
        return 48 << 1 | 2 << 8 | 10 << 20
    m = re.fullmatch(r"([A-G])([#b]?)(-?\d)((?:!|~|:[\d./]+|\*\d|%\d+)*)", word)
    assert m, word
    n = NOTE[m[1]] + {"": 0, "#": 1, "b": -1}[m[2]] + 12 * (int(m[3]) + 1)
    get = lambda sign, default: (re.findall(re.escape(sign) + r"([\d./]+)", m[4]) or [default])[0]
    return (1 | n << 1 | panel.GATES.index(get(":", "3/4")) << 8 | (0, 9, 15)[m[4].count("!")] << 12 | (1 if "~" in m[4] else 0) << 16 |
            panel.ROLLS.index(get("*", "1")) << 17 | (int(get("%", "100")) // 10) << 20)


def track(text):
    out = []
    for line in text.strip().splitlines():
        words, times = line.replace("|", " ").split(), 1
        if words and re.fullmatch(r"x\d", words[-1]):
            times = int(words.pop()[1])
        assert len(words) % 16 == 0 or len(words) < 16, line
        out += words * times
    assert len(out) <= 64, len(out)
    return [step(w) for w in out]


def ramp(a, b, n):
    return [int(round(a + (b - a) * i / (n - 1))) for i in range(n)]


def wave(a, b, n, turns=1.0):
    return [int(round((a + b) / 2 - (b - a) / 2 * math.cos(2 * math.pi * turns * i / n))) for i in range(n)]


def pattern(name, one, two, p1=None, p2=None, m1=None, m2=None, **both):
    """one, two: the sounds of the parts; p1, p2: their steps; m1, m2: (motion, {knob: values})"""
    sound = dict(both)
    for pre, d in (("p1_", one), ("p2_", two)):
        sound.update({pre + k: v for k, v in d.items()})
    steps, moves = [], []
    for part, (text, mo) in enumerate(((p1, m1), (p2, m2))):
        t = track(text) if text else []
        if t:
            sound.setdefault("p%d_len" % (part + 1), len(t))
        steps += [(part, i, v) for i, v in enumerate(t) if v & 1]
        if mo:
            sound["p%d_mot" % (part + 1)] = mo[0]
            for k, v in mo[1].items():
                v = (list(v) * 64)[:64] if len(v) < 64 else v
                moves.append((part, KNOB.index(k), [0 if x is None else 1 + max(0, min(127, int(x))) for x in v]))
    for k, v in sound.items():
        q = panel.params[panel.ID[k]]
        assert q["group"] == "sound" and q["lo"] <= v <= q["hi"], (name, k, v)
    PATTERNS.append(dict(name=name, sound=sound, steps=steps, moves=moves))


# --------------------------------------------------------------------------------------------------------------------------------
# A bank: grooves that show the machine
pattern("Blue Drum Circle",
        dict(osc1=SQR, osc2=SAW, bal=-10, ofs=-12, fine=5, cut=36, res=62, eg=48, dec=33, dist=1, drv=34, rel=14),
        dict(osc1=SAW, osc2=SQR, ofs=12, fine=-7, cut=52, res=38, eg=32, dec=30, lev=66, dep=38, time=67, pan=16),
        "C2! . C2 C2 . C3~ . C2 | Eb2! . C2 . G1 Bb1 C2~ .  x3\nC2! . C2 C2 . C3~ . C2 | Eb2! . F2 . G2 Bb2 C3*3 .",
        ". . . G4 . . Eb4 . | . F4! . . Eb4 . C4 .  x2\n. . . G4 . . Bb4 . | . C5! . . Bb4 . G4 .\n. . . G4 . . Eb4 . | . F4! . D4 Eb4:2 . . .",
        m1=(SMOOTH, dict(cut=wave(40, 72, 64))), swing=54)
pattern("Rubber Room",
        dict(osc1=SAW, osc2=SAW, bal=-100, cut=30, res=84, eg=58, dec=38, dist=1, drv=26, porta=8, acc=85),
        dict(osc1=SQR, mod=RING, ofs=19, cut=66, res=20, eg=20, dec=25, lev=58, dep=52, time=73),
        "A1 A1 A2! A1~ C2 . A1 G2~! | A2 A1 . A1 Bb1! A1~ E2 G1\nA1 A1 A2! A1~ C2 . A1 G2~! | A2 A1 . A1 Bb1! E2~ A2~ G2\n"
        "A1 A1 A2! A1~ C2 . A1 G2~! | A2 A1 . A1 Bb1! A1~ E2 G1\nA1 A1 A2!*2 A1~ C2 . A1 G2~! | A2 A3~! . A1 Bb1! C2~ E2 G1",
        ". . . . E4! . . . | . . . . E4! . . A4%50  x4",
        m1=(SMOOTH, dict(cut=ramp(28, 74, 64), res=wave(90, 116, 64, 2))))
pattern("Second Line Sync",
        dict(osc1=SAW, osc2=SAW, mod=SYNC, bal=100, ofs=7, cut=58, res=24, eg=26, dec=42, dist=1, drv=30),
        dict(osc1=TRI, osc2=SQR, ofs=0, cut=40, res=30, eg=44, dec=48, lev=74, dep=26, time=60),
        "D2 . D2 . F2! . D2 D2 | . C2 D2~ . A1! . C2 .  x4",
        "D4:4 . . . . . F4 E4 | . . C4:3 . . . A3 .\nD4:4 . . . . . A4 G4 | . . F4:3 . . . E4 .",
        m1=(SMOOTH, dict(ofs=wave(30, 100, 32))))
pattern("Porch Light Trance",
        dict(osc1=SAW, osc2=SAW, fine=9, ofs=-12, cut=44, res=22, eg=36, dec=34, lev=80),
        dict(osc1=SAW, osc2=SAW, fine=-11, ofs=12, cut=56, res=30, eg=34, dec=44, lev=70, dep=46, time=67, rel=30),
        ". . F1 F1 . . F1 F1 | . . F1 F1 . . F1 F1\n. . Db2 Db2 . . Db2 Db2 | . . Db2 Db2 . . Db2 Db2\n"
        ". . Ab1 Ab1 . . Ab1 Ab1 | . . Ab1 Ab1 . . Ab1 Ab1\n. . Eb2 Eb2 . . Eb2 Eb2 | . . Eb2 Eb2 . . G1 G1",
        "F4! C5 Ab4 F5! C5 Ab4 F4! C5 | Ab4 F5! C5 Ab4 F4! C5 G4 Ab4\nF4! Db5 Ab4 F5! Db5 Ab4 F4! Db5 | Ab4 F5! Db5 Ab4 F4! Db5 Bb4 Ab4\n"
        "Eb4! C5 Ab4 Eb5! C5 Ab4 Eb4! C5 | Ab4 Eb5! C5 Ab4 Eb4! C5 Bb4 Ab4\nEb4! Bb4 G4 Eb5! Bb4 G4 Eb4! Bb4 | G4 Eb5! Bb4 G4 G4! Bb4 C5 G4",
        m2=(SMOOTH, dict(cut=ramp(48, 96, 64))))
pattern("Tin Roof Electro",
        dict(osc1=SQR, osc2=SQR, ofs=-12, bal=20, cut=38, res=34, eg=50, dec=28, drv=48, dist=1),
        dict(osc1=NOISE, osc2=SAW, mod=DECI, bal=100, ofs=24, cut=78, res=30, eg=-20, dec=20, lev=52, dep=30, time=47),
        "E1! . . E1 . . G1 . | . E1 . D1 . . E2~ .\nE1! . . E1 . . G1 . | . E1 . B1 A1 G1 E1 .",
        ". . . . E4! . . E4*2 | . . . . E4! . E5%60 .  x2", swing=56)
pattern("Slow Honey",
        dict(osc1=TRI, osc2=SAW, bal=-20, ofs=0, cut=34, res=40, eg=38, dec=56, porta=22, rel=22),
        dict(osc1=SAW, osc2=SQR, ofs=0, fine=8, cut=46, res=34, eg=28, dec=62, lev=70, dep=40, time=26, fx=1, rel=46, att=22),
        "G1:3 . . . . Bb1 C2~:2 . | . . D2 . F2~:2 . D2 .\nEb2:3 . . . . D2 C2~:2 . | . . Bb1 . F1:2 . F#1 .",
        "D4:6 . . . . . . . | F4:4 . . . . . . .\nG4:6 . . . . . . . | A4~:4 . . . Bb4 . A4 .", swing=60)
pattern("Glass Hammer",
        dict(osc1=SQR, mod=RING, ofs=14, bal=60, cut=60, res=24, eg=30, dec=30, lev=70, dep=34, time=53),
        dict(osc1=SAW, osc2=SAW, ofs=-12, cut=32, res=30, eg=42, dec=36, dist=1, drv=22),
        "C4! . G4 . . C4 . Eb4 | . . C4! . G4*2 . F4 .  x2",
        "C2! . . C2 . C2 . . | Ab1! . . Ab1 . Bb1 . C2~  x2",
        m1=(TRIG, dict(ofs=[60, 60, 71, 60, 60, 47, 60, 82, 60, 60, 38, 60, 71, 60, 94, 60])))
pattern("Three Against Two",
        dict(osc1=SAW, osc2=SQR, ofs=0, cut=38, res=50, eg=46, dec=32, len=12, dist=1, drv=20),
        dict(osc1=SQR, osc2=SQR, ofs=7, cut=50, res=32, eg=34, dec=26, lev=64, dep=44, time=60, pan=-14),
        "A1! . A1 C2 . A1 E2! . D2 C2~ . G1",
        "A4 . . E4! . . C5 . | . A4 . . G4! . E4 .")
pattern("Night Bus",
        dict(osc1=SAW, osc2=SAW, ofs=0, fine=14, cut=30, res=20, eg=24, dec=60, porta=12, lev=84, drv=30, dist=1),
        dict(osc1=TRI, osc2=TRI, ofs=12, cut=62, res=12, eg=18, dec=40, lev=66, dep=54, time=67, rel=34),
        "F1:3 . . . F1 . Ab1 . | . . F1:2 . C2~ . Bb1 .\nDb1:3 . . . Db1 . F1 . | . . Eb1:2 . G1~ . Ab1 .",
        ". . C5 . . . Ab4 . | . . . G4 . F4 . .\n. . C5 . . . Db5 . | . . . C5 . Ab4 . Bb4",
        m1=(SMOOTH, dict(cut=wave(34, 58, 32))))
pattern("Jackhammer Ballet",
        dict(osc1=SQR, osc2=SAW, mod=SYNC, bal=80, ofs=17, cut=54, res=40, eg=44, dec=24, dist=1, drv=56, lev=70),
        dict(osc1=SAW, osc2=SAW, bal=-100, cut=48, res=70, eg=-34, dec=28, lev=62, dep=30, time=60),
        "D1!! . D1 . D1! . D1 D1*2 | D1!! . D1 F1 D1! . C1 D1*3  x2",
        ". D3 . D3 . D3 . F3 | . D3 . D3 . C3 . A3!~  x2")
pattern("Kite String",
        dict(osc1=TRI, osc2=SAW, ofs=12, bal=-30, cut=52, res=26, eg=30, dec=36, lev=72, dep=36, time=67),
        dict(osc1=SAW, osc2=SQR, ofs=-12, cut=36, res=28, eg=30, dec=40),
        "E4 G4 B4 D5 . B4 G4 . | E4 G4 A4 C5 . A4 F#4 .\nE4 G4 B4 E5 . D5 B4 . | A4 C5 E5 D5 . B4 A4 F#4",
        "E2:2 . . . . . E2 . | C2:2 . . . . . D2 .\nE2:2 . . . . . G2 . | A1:2 . . . B1:2 . . .", swing=52)
pattern("Low Tide Dub",
        dict(osc1=TRI, osc2=SQR, bal=-50, ofs=0, cut=28, res=26, eg=26, dec=44, lev=88, rel=16),
        dict(osc1=SAW, osc2=SAW, ofs=7, fine=4, cut=48, res=36, eg=24, dec=26, lev=60, dep=70, time=73),
        "A1! . . . A1 . C2 . | . . E1:2 . . . G1 .\nA1! . . . A1 . C2 . | . D2 . C2 . . G1 .",
        ". . . . A3! . . . | . . . . . . . .\n. . . . A3! . . . | . . A3 . . . . .", swing=58)
pattern("Arcade Ghost",
        dict(osc1=SQR, osc2=SQR, ofs=12, bal=-40, cut=72, res=10, eg=10, dec=30, lev=60, dep=30, time=60),
        dict(osc1=SQR, osc2=TRI, ofs=0, cut=42, res=16, eg=20, dec=26, lev=78),
        "C5 E5 G5 B5 A5! . G5 . | E5 . D5 E5 . C5 . .\nA4 C5 E5 G5 F5! . E5 . | D5*3 . G5 . B4*3 . D5 .",
        "C2 . C3 C2 . C3 C2 . | A1 . A2 A1 . A2 A1 .\nF1 . F2 F1 . F2 F1 . | G1 . G2 G1 . G2 B1 .")
pattern("Copper Wire",
        dict(osc1=SAW, osc2=SAW, bal=100, mod=DECI, ofs=4, cut=56, res=34, eg=26, dec=32, dist=1, drv=22, lev=72),
        dict(osc1=SAW, osc2=SQR, ofs=-12, cut=34, res=44, eg=44, dec=30),
        "G2! . G3 . . G2 Bb2 . | F3~ . G2! . . D3 . C3  x4",
        ". . G1! . . . G1 . | . . G1! . Bb1 . . F1  x4",
        m1=(SMOOTH, dict(ofs=wave(24, 104, 64, 2), cut=wave(60, 90, 64))))
pattern("Sunday Organ Lie",
        dict(osc1=SQR, osc2=TRI, ofs=12, bal=10, cut=60, res=6, eg=6, dec=40, lev=66, fx=1, dep=36, time=28, rel=20),
        dict(osc1=TRI, osc2=TRI, ofs=0, bal=0, cut=38, res=10, eg=16, dec=40, lev=88),
        "C4 . . E4 . . G4 . | A4 . G4 . E4 . D4 .\nF4 . . A4 . . C5 . | B4 . A4 . G4 . D4 .",
        "C2 . . . G2 . . . | A1 . . . E2 . . .\nF1 . . . C2 . . . | G1 . . . D2 . B1 .", swing=62)
pattern("Panel Beater",
        dict(osc1=SAW, osc2=SQR, ofs=-12, cut=42, res=74, eg=62, dec=20, dist=1, drv=62, lev=68, acc=90),
        dict(osc1=NOISE, bal=-100, cut=74, res=46, eg=40, dec=12, lev=46, dep=18, time=33),
        "C2!! C2 C3 C2 . C2! Eb3 C2 | C2!! C2 . C2 Bb2~ C2! C3*2 Gb2  x4",
        ". . C4! . . . C4! . | . . C4! . . C4%50 C4!*2 .  x4",
        m1=(TRIG, dict(cut=[70, 44, 92, 50, 44, 60, 104, 44, 76, 48, 44, 56, 98, 40, 110, 64])))
# b bank: darker, slower, stranger
pattern("Velvet Undertow",
        dict(osc1=SAW, osc2=SAW, ofs=0, fine=18, cut=28, res=30, eg=20, dec=66, porta=16, lev=84, dist=1, drv=36, fx=1, dep=14, time=8),
        dict(osc1=TRI, osc2=SAW, ofs=12, cut=46, res=40, eg=30, dec=50, lev=62, dep=50, time=73, rel=40),
        "D1:4 . . . . . . D1 | F1~:3 . . . E1 . C1 .\nD1:4 . . . . . . D1 | Bb1~:3 . . . A1 . F1 .",
        ". . . . D4:2 . F4 . | . . A4:2 . . . G4 .\n. . . . D4:2 . F4 . | . . E4:4 . . . . .")
pattern("Cutlery Drawer",
        dict(osc1=SQR, osc2=SQR, mod=RING, ofs=31, bal=100, cut=76, res=20, eg=-14, dec=18, lev=54, dep=36, time=40),
        dict(osc1=SQR, osc2=SAW, ofs=-12, cut=36, res=52, eg=50, dec=24, dist=1, drv=28),
        "A4! . C5 A4 . E5! . A4 | D5*2 . A4! . G5 . C5%60 A4  x4",
        "A1! . . A1 . . A1! C2 | . . D2! . . E2 . G1  x4",
        m1=(TRIG, dict(ofs=[40, 80, 66, 98, 52, 110, 40, 74, 90, 60, 120, 48, 70, 101, 56, 84])))
pattern("Moth Choir",
        dict(osc1=SAW, osc2=SAW, ofs=7, fine=10, cut=44, res=20, eg=14, dec=70, att=46, rel=58, lev=66, fx=1, dep=44, time=6),
        dict(osc1=TRI, osc2=TRI, ofs=0, cut=36, res=14, eg=16, dec=50, lev=84, rel=30),
        "A3:12 . . . . . . . | . . . . C4~:4 . . .\nG3:12 . . . . . . . | . . . . E4~:4 . . .\nF3:12 . . . . . . . | . . . . A3~:4 . . .\nE3:12 . . . . . . . | . . . . G3~:4 . . .",
        "A1:4 . . . . . . . | A1:2 . . . . . E2 .\nC2:4 . . . . . . . | C2:2 . . . . . G1 .\nF1:4 . . . . . . . | F1:2 . . . . . C2 .\nE1:4 . . . . . . . | E1:2 . . . B1:2 . . .",
        m1=(SMOOTH, dict(cut=wave(44, 82, 64, 2))))
pattern("Concrete Swing",
        dict(osc1=SQR, osc2=SAW, ofs=-12, cut=40, res=46, eg=46, dec=26, dist=1, drv=40, lev=74),
        dict(osc1=SAW, osc2=SAW, ofs=3, fine=0, cut=50, res=22, eg=26, dec=22, lev=62, dep=28, time=67),
        "F1! . . F1 . Ab1 . F1 | . . Bb1! . F1 . Eb1 .  x4",
        ". . F3! . . . . F3 | . . . . F3! . . .\n. . F3! . . . . F3 | . . Eb3 . F3! . Ab3%50 .", swing=64)
pattern("Wet Pavement",
        dict(osc1=SAW, osc2=SQR, ofs=12, cut=40, res=60, eg=36, dec=36, lev=64, dep=60, time=67, pan=-18),
        dict(osc1=SAW, osc2=SAW, ofs=0, fine=8, cut=34, res=18, eg=24, dec=48, lev=80),
        "E3 . . B3 . . E4 . | D4 . . B3 . . G3 .\nE3 . . B3 . . F#4 . | E4 . . B3 . A3 . .",
        "E1:3 . . . . . . E1 | . . . . D1 . B0 .\nC1:3 . . . . . . C1 | . . D1:2 . . . . .",
        m1=(SMOOTH, dict(cut=wave(36, 84, 32), res=wave(60, 90, 32, 2))))
pattern("Hook and Ladder",
        dict(osc1=SAW, osc2=SAW, bal=-100, cut=26, res=88, eg=66, dec=34, porta=6, acc=95, lev=76),
        dict(osc1=SQR, bal=-100, cut=30, res=82, eg=56, dec=28, lev=62, dep=24, time=60, acc=80),
        "C2 C3!~ C2 . Eb2 C2! . C2 | Gb2~ F2 C2! . C3 Bb1~ C2 .  x4",
        ". . C3! . G3~ . . C3 | . Eb3! . C3 . . Bb3~! C4  x4",
        m1=(SMOOTH, dict(cut=wave(24, 66, 64))), m2=(SMOOTH, dict(cut=wave(70, 30, 64), dec=wave(20, 60, 64, 3))))
pattern("Triplet Trouble",
        dict(osc1=SAW, osc2=SQR, ofs=-12, cut=38, res=48, eg=44, dec=30, dist=1, drv=24),
        dict(osc1=SQR, osc2=SAW, ofs=12, cut=54, res=28, eg=30, dec=26, lev=62, dep=34, time=73),
        "G1! . G1 Bb1 . G1 C2! . G1 D2~ . F1 . . . .  x4",
        "G4 . . D5! . . Bb4 . . F4 . G4 . . . .  x4", scale=2)
pattern("Cable Spaghetti",
        dict(osc1=NOISE, osc2=SAW, mod=DECI, bal=100, ofs=0, cut=58, res=56, eg=20, dec=30, lev=62, dep=40, time=47),
        dict(osc1=SAW, osc2=TRI, ofs=0, cut=32, res=40, eg=42, dec=34, dist=1, drv=18),
        "C3! . C4 . C5 . G3 . | C3! . . C4*4 . Eb4 . C5%50  x2",
        "C2! . C2 . . C2 . Eb2 | . F2 . . C2! . Bb1 .  x2",
        m1=(TRIG, dict(cut=[60, 90, 70, 100, 50, 80, 110, 64, 76, 58, 96, 84, 68, 102, 54, 88])))
pattern("Long Division",
        dict(osc1=SAW, osc2=SQR, ofs=0, cut=40, res=36, eg=40, dec=32, len=14, dist=1, drv=20),
        dict(osc1=TRI, osc2=SQR, ofs=12, cut=52, res=24, eg=26, dec=34, lev=64, dep=46, time=67, len=11),
        "D2! . D2 F2 . D2 A1 . C2! . D2~ . G2 F2",
        "A4 . F4 . . D5! . C5 . A4 .")
pattern("Bruise Bass",
        dict(osc1=SAW, osc2=SAW, ofs=0, fine=26, cut=40, res=14, eg=-20, dec=54, lev=78, dist=1, drv=58, ldep=22, ldest=3, lrate=64, lsync=1),
        dict(osc1=SQR, osc2=SAW, ofs=19, cut=58, res=20, eg=24, dec=28, lev=54, dep=56, time=60),
        "F1:6 . . . . . . . | . . Ab1~:2 . Eb1:2 . . .\nF1:6 . . . . . . . | . . C2~:2 . Bb1:2 . Eb1 .",
        ". . . . . . F4 . | . . . . . . . C5\n. . . . . . F4 . | . . . Ab4 . G4 . .")
pattern("Clockwork Rain",
        dict(osc1=TRI, osc2=SQR, mod=RING, ofs=12, bal=10, cut=70, res=12, eg=16, dec=24, lev=60, dep=52, time=60, pan=20),
        dict(osc1=TRI, osc2=TRI, ofs=0, cut=44, res=16, eg=22, dec=44, lev=82),
        "B4 F#5 D5 B4%70 F#5 A5! . F#5 | B4 E5 D5 . F#5%60 A4 D5! E5  x4",
        "B1:2 . . . . . F#2 . | G1:2 . . . . . D2 .\nE2:2 . . . . . B1 . | F#1:2 . . . A1:2 . . .")
pattern("Smoke Signal",
        dict(osc1=SAW, osc2=SAW, mod=SYNC, bal=100, ofs=0, cut=62, res=20, eg=14, dec=60, lev=66, dep=48, time=67, porta=20, rel=34),
        dict(osc1=SQR, osc2=TRI, ofs=-12, cut=34, res=30, eg=34, dec=38, lev=84),
        "D3:4 . . . . . . . | F3~:2 . . . D3:2 . C3 .\nD3:4 . . . . . . . | A3~:2 . . . G3:2 . F3 .",
        "D2! . . D2 . . D2 . | . . C2 . . . A1 .\nBb1! . . Bb1 . . Bb1 . | . . C2 . . . C2 .",
        m1=(SMOOTH, dict(ofs=wave(26, 90, 64, 2))))
pattern("Kick the Fuse",
        dict(osc1=TRI, bal=-100, cut=60, res=10, eg=30, dec=26, lev=90, dist=1, drv=40, ldep=0),
        dict(osc1=SAW, osc2=SQR, ofs=0, cut=46, res=66, eg=48, dec=22, lev=66, dep=26, time=47),
        "C1!! . . . C1!! . . . | C1!! . . . C1!! . . C1  x4",
        ". . C3 . . . C3! Eb3 | . . C3 . . Bb2 C3! .  x4",
        m2=(SMOOTH, dict(cut=wave(40, 90, 64))))
pattern("Paper Lantern",
        dict(osc1=TRI, osc2=SQR, ofs=12, bal=-60, cut=58, res=14, eg=22, dec=46, lev=70, dep=44, time=67, rel=36, att=8),
        dict(osc1=SAW, osc2=TRI, ofs=0, bal=20, cut=34, res=20, eg=24, dec=52, lev=78, rel=24),
        "D5 . A4 . E4 . . . | F#4 . A4 . . . B4 .\nD5 . A4 . E5 . . . | D5 . B4 . A4:2 . . .",
        "D2:4 . . . . . . . | B1:4 . . . . . . .\nG1:4 . . . . . . . | A1:4 . . . . . E2 .", swing=55)
pattern("Broken Elevator",
        dict(osc1=SQR, osc2=SAW, mod=SYNC, bal=100, ofs=5, cut=56, res=30, eg=34, dec=28, lev=68, dist=1, drv=34),
        dict(osc1=SAW, osc2=SAW, ofs=-12, cut=30, res=34, eg=38, dec=32, lev=80),
        "G2! . . G2 A2 . Bb2! . | . B2 . C3 . C#3! . D3~  x2",
        "G1! . . . . G1 . . | G1! . . G1 . . F1 .  x2",
        m1=(TRIG, dict(ofs=ramp(30, 110, 32))))
pattern("Last Train Home",
        dict(osc1=SAW, osc2=SAW, ofs=12, fine=7, cut=50, res=28, eg=26, dec=44, lev=66, dep=50, time=73, rel=32, pan=-10),
        dict(osc1=SAW, osc2=SQR, ofs=-12, fine=0, cut=36, res=24, eg=34, dec=32, lev=82, dist=1, drv=16),
        "C4 G4 . Eb4 . G4 . Bb4! | . G4 . Eb4 . D4 . .\nAb3 Eb4 . C4 . Eb4 . G4! | . Eb4 . C4 . Bb3 . .",
        "C2 . C2 C3 . C2 . C2 | C2 . C2 C3 . C2 Bb1 .\nAb1 . Ab1 Ab2 . Ab1 . Ab1 | F1 . F1 F2 . F1 G1 .")


def write(level=True):
    trims = json.loads(LEVELS.read_text()) if level and LEVELS.exists() else {}
    c = json.dumps
    out = ["// Written by tools/bank.py: do not edit.", "#pragma once", "#include <cstdint>", "namespace tb {",
           "struct FacSet { int sound; float value; }; struct FacStep { uint8_t part, at; uint32_t bits; }; struct FacMove { uint8_t part, knob, v[64]; };",
           "struct Factory { const char* name; const FacSet* set; int sets; const FacStep* step; int steps; const FacMove* move; int moves; };"]
    rows = []
    for i, p in enumerate(PATTERNS):
        s = dict(p["sound"])
        for k, t in zip(("p1_lev", "p2_lev"), trims.get(p["name"], (0.0, 0.0))):       # the Level knob is squared: 40 dB a decade
            s[k] = round(max(5.0, min(100.0, s.get(k, 80) * 10 ** (t / 40))), 1)
        out.append("inline constexpr FacSet kSet%d[] = {%s};" % (i, ", ".join("{%d, %.4gf}" % (panel.SOUND.index(panel.ID[k]), v) if v % 1 else
                                                                      "{%d, %d}" % (panel.SOUND.index(panel.ID[k]), v) for k, v in s.items())))
        out.append("inline constexpr FacStep kStep%d[] = {%s};" % (i, ", ".join("{%d, %d, 0x%x}" % q for q in p["steps"])))
        if p["moves"]:
            out.append("inline constexpr FacMove kMove%d[] = {%s};" % (i, ", ".join("{%d, %d, {%s}}" % (a, k, ", ".join(map(str, v))) for a, k, v in p["moves"])))
        rows.append("    {%s, kSet%d, %d, kStep%d, %d, %s, %d}," % (c(p["name"]), i, len(s), i, len(p["steps"]), "kMove%d" % i if p["moves"] else "nullptr", len(p["moves"])))
    out += ["constexpr int kFactoryCount = %d;" % len(PATTERNS), "inline constexpr Factory kFactory[kFactoryCount] = {"] + rows + ["};", "}  // namespace tb"]
    (root / "src/tb_factory.h").write_text("\n".join(out) + "\n", encoding="utf-8")
    assert len({p["name"] for p in PATTERNS}) == len(PATTERNS) and max(len(p["name"]) for p in PATTERNS) <= 18
    print("bank: %d patterns, %d steps, %d motion lanes%s" % (len(PATTERNS), sum(len(p["steps"]) for p in PATTERNS), sum(len(p["moves"]) for p in PATTERNS),
                                                            ", levelled" if trims else ""))


if __name__ == "__main__":
    write("--no-level" not in sys.argv)
