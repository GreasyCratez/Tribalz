"""make_skin.py - Tribalz's touch screen: live knobs, keys, lamps and digits over the baked panels.

    python tools/make_skin.py build/params.json skins --preview docs/skin-preview

The pages are 3D plates baked once with Blender (tools/bake.py -> tools/chassis/, checked in), each with its keys and lamps dark, lit and
"playing". This script needs only Pillow. It cuts the live parts out of the plates and writes skins/ (TUI.json, Q-Links.json, PNGs):

  knobs      the plate holds the knob; one film strip holds its white wedge
  dial       a film strip of the finger dip going round
  digits     three film strips on display parameters the engine sets; the small black window is a Label on the read-out parameter
  lamps      film strips cut from the plates, on the parameter they show
  step keys  a film strip (dark, lit, playing, soft) on the step's lamp, and over it a transparent button on its tap parameter
  faders     sixteen sliders straight above the sixteen keys

PART and MOD pages read in vertical Q-Link columns; the fader pages in rows of four, like the faders lie.
"""
import argparse
import json
import os
import sys
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw, ImageFilter

here = Path(__file__).resolve().parent
sdk = Path(os.getenv("MPC_SDK", here.parents[2]))
sys.path.insert(0, str(sdk / "tools"))
from gen_ui import (  # noqa: E402
    HIT_IMAGE, Obj, obj, entry, component_definition as comp, action, knob_filmstrip_data, overlay_component, knob_overlay_data, dump_json,
    button_data, hit_button)
import art  # noqa: E402
import gc_mark  # noqa: E402,F401  (the Greasy.wtf mark is stamped by panel_paint.py)
import panel  # noqa: E402
import panel_geom as G  # noqa: E402

ap = argparse.ArgumentParser()
ap.add_argument("params", type=Path)
ap.add_argument("out", type=Path)
ap.add_argument("--preview", type=Path, required=True)
args = ap.parse_args()
for path in (args.out, args.preview):
    path.mkdir(parents=True, exist_ok=True)
for old in list(args.out.glob("*")) + list(args.preview.glob("*.png")):
    if old.is_file():
        old.unlink()

P = json.loads(args.params.read_text(encoding="utf-8"))["params"]
Q = panel.params
ID = panel.ID
assert len(P) == len(Q) and all(p["name"] == q["name"] for p, q in zip(P, Q)), "panel.py and build/params.json disagree"
CHASSIS = here / "chassis"
DIAL = json.loads((CHASSIS / "dial.json").read_text(encoding="utf-8"))
BOX = {"knob": 76, "small": 76, "mini": 58}
FRAMES = 101
RED, INK, WHITE, FOCUS = (255, 84, 90), (10, 10, 12), (246, 246, 244), (255, 60, 70)

# ---- what the pictures in docs/ show where the engine fills in: the first pattern, playing -------------------------------------------
FACT = json.loads((here / "preview_state.json").read_text(encoding="utf-8")) if (here / "preview_state.json").exists() else {}
SHOW = {k: v for k, v in FACT.items()}


def value_of(pid):
    """The parameter's place in its range, 0 to 1."""
    q = Q[ID[pid]]
    if pid in SHOW:
        return (SHOW[pid] - q["lo"]) / float(q["hi"] - q["lo"])
    return P[ID[pid]]["default"]


def index_of(pid):
    q = Q[ID[pid]]
    return int(round(value_of(pid) * (q["hi"] - q["lo"])))


def handle(pid):
    return "Parameter %d" % ID[pid]


def rect(*v):
    return " ".join(str(int(round(x))) for x in v)


def argb(c):
    return "ff%02x%02x%02x" % tuple(c)


assets, defs, tabs, links, touch, placed = {}, {}, [], [], [], set()
defs["knob overlay"] = overlay_component("KnobOverlay", knob_overlay_data(False), "ff1c1d20")
defs["bipolar overlay"] = overlay_component("KnobOverlay", knob_overlay_data(True), "ff1c1d20")
assets[HIT_IMAGE] = Image.new("RGBA", (8, 8))
plates = {}


