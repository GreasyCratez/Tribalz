"""panel_geom.py - where everything sits on Tribalz's six pages, in final screen pixels (1280 x 628).

The print painter (panel_paint.py), the Blender bake (render_plates.py) and the skin (make_skin.py) all read this one file, so the art,
the hardware and the touch areas cannot drift apart. It needs only panel.py (the parameter contract).

The bake's camera is orthographic and tilted TILT degrees: a rectangle on the panel stays a rectangle on the screen, and the top face of
a key lands exactly on the rectangle written here.

The instrument: a small silver groove box. Brushed aluminium in a charcoal case, a royal blue corner with a red
seven-segment display and a big dial, white rubber keys that glow pink, black fluted knobs with a white wedge. Our own drawing and print.
"""
import math

import panel

W, H = 1280, 628
PPU = 100.0
TILT = 15.0
CT, ST = math.cos(math.radians(TILT)), math.sin(math.radians(TILT))
PANEL_Z = 0.42
SWEEP = 300.0                       # a knob's travel in degrees: the first and last dots of its scale
KNOB_R, KNOB_H = 0.25, 0.17         # in units of PPU pixels
DIAL_H = 0.17
MINI = 0.74                         # the small knob on the STEPS pages
RING = 33                           # the scale's radius in pixels
KEY_Z = 0.09

ALU = (200, 201, 203)
BLUE = (0, 34, 172)
STRIP = (52, 53, 56)
CASE = (58, 59, 62)
BLACK = (18, 18, 19)
WHITE = (246, 246, 244)
RUBBER = (238, 238, 236)
PINK = (250, 146, 152)              # a lit key
RED = (246, 62, 70)                 # the playing key
GREEN = (52, 226, 104)
LED_RED = (255, 38, 52)

PLATE = (12, 8, W - 12, H - 9)      # the aluminium
BODY = (18, 52, W - 18, 424)        # what the black hairline goes round
BLUE_BOX = (20, 54, 446, 350)
STRIP_BOX = (20, 350, 446, 422)
OSC_X, FILT_X, AMP_X, END_X = 448, 802, 956, W - 20          # the grooves between the sections

# ---- the sixteen step keys, one straight row -----------------------------------------------------------------------------
KEY0, PITCH, KEY_W = 95, 72.75, 66
KEY_T, KEY_B = 474, 560
BLACKS = {1, 4, 6, 9, 11, 13}       # the black keys of an octave that starts at A


def step_x(k):
    return KEY0 + PITCH * k


def step_rect(k):
    x = int(round(step_x(k)))
    return (x, KEY_T, x + KEY_W, KEY_B)


def step_touch(k):                  # the whole pitch, and the print under the key
    return (int(round(step_x(k) - 3)), KEY_T - 4, int(round(step_x(k + 1) - 3)), KEY_B + 8)


# a key: name -> (rect of its top, kind). kinds: rubber, step, round, black (transport), tab (a flat key with its name on it)
SELECT = {
    "left": ((95, 431, 149, 463), "rubber"), "right": ((232, 431, 286, 463), "rubber"),
    "keyb": ((28, 477, 82, 513), "round"), "shift": ((28, 525, 82, 561), "round"),
}
SELECT_TOUCH = {"left": (91, 422, 153, 470), "right": (228, 422, 290, 470), "keyb": (16, 470, 90, 518), "shift": (16, 518, 90, 568)}
STEPS = {"s%d" % (k + 1): (step_rect(k), "step") for k in range(16)}
STEP_TOUCH = {"s%d" % (k + 1): step_touch(k) for k in range(16)}

MATRIX = [140, 212, 278, 358]       # left edge of each column's words
MATRIX_Y, MATRIX_PITCH, ROW_LED = 184, 22.5, 125
MODE_X = [167, 236, 312, 380]
OSC_A, OSC_B = 564, 680            # left edges of the OSC section's two columns of keys