def plate(page, state):
    if (page, state) not in plates:
        plates[page, state] = Image.open(CHASSIS / ("plate_%s_%s.png" % (G.slug(page), state))).convert("RGBA")
        assert plates[page, state].size == (G.W, G.H)
    return plates[page, state]


def asset(name, make):
    if name not in assets:
        assets[name] = make()
    return name


def acts(over, qlink=True):
    a = [action("Mouse Down", "Q-Link", "Data", "")] if qlink else []
    return a + [action("Double Click", "Show Overlay", "Data", over), action("Enter Pressed", "Show Overlay", "Data", over)]


def label(size, col, just="horizontallyCentred"):
    return obj(("version", 1),
               ("textStyle", obj(("version", 1),
                                 ("font", obj(("version", 1), ("name", "Titillium Web"), ("style", "SemiBold"), ("height", float(size)))),
                                 ("colour", argb(col)), ("justification", just + " verticallyCentred"), ("case", "Original"))),
               ("type", "Value"), ("handleName", "Data"))


def focus(w, h):
    return entry("focus", "Focus", obj(("version", 1), ("backgroundColour", "12ffffff"), ("outlineColour", argb(FOCUS)), ("backgroundInset", 1.0),
                                       ("outlineThickness", 2.0)), rect(0, 0, w, h), "No", "Show", "WhenFocussed")


def film(file, n):
    return Obj([("version", 2), ("imageType", "FilmStrip"), ("colour", "0"), ("image", file), ("numFrames", n), ("handleName", "Data")])


def frame_of(file, n, f):
    im = assets[file]
    h = im.height // n
    return im.crop((0, f * h, im.width, (f + 1) * h))


def touched(pid, q):
    touch.append((len(tabs), Q[ID[pid]]["name"], *q))
    placed.add(pid)


def lamp(pid, file, n, x, y, show=None):
    im = assets[file]
    kids.append(entry(pid, "Image", film(file, n), rect(x, y, im.width, im.height // n), "No", "Show", "Always", remap=[("Data", handle(pid))]))
    fg.alpha_composite(frame_of(file, n, index_of(pid) if show is None else show), (x, y))


def hit(pid, q, k=1, n=1):
    kids.append(hit_button(Q[ID[pid]]["name"], k, n, rect(q[0], q[1], q[2] - q[0], q[3] - q[1]), remap=[("Data", handle(pid))]))
    touched(pid, q)


def lit_key(page, crop, key, state="lit"):
    """The page inside crop with one key lit: the lit plate shows only on and just around the key."""
    a, b = plate(page, "rest").crop(crop), plate(page, state).crop(crop)
    m = Image.new("L", (a.width * 4, a.height * 4))
    q = [(v - o) * 4 for v, o in zip(key, (crop[0], crop[1], crop[0], crop[1]))]
    ImageDraw.Draw(m).rounded_rectangle((q[0] - 9, q[1] - 10, q[2] + 9, q[3] + 16), 40, fill=255)
    m = m.filter(ImageFilter.GaussianBlur(3)).resize(a.size, Image.LANCZOS)
    return Image.composite(b, a, m)


def key_crop(q):
    return (int(q[0] - 5), int(q[1] - 5), int(q[2] + 5), int(q[3] + 7))


def switch(pid, name, q, area, k=1, n=1):
    """A key that stays lit: a two-picture button over the key, and a transparent one over the key and its print."""
    c = key_crop(q)
    on, off = asset("key_%s_on.png" % name, lambda: lit_key(PAGE, c, q)), asset("key_%s_off.png" % name, lambda: plate(PAGE, "rest").crop(c))
    kids.append(entry(name, "Button", button_data(on, off, k, n), rect(c[0], c[1], c[2] - c[0], c[3] - c[1]), "No", "Show", "Always", remap=[("Data", handle(pid))]))
    hit(pid, area, k, n)
    if (index_of(pid) == k) if n > 1 else value_of(pid) > 0.5:
        fg.alpha_composite(assets[on], c[:2])


def led_strip(spots, frames, pad=9):
    """A film strip over a group of lamps; frames lists, per frame, which of them are lit."""
    x0, y0 = min(x for x, _ in spots) - pad, min(y for _, y in spots) - pad
    x1, y1 = max(x for x, _ in spots) + pad, max(y for _, y in spots) + pad
    x0, y0, x1, y1 = (int(round(v)) for v in (x0, y0, x1, y1))
    a, b = plate(PAGE, "rest").crop((x0, y0, x1, y1)), plate(PAGE, "lit").crop((x0, y0, x1, y1))
    out = []
    for on in frames:
        m = Image.new("L", (a.width * 4, a.height * 4))
        halo = Image.new("L", m.size)
        for i in on:
            cx, cy = (spots[i][0] - x0) * 4, (spots[i][1] - y0 - 0.8) * 4
            ImageDraw.Draw(m).ellipse((cx - 25, cy - 25, cx + 25, cy + 25), fill=255)
            ImageDraw.Draw(halo).ellipse((cx - 26, cy - 26, cx + 26, cy + 26), fill=130)
        im = a.copy()
        if on:
            halo = halo.filter(ImageFilter.GaussianBlur(8)).resize(a.size, Image.LANCZOS)
            green = len(spots) == 8
            for i in on:
                col = G.GREEN if green and i < 4 else G.LED_RED
                part = halo
                if green:
                    half = Image.new("L", a.size)
                    ImageDraw.Draw(half).rectangle((0, 0, a.width, a.height // 2 - 1) if i < 4 else (0, a.height // 2, a.width, a.height), fill=255)
                    part = ImageChops.multiply(halo, half)
                im.paste(Image.new("RGBA", a.size, col + (255,)), (0, 0), part)
            im = Image.composite(b, im, m.filter(ImageFilter.GaussianBlur(2)).resize(a.size, Image.LANCZOS))
        out.append(im)
    return art.strip(out), x0, y0


def leds(pid, name, spots, frames):
    im, x, y = led_strip(spots, frames)
    lamp(pid, asset("led_%s.png" % name, lambda: im), len(frames), x, y)


# ---- controls ----------------------------------------------------------------------------------------------------------------------
def knob_cell(pid, x, y, kind, q, text=None, size=26, qlink=True):
    """A knob in its cell q. text = where its value stands, or None (the small black window says it)."""
    b = BOX[kind]
    file = asset("wedge_mini.png" if kind == "mini" else "wedge.png", lambda: art.wedge_strip(b, G.MINI if kind == "mini" else 1.0, FRAMES))
    x0, y0, x1, y1 = q
    w, h = x1 - x0, y1 - y0
    over = "bipolar overlay" if Q[ID[pid]]["lo"] < 0 and Q[ID[pid]]["lo"] == -Q[ID[pid]]["hi"] else "knob overlay"
    key = "knob %d %d %d %d %s %s %s" % (w, h, x - x0, y - y0, "" if text is None else rect(*text), over, qlink)
    if key not in defs:
        parts = [focus(w, h), entry("knob", "Knob", knob_filmstrip_data(file, FRAMES), rect(x - x0 - b / 2, y - y0 - b / 2, b, b), "No", "Show", "Always")]
        if text:
            parts.append(entry("value", "Label", label(size, INK, "left"), rect(text[0] - x0, text[1] - y0, text[2] - text[0], text[3] - text[1]), "No", "Show", "Always"))
        defs[key] = comp(acts(over, qlink), parts, "00000000")
    kids.append(entry(Q[ID[pid]]["name"], key, obj(("version", 1), ("handleName", "Data")), rect(x0, y0, w, h), "Yes", "Hide", "Always", remap=[("Data", handle(pid))]))
    touched(pid, q)
    fg.alpha_composite(frame_of(file, FRAMES, int(round(value_of(pid) * (FRAMES - 1)))), (int(x - b / 2), int(y - b / 2)))
    if text:
        say(text, SHOW.get(pid + "_text", P[ID[pid]]["display"]), size, INK, "lm", pid)


def say(q, s, size, col, anchor, pid):
    f = art.font(int(round(size * 0.72)))
    texts = [s] + (Q[ID[pid]]["choices"] or [])
    for t in texts:
        if f.getlength(t) > q[2] - q[0] - 2:
            wide.append((PAGE, pid, t))
    ImageDraw.Draw(fg).text((q[0] if anchor == "lm" else (q[0] + q[2]) / 2.0, (q[1] + q[3]) / 2.0), s, font=f, fill=col, anchor=anchor)


def around(pids, gap=2):
    """The Q-Link frame: the same small gap round everything it holds."""
    names = {Q[ID[p]]["name"] for p in pids}
    q = [t[2:] for t in touch if t[0] == len(tabs) and t[1] in names]
    a, b, c, d = min(t[0] for t in q) - gap, min(t[1] for t in q) - gap, max(t[2] for t in q) + gap, max(t[3] for t in q) + gap
    return rect(a, b, c - a, d - b)


def dial():
    b = DIAL["box"]
    file = asset("dial.png", lambda: art.strip([Image.open(CHASSIS / "dial" / ("%02d.png" % f)).convert("RGBA") for f in range(DIAL["frames"])]))
    q = (314, 58, 442, 172)
    w, h = q[2] - q[0], q[3] - q[1]
    defs["dial"] = comp(acts("knob overlay"), [focus(w, h), entry("dial", "Knob", knob_filmstrip_data(file, DIAL["frames"]),
                                                                  rect(b[0] - q[0], b[1] - q[1], b[2] - b[0], b[3] - b[1]), "No", "Show", "Always")], "00000000")
    kids.append(entry("Dial", "dial", obj(("version", 1), ("handleName", "Data")), rect(q[0], q[1], w, h), "Yes", "Hide", "Always", remap=[("Data", handle("dial"))]))
    touched("dial", q)
    fg.alpha_composite(frame_of(file, DIAL["frames"], int(round(value_of("dial") * (DIAL["frames"] - 1)))), tuple(b[:2]))


def fader(pid, k, lamp_col=WHITE):
    q = G.fader_cell(PAGE, k)
    q = (q[0] + 2, q[1], q[2] - 2, q[3])
    t, win = G.fader_track(PAGE, k), G.fader_window(PAGE, k)
    t = (t[0] - 2, t[1], t[2] + 4, t[3])                      # the thumb's picture is a little wider than the cap: easier to hold
    asset("cap.png", lambda: Image.open(CHASSIS / "cap.png").convert("RGBA").crop((-2, 0, G.CAP_W + 2, G.CAP_H)))
    x0, y0 = q[:2]
    w, h = q[2] - q[0], q[3] - q[1]
    key = "fader %d %d %d" % (w, h, t[0] - x0)
    if key not in defs:
        defs[key] = comp(acts("knob overlay"), [
            focus(w, h),
            entry("slider", "Slider", obj(("version", 4), ("sliderType", "TrackAndThumb"), ("direction", "Vertical"), ("thumbImage", "cap.png"), ("thumbTrackVisible", False),
                                          ("revealedImage", ""), ("revealType", "Normal"), ("handleName", "Data")),
                  rect(t[0] - x0, t[1] - y0, t[2], t[3]), "No", "Show", "Always"),
            entry("value", "Label", label(27, RED), rect(win[0] - x0, win[1] - y0, win[2] - win[0], win[3] - win[1]), "No", "Show", "Always")], "00000000")
    kids.append(entry(Q[ID[pid]]["name"], key, obj(("version", 1), ("handleName", "Data")), rect(x0, y0, w, h), "Yes", "Hide", "Always", remap=[("Data", handle(pid))]))
    touched(pid, q)
    fg.alpha_composite(assets["cap.png"], (t[0], int(round(t[1] + (1 - value_of(pid)) * (t[3] - G.CAP_H)))))
    say(win, SHOW.get(pid + "_text", P[ID[pid]]["display"]), 27, RED, "mm", pid)


def step_keys(lamps, taps):
    for k in range(16):
        q = G.step_rect(k)
        c = (int(round(G.step_x(k) - 3)), q[1] - 6, int(round(G.step_x(k + 1) - 3)), q[3] + 8)

        def make():
            a, on, go = plate("PART 1", "rest").crop(c), lit_key("PART 1", c, q), lit_key("PART 1", c, q, "play")
            return art.strip([a, on, go, Image.blend(a, on, 0.42)])
        lamp(lamps % (k + 1), asset("step_%d.png" % (k + 1), make), 4, c[0], c[1])
        hit(taps % (k + 1), G.step_touch(k))


def bar_lamps():
    frames = []
    for v in range(25):
        now, shown = v // 5, v % 5
        frames.append([now - 1] * (now > 0) + [3 + shown] * (shown > 0))
    leds("bars", "bars", [s for row in G.SEL_LEDS for s in row], frames)
    # the little window with words
    x0, y0, x1, y1 = G.INFO
    kids.append(entry("read-out", "Label", label(33, RED), rect(x0 + 8, y0, x1 - x0 - 16, y1 - y0), "No", "Show", "Always", remap=[("Data", handle("info"))]))
    f = art.font(24)
    ImageDraw.Draw(fg).text(((x0 + x1) / 2.0, (y0 + y1) / 2.0), SHOW.get("info_text", "A.01"), font=f, fill=RED, anchor="mm")


# ---- pages -------------------------------------------------------------------------------------------------------------------------
def part_page(p):
    pre = "p%d_" % p
    knobs = G.part_knobs(p)
    knob_cell("volume", *knobs["volume"], (22, 58, 110, 152))
    dial()
    for col in panel.part_columns(p)[1:]:
        for r, pid in enumerate(col):
            x, y, kind = knobs[pid]
            below = knobs[col[r + 1]][1] - 36 if r < 3 else 421
            knob_cell(pid, x, y, kind, (x - 51, y - 36, x + 51, min(y + 50, below)))
    digits = asset("digits.png", art.digit_strip)
    for n, (x, y) in enumerate(G.DIGITS):
        lamp("d%d" % (n + 1), digits, panel.SEG_FRAMES, x, y, int(SHOW.get("d%d" % (n + 1), 0)))
    leds("peak", "peak", G.PART_LEDS["peak"], [[], [0]])
    leds("beat", "beat", G.PART_LEDS["beat"], [[], [0]])
    leds("row", "row", G.PART_LEDS["row"], [[i] for i in range(5)])
    placed.add("row")
    leds(pre + "orig", "orig", G.PART_LEDS["orig"], [[], [0]])
    leds(pre + "osc1", "osc1", G.PART_LEDS["osc1"], [[i] for i in range(4)])
    leds(pre + "osc2", "osc2", G.PART_LEDS["osc2"], [[i] for i in range(3)])
    leds(pre + "mod", "mod", G.PART_LEDS["mod"], [[], [0], [1], [2]])
    leds(pre + "mot", "mot", G.PART_LEDS["mot"], [[], [0], [1]])
    leds(pre + "fx", "fx", G.PART_LEDS["fx"], [[0], [1]])
    placed.update(pre + k for k in ("osc1", "osc2", "mod", "mot", "fx"))
    keys = {k: v[0] for k, v in G.keys(PAGE).items()}
    spots = {k: v for k, v in G.touches(PAGE).items()}
    for k in ("patset", "rec", "play", "tkey"):
        switch(k, k, keys[k], spots[k])
    for m in range(4):
        switch("mode", "m%d" % m, keys["m%d" % m], spots["m%d" % m], m, 4)
    for k in ("mute", "dist"):
        switch(pre + k, k, keys[k], spots[k])
    c = key_crop(keys["write"])
    lamp("wlamp", asset("write.png", lambda: art.strip([plate(PAGE, "rest").crop(c), lit_key(PAGE, c, keys["write"])])), 2, c[0], c[1])
    for k in ("up", "down", "write", "stop", "tap"):
        hit(k, spots[k])
    for k in ("k1", "k2", "km", "kq", "kf"):
        hit(pre + k, spots[k])
    bottom(pre)
    return [rect(a, b, c - a, d - b) for a, b, c, d in G.PART_FRAMES] + [around(col) for col in panel.part_columns(p)[1:]]


def bottom(pre):
    keys, spots = G.keys(PAGE), G.touches(PAGE)
    bar_lamps()
    step_keys(pre + "l%d", pre + "s%d") if pre else step_keys("sl%d", "sk%d")
    for k in ("left", "right"):
        hit(k, spots[k])
    if pre:
        for k in ("keyb", "shift"):
            switch(k, k, keys[k][0], spots[k])


def steps_page(p):
    pre = "p%d_" % p
    keys, spots = G.keys(PAGE), G.touches(PAGE)
    for i in range(len(panel.LANES)):
        switch(pre + "lane", "lane%d" % i, keys["lane%d" % i][0], spots["lane%d" % i], i, len(panel.LANES))
    x, y = G.LAST_KNOB
    q = G.LAST_STEP
    knob_cell(pre + "len", x, y, "mini", q, (744, 78, q[2] - 4, 106), 30, qlink=False)
    leds(pre + "mot", "steps_mot", G.STEPS_LEDS["mot"], [[], [0], [1]])
    switch(pre + "mute", "tab_mute", keys["mute"][0], spots["mute"])
    hit(pre + "kq", spots["kq"])
    for k in range(16):
        fader(pre + "f%d" % (k + 1), k)
    bottom(pre)
    return [around(g, 1) for g in panel.QROWS[PAGE]]


def song_page():
    keys, spots = G.keys(PAGE), G.touches(PAGE)
    for i in range(3):
        switch("slane", "slane%d" % i, keys["lane%d" % i][0], spots["lane%d" % i], i, 3)
    for k in ("song", "play"):
        switch(k, "song_" + k, keys[k][0], spots[k])
    hit("stop", spots["stop"])
    for k in range(16):
        fader("sf%d" % (k + 1), k)
    bottom("")
    return [around(g, 1) for g in panel.QROWS[PAGE]]


def mod_page():
    boxes = []
    for c, col in enumerate(panel.QLINKS["MOD"]):
        for r, pid in enumerate(col):
            x, y = G.mod_knob(c, r)
            q = G.mod_cell(c, r)
            knob_cell(pid, x, y, "knob", q, (x + 48, y - 8, q[2] - 2, y + 28), 30)
        boxes.append(around(col))
    keys, spots = G.keys(PAGE), G.touches(PAGE)
    for k in keys:
        switch(k, k, keys[k][0], spots[k])
    return boxes


def qmap(groups, rows):
    m = {(13 - 4 * g + k if rows else 13 + g - 4 * k): ID[pid] for g, ids in enumerate(groups) for k, pid in enumerate(ids)}
    return Obj(("Q-Link %d" % n, m.get(n, -1)) for n in range(1, 17))


wide = []
for num, (PAGE, fn, sub) in enumerate(panel.TABS):
    bg = plate(PAGE, "rest").copy()
    if PAGE.startswith("PART"):                     # which part this page is: its lamp is simply on
        im, x, y = led_strip(G.PART_LEDS["part"], [[G.part_of(PAGE) - 1]])
        bg.paste(im, (x, y))
    fg = Image.new("RGBA", bg.size)
    kids = []
    boxes = mod_page() if PAGE == "MOD" else song_page() if PAGE == "SONG" else (part_page if PAGE.startswith("PART") else steps_page)(G.part_of(PAGE))
    assets["page_%d.png" % num] = bg.convert("RGB")
    rows = PAGE in panel.QROWS
    tabs.append(obj(("version", 1), ("tabName", PAGE), ("fnKeyIndex", fn), ("fnKeySubIndex", sub),
                    ("componentDefinition", comp([], kids, argb(G.ALU), bg_image="page_%d.png" % num)), ("qlinkBoundsData", boxes)))
    links.append(obj(("Tab", fn + 1), ("SubTab", sub + 1), ("Bank Direction", "RowTopDown" if rows else "Column"),
                     ("Q-Links", qmap(panel.QROWS[PAGE] if rows else panel.QLINKS[PAGE], rows))))
    im = bg.copy()
    im.alpha_composite(fg)
    name = "%d-%s" % (num + 1, PAGE.replace(" ", "_"))
    im.convert("RGB").save(args.preview / (name + ".png"))
    d = ImageDraw.Draw(im)
    for b in boxes:
        x, y, w, h = map(int, b.split())
        d.rounded_rectangle((x, y, x + w, y + h), 5, outline=(255, 60, 70), width=2)
    im.convert("RGB").save(args.preview / (name + " (Q-Link frames).png"))

# ---- checks ------------------------------------------------------------------------------------------------------------------------
for a in range(len(touch)):
    for b in range(a + 1, len(touch)):
        (ta, na, *p), (tb, nb, *q) = touch[a], touch[b]
        if ta == tb and p[0] < q[2] and q[0] < p[2] and p[1] < q[3] and q[1] < p[3]:
            sys.exit("touch areas overlap on page %d: %s %s / %s %s" % (ta + 1, na, p, nb, q))
assert not wide, "texts too wide for their place: %s" % wide
OFF_PANEL = {"pattern", "tempo", "swing", "scale", "trans", "metro", "tune", "start", "protect", "follow", "keys", "ch1", "ch2", "velo", "bend", "view", "bank",
             "octave", "songpos", "sview"}          # the dial, Select and Shift + a step key set these
missing = [q["id"] for q in Q if q["group"] != "live" and q["id"] not in placed and q["id"] not in OFF_PANEL]
assert not missing, "not on any page: %s" % missing

total = 0
for name, im in assets.items():
    im.save(args.out / name, optimize=True)
    if not name.startswith("page_"):
        total += im.width * im.height * 4
        if im.width * im.height * 4 > 4e5:
            print("  %-16s %4d x %-6d %5.2f MB" % (name, im.width, im.height, im.width * im.height * 4 / 1e6))
print("skin: %d pictures, film strips and keys unpack to %.1f MB (pages %.1f MB)" % (len(assets), total / 1e6, len(tabs) * G.W * G.H * 4 / 1e6))
art.tile_art(*(plate("PART 1", s) for s in ("rest", "lit", "play"))).save(args.params.parent / "tile_art.png")

strings = [obj(("key", handle(q["id"])), ("value", q["choices"])) for q in Q if q["choices"]]
info = obj(("version", 1), ("type", "CompleteDescription"))
tui = obj(("version", 1),
          ("componentDefinitions", obj(("version", 2), ("importFiles", []), ("localComponentDefinitions", [obj(("key", k), ("value", v)) for k, v in defs.items()]))),
          ("replacementStrings", strings), ("info", info), ("tabs", tabs))
q = obj(("version", 4), ("info", info), ("Screen Mode Q-Links", obj(("version", 4), ("map", links))), ("Program Mode Q-Links", qmap(panel.QLINKS["PART 1"], False)))
for file, data in (("TUI", obj(("pageData", tui))), ("Q-Links", q)):
    (args.out / (file + ".json")).write_text(dump_json(data) + "\n", encoding="utf-8")