BLUE_KEYS = {
    "patset": ((38, 164, 92, 194), "rubber"), "up": ((38, 238, 92, 272), "rubber"), "down": ((38, 290, 92, 324), "rubber"),
    "write": ((404, 186, 438, 250), "rubber"),
    "m0": ((MODE_X[0] - 27, 302, MODE_X[0] + 27, 330), "rubber"), "m1": ((MODE_X[1] - 27, 302, MODE_X[1] + 27, 330), "rubber"),
    "m2": ((MODE_X[2] - 27, 302, MODE_X[2] + 27, 330), "rubber"), "m3": ((MODE_X[3] - 27, 302, MODE_X[3] + 27, 330), "rubber"),
    "rec": ((34, 364, 104, 410), "black"), "stop": ((118, 364, 188, 410), "black"), "play": ((202, 364, 282, 410), "black"),
    "tap": ((300, 364, 364, 410), "rubber"), "tkey": ((386, 364, 428, 410), "rubber"),
}
BLUE_TOUCH = {
    "patset": (24, 154, 108, 230), "up": (24, 231, 108, 280), "down": (24, 281, 108, 332), "write": (393, 178, 442, 276),
    "m0": (133, 297, 201, 349), "m1": (202, 297, 272, 349), "m2": (273, 297, 346, 349), "m3": (347, 297, 416, 349),
    "rec": (26, 352, 111, 421), "stop": (112, 352, 195, 421), "play": (196, 352, 290, 421), "tap": (292, 352, 374, 421), "tkey": (376, 352, 442, 421),
}
OSC_KEYS = {
    "k1": ((OSC_A, 94, OSC_A + 58, 130), "rubber"), "k2": ((OSC_B, 94, OSC_B + 58, 130), "rubber"), "km": ((OSC_B, 184, OSC_B + 58, 220), "rubber"),
    "mute": ((OSC_A, 272, OSC_A + 58, 308), "rubber"), "kq": ((OSC_B, 272, OSC_B + 58, 308), "rubber"),
    "dist": ((1130, 128, 1190, 164), "rubber"), "kf": ((1130, 284, 1190, 320), "rubber"),
}
OSC_TOUCH = {
    "k1": (560, 84, 677, 168), "k2": (678, 84, 796, 168), "km": (678, 174, 796, 246), "mute": (560, 262, 677, 334), "kq": (678, 262, 796, 334),
    "dist": (1080, 112, 1254, 196), "kf": (1080, 268, 1254, 414),
}

VOLUME = (65, 112)
DIAL, DIAL_R = (373, 113), 0.55
DIP_R, DIP_AT = 0.135, 0.30         # the finger dip and how far out it sits
WINDOW = (126, 66, 296, 142)        # the display
DIGIT = (46, 62)                    # one digit's frame
DIGITS = [(142 + 46 * i, 73) for i in range(3)]
PEAK, BEAT = (190, 158), (238, 158)

ROWS4 = [114, 198, 283, 368]        # four knobs in a column
KNOB_COLS = [("osc", 506, ROWS4), ("filt", 879, ROWS4), ("amp", 1018, [114, 194, 292, 370])]
INFO = (460, 429, 868, 467)         # the small window with words


def part_knobs(p):
    ids = [k[0] for k in panel.KNOBS]
    out = {"volume": (*VOLUME, "small")}
    for c, (_, x, ys) in enumerate(KNOB_COLS):
        for r, y in enumerate(ys):
            out["p%d_%s" % (p, ids[4 * c + r])] = (x, y, "knob")
    return out


# (frame of the four Q-Links on the screen)
PART_FRAMES = [(22, 56, 444, 350)]          # the blue corner; the other columns: round their cells
PART_LEDS = {                       # name -> (x, y) of each lamp, top one first
    "osc1": [(635, y) for y in (96, 116, 136, 156)], "osc2": [(751, y) for y in (96, 116, 136)], "mod": [(751, y) for y in (184, 204, 224)],
    "part": [(635, 279), (635, 301)], "mot": [(751, 279), (751, 301)], "fx": [(1110, 368), (1110, 392)], "orig": [(575, 208)],
    "row": [(ROW_LED, MATRIX_Y + MATRIX_PITCH * i) for i in range(5)], "peak": [PEAK], "beat": [BEAT],
}
SEL_LEDS = [[(x, y) for x in (168, 184, 200, 216)] for y in (439, 455)]        # playing (green), shown (red)
SEL_BOX = (156, 428, 228, 466)

# ---- the STEPS and SONG pages: a row of keys that choose what the faders are, sixteen faders over the sixteen keys --------------------
LANE_T1, LANE_T2, LANE_H = 60, 112, 44


def lane_rects(name):
    if name == "SONG":
        return [(int(KEY0 + 145.5 * i), LANE_T1, int(KEY0 + 145.5 * (i + 1)) - 7, LANE_T1 + LANE_H) for i in range(3)]
    a = [(int(KEY0 + 97 * i), LANE_T1, int(KEY0 + 97 * (i + 1)) - 7, LANE_T1 + LANE_H) for i in range(6)]
    b = [(int(KEY0 + 97 * i), LANE_T2, int(KEY0 + 97 * (i + 1)) - 7, LANE_T2 + LANE_H) for i in range(12)]
    return a + b


def grow(q, d=3):
    return (q[0] - d, q[1] - d, q[2] + d, q[3] + d)


STEPS_KEYS = {"mute": ((1184, LANE_T1, 1252, LANE_T1 + LANE_H), "tab"), "kq": ((896, LANE_T1, 964, LANE_T1 + LANE_H), "tab")}
STEPS_LEDS = {"mot": [(980, 71), (980, 93)]}
LAST_STEP = (686, 57, 884, 107)     # a small knob, its name and value
LAST_KNOB = (712, 84)
SONG_KEYS = {"song": ((KEY0 + 470, LANE_T1, KEY0 + 600, LANE_T1 + LANE_H), "tab"), "stop": ((1066, LANE_T1, 1150, LANE_T1 + LANE_H), "black"),
             "play": ((1164, LANE_T1, 1252, LANE_T1 + LANE_H), "black")}


def fader_top(name):
    return 116 if name == "SONG" else 164


FADER_B = 420
VALUE_H = 30                        # the little window over each fader
CAP_W, CAP_H = 46, 30


def fader_cell(name, k):
    x = step_x(k)
    return (int(round(x - 3)), fader_top(name), int(round(x + PITCH - 3)), FADER_B)


def fader_track(name, k):           # where the cap travels
    x0, y0, x1, y1 = fader_cell(name, k)
    cx = int(round(step_x(k) + KEY_W / 2.0))
    return (cx - CAP_W // 2, y0 + VALUE_H + 8, CAP_W, y1 - y0 - VALUE_H - 14)


def fader_window(name, k):
    cx = int(round(step_x(k) + KEY_W / 2.0))
    y0 = fader_top(name)
    return (cx - 33, y0 + 2, cx + 33, y0 + 2 + VALUE_H)


def fader_frames(name):             # the four dark beds the faders stand in
    out = []
    for g in range(4):
        a, b = fader_cell(name, 4 * g), fader_cell(name, 4 * g + 3)
        out.append((a[0] + 1, a[1] - 2, b[2] - 1, b[3] + 1))
    return out


# ---- the MOD page: four modules, each a column of four knobs with their values ----------------------------------------------------
MOD_TITLES = ["PART 1  LFO", "PART 1  AMP", "PART 2  LFO", "PART 2  AMP"]
MOD_NAMES = [["Rate", "Depth", "Sent to", "Wave"], ["Attack", "Release", "Accent", "Pan"]]
MOD_Y = [142, 268, 394, 520]


def mod_box(c):
    w = (W - 36 - 3 * 8) / 4.0
    x = 18 + c * (w + 8)
    return (int(round(x)), 54, int(round(x + w)), H - 18)


def mod_cell(c, r):
    x0, _, x1, _ = mod_box(c)
    return (x0 + 6, MOD_Y[r] - 60, x1 - 4 - (80 if c % 2 == 0 and r in (0, 3) else 0), MOD_Y[r] + 60)


def mod_knob(c, r):
    return (mod_box(c)[0] + 58, MOD_Y[r] + 4)


def mod_keys():
    out = {}
    for c in (0, 2):
        x1 = mod_box(c)[2]
        p = 1 + c // 2
        out["p%d_lsync" % p] = ((x1 - 78, MOD_Y[0] - 22, x1 - 18, MOD_Y[0] + 14), "rubber")
        out["p%d_lkey" % p] = ((x1 - 78, MOD_Y[3] - 22, x1 - 18, MOD_Y[3] + 14), "rubber")
    return out


def mod_touch(q):
    return (q[0] - 5, q[1] - 14, q[2] + 8, q[3] + 44)


PAGES = [t[0] for t in panel.TABS]


def part_of(name):
    return 2 if name.endswith("2") else 1


def keys(name):
    """Everything on a page that is pressed: name -> (rect, kind)."""
    if name == "MOD":
        return mod_keys()
    out = dict(SELECT)
    out.update(STEPS)
    if name.startswith("PART"):
        out.update(BLUE_KEYS)
        out.update(OSC_KEYS)
        return out
    out.update({"lane%d" % i: (q, "tab") for i, q in enumerate(lane_rects(name))})
    if name == "SONG":
        for k in ("keyb", "shift"):
            del out[k]
        out.update(SONG_KEYS)
    else:
        out.update(STEPS_KEYS)
    return out


def touches(name):
    if name == "MOD":
        return {k: mod_touch(q) for k, (q, _) in mod_keys().items()}
    out = dict(STEP_TOUCH)
    out.update(SELECT_TOUCH)
    if name.startswith("PART"):
        out.update(BLUE_TOUCH)
        out.update(OSC_TOUCH)
        return out
    out.update({"lane%d" % i: grow(q) for i, q in enumerate(lane_rects(name))})
    if name == "SONG":
        for k in ("keyb", "shift"):
            del out[k]
        out.update({k: grow(q) for k, (q, _) in SONG_KEYS.items()})
    else:
        out["mute"] = grow(STEPS_KEYS["mute"][0])
        out["kq"] = (893, 57, 1100, 107)
    return out


def knobs(name):
    """(x, y, kind) of every knob a page shows."""
    if name.startswith("PART"):
        return part_knobs(part_of(name))
    if name == "MOD":
        return {panel.QLINKS["MOD"][c][r]: (*mod_knob(c, r), "knob") for c in range(4) for r in range(4)}
    if name == "SONG":
        return {}
    return {"p%d_len" % part_of(name): (*LAST_KNOB, "mini")}


def slug(name):
    return name.lower().replace(" ", "")
