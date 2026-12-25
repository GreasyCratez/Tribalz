"""The one contract of Tribalz: the parameter list (order and ids are permanent once released), the pages with their Q-Links, and
src/tb_params.h for the engine. tools/make_skin.py and tools/bank.py import it.

    python tools/panel.py        writes src/tb_params.h and refreshes plugin.json
"""
import json
import pathlib

VERSION = "0.1.0"
UID = "Trbz"
DESCRIPTION = (
    "Two-part analog modeling groove synthesizer with a 64-step sequencer for each part: two oscillators with ring modulation, hard sync and "
    "decimation, a resonant low-pass filter with a bipolar decay envelope, distortion, and a tempo delay or chorus/flanger per part. Sixteen step "
    "keys, 64 patterns, motion sequences for every knob, slides, accents, rolls, chance, step and realtime recording, and a song of patterns. "
    "The sequencer follows the MPC's transport or runs by itself."
)
root = pathlib.Path(__file__).resolve().parents[1]

params = []     # dicts in order


def add(pid, name, lo, hi, val, kind="float", unit="", dec=0, choices=None, group="global", auto=True):
    params.append(dict(id=pid, name=name, lo=lo, hi=hi, val=val, kind=kind, unit=unit, dec=dec, choices=choices, group=group, auto=auto))


def choice(pid, name, opts, index=0, **k):
    add(pid, name, 0, len(opts) - 1, index, "choice", choices=opts, **k)


def tap(pid, name):
    """A key that acts once: any change of its value is a press."""
    add(pid, name, 0, 1, 0, "bool")


SCALES = ["16 x 1/16", "16 x 1/32", "12 x Triplet"]
MODES = ["Pattern", "Song", "Global", "MIDI"]
KEYS = ["Split at C4", "Part 1", "Part 2", "Both Parts", "Channels", "Transpose", "Patterns"]
OSC1 = ["Saw", "Square", "Triangle", "Noise"]
OSC2 = OSC1[:3]
MODS = ["Off", "Ring", "Sync", "Deci"]
MOTION = ["Off", "Smooth", "Trig Hold"]
FX = ["Tempo Delay", "Chorus/Flanger"]
TIMES = ["1/4", "1/3", "1/2", "2/3", "3/4", "1", "1.33", "1.5", "2", "2.5", "3", "4", "5", "6", "7", "8"]
GATES = ["1/4", "1/2", "3/4", "1", "1.5", "2", "3", "4", "6", "8", "12", "16", "24", "32", "48", "64"]
ROLLS = ["1", "2", "3", "4", "6", "8"]
LDEST = ["Pitch", "OSC2 Pitch", "Balance", "Cutoff", "Resonance", "Level", "Pan"]
LWAVE = ["Triangle", "Saw Up", "Saw Down", "Square", "Random"]
KNOBS = [("porta", "Portamento", 0, 0, 100, "%"), ("bal", "OSC Balance", 0, -100, 100, "%"), ("ofs", "OSC2 Pitch", 0, -12, 48, "st"),
         ("fine", "OSC2 Fine", 6, -50, 50, "ct"),
         ("cut", "Cutoff", 60, 0, 100, "%"), ("res", "Resonance", 30, 0, 100, "%"), ("eg", "EG Int", 30, -100, 100, "%"), ("dec", "Decay", 40, 0, 100, "%"),
         ("lev", "Level", 80, 0, 100, "%"), ("drv", "Drive", 40, 0, 100, "%"), ("dep", "Depth", 0, 0, 100, "%"), ("time", "Time", 60, 0, 100, "%")]
STEP_LANES = ["Pitch", "Gate", "Accent", "Slide", "Roll", "Chance"]
LANES = STEP_LANES + [k[1] for k in KNOBS]
SLANES = ["Pattern", "Repeats", "Pitch Ofs"]

# ---- the whole machine ------------------------------------------------------------------------------------------------------
add("volume", "Volume", 0, 100, 80, unit="%")
add("pattern", "Pattern", 1, 64, 1, "int")
add("tempo", "Tempo", 19, 300, 19, "int")                                  # 19 = the MPC's tempo
add("swing", "Swing", 50, 75, 50, "int", "%", group="sound")
choice("scale", "Scale", SCALES, group="sound")
add("trans", "Transpose", -24, 24, 0, "int", "st", group="sound")
add("dial", "Dial", 0, 1, 0)
choice("mode", "Mode", MODES)
add("row", "Row", 1, 5, 1, "int")
for k, n in (("play", "Play"), ("rec", "Record"), ("stop", "Stop"), ("tap", "Tap / Rest"), ("tkey", "Transpose / Tie"), ("up", "Row Up"),
             ("down", "Row Down"), ("write", "Write"), ("patset", "Pattern Set"), ("keyb", "Keyboard"), ("shift", "Shift"), ("left", "Select Left"),
             ("right", "Select Right")):
    tap(k, n)
choice("metro", "Metronome", ["Off", "Recording", "On"])
add("tune", "Tune", -100, 100, 0, "int", "ct")
choice("start", "Start", ["With MPC", "By Hand"])
add("protect", "Protect", 0, 1, 0, "bool")
add("follow", "Follow", 0, 1, 0, "bool")
choice("keys", "MIDI Keys", KEYS)
add("ch1", "Part 1 Channel", 1, 16, 1, "int")
add("ch2", "Part 2 Channel", 1, 16, 2, "int")
add("velo", "Velocity", 0, 100, 40, unit="%")
add("bend", "Bend Range", 0, 24, 2, "int", "st")
add("view", "Bar", 1, 4, 1, "int")
add("bank", "Pattern Bank", 1, 4, 1, "int")
add("octave", "Keyboard Octave", -3, 3, 0, "int")
add("song", "Song", 0, 1, 0, "bool")
add("songpos", "Song Position", 1, 64, 1, "int")
add("sview", "Song Page", 1, 4, 1, "int")
choice("slane", "Song Lane", SLANES)
for n in range(1, 17):
    add("sf%d" % n, "Song Fader %d" % n, 0, 1, 0)
for n in range(1, 17):
    tap("sk%d" % n, "Song Key %d" % n)

# ---- the two parts ----------------------------------------------------------------------------------------------------------
for p in (1, 2):
    pre, cap = "p%d_" % p, "P%d " % p
    for pid, name, val, lo, hi, unit in KNOBS:
        add(pre + pid, cap + name, lo, hi, val, "int" if pid == "ofs" else "float", unit, group="sound")
    choice(pre + "osc1", cap + "OSC1", OSC1, group="sound")
    choice(pre + "osc2", cap + "OSC2", OSC2, group="sound")
    choice(pre + "mod", cap + "OSC Mod", MODS, group="sound")
    choice(pre + "mot", cap + "Motion Seq", MOTION, group="sound")
    add(pre + "dist", cap + "Distortion", 0, 1, 0, "bool", group="sound")
    choice(pre + "fx", cap + "Effect", FX, group="sound")
    add(pre + "len", cap + "Last Step", 1, 64, 16, "int", group="sound")
    add(pre + "att", cap + "Attack", 0, 100, 0, group="sound")
    add(pre + "rel", cap + "Release", 0, 100, 10, group="sound")
    add(pre + "acc", cap + "Accent", 0, 100, 50, unit="%", group="sound")
    add(pre + "pan", cap + "Pan", -100, 100, 0, group="sound")
    add(pre + "lrate", cap + "LFO Rate", 0, 100, 50, group="sound")
    add(pre + "ldep", cap + "LFO Depth", -100, 100, 0, unit="%", group="sound")
    choice(pre + "ldest", cap + "LFO To", LDEST, 3, group="sound")
    choice(pre + "lwave", cap + "LFO Wave", LWAVE, group="sound")
    add(pre + "lsync", cap + "LFO Sync", 0, 1, 0, "bool", group="sound")
    add(pre + "lkey", cap + "LFO Restart", 0, 1, 0, "bool", group="sound")
    add(pre + "mute", cap + "Mute", 0, 1, 0, "bool")
    choice(pre + "lane", cap + "Lane", LANES)
    for k, n in (("k1", "OSC1 Key"), ("k2", "OSC2 Key"), ("km", "OSC Mod Key"), ("kq", "Motion Key"), ("kf", "Type Key")):
        tap(pre + k, cap + n)
    for n in range(1, 17):
        tap(pre + "s%d" % n, cap + "Step %d" % n)
    for n in range(1, 17):
        add(pre + "f%d" % n, cap + "Fader %d" % n, 0, 1, 0)

# ---- lamps and read-outs: set by the engine, never by a hand ----------------------------------------------------------------
LAMP_FRAMES = 4                      # dark, lit, playing, soft (selected, or the playhead on an empty step)
SEG_CHARS = " 0123456789AbCdEFGHiJLnoPrStUuy-="
SEG_DOTS = "AbCdPSFG01"              # the ones that also come with a point: A.08, S.01, 1.5 (and a sharp note: C.4 is C#4)
SEG_FRAMES = len(SEG_CHARS) + len(SEG_DOTS)


def lamp(pid, name, hi):
    add(pid, name, 0, hi, 0, "int", group="live", auto=False)


for n in (1, 2, 3):
    lamp("d%d" % n, "Digit %d" % n, SEG_FRAMES - 1)
lamp("info", "Read-out", 999)
lamp("peak", "Peak", 1)
lamp("beat", "Beat", 1)
lamp("bars", "Bar Lamps", 24)        # (playing bar 0-4) * 5 + (shown bar 0-4)
lamp("wlamp", "Write Lamp", 1)
for p in (1, 2):
    lamp("p%d_orig" % p, "P%d Original Value" % p, 1)
    for n in range(1, 17):
        lamp("p%d_l%d" % (p, n), "P%d Lamp %d" % (p, n), LAMP_FRAMES - 1)
for n in range(1, 17):
    lamp("sl%d" % n, "Song Lamp %d" % n, LAMP_FRAMES - 1)

ID = {p["id"]: i for i, p in enumerate(params)}
SOUND = [i for i, p in enumerate(params) if p["group"] == "sound"]      # what a pattern keeps besides its steps
# (tab, function key, sub page): six function keys, one page each
TABS = [("PART 1", 0, 0), ("PART 2", 1, 0), ("STEPS 1", 2, 0), ("STEPS 2", 3, 0), ("SONG", 4, 0), ("MOD", 5, 0)]


def part_columns(p):
    pre = "p%d_" % p
    return [["volume", "dial", "row", "mode"]] + [[pre + k[0] for k in KNOBS[i:i + 4]] for i in (0, 4, 8)]


QLINKS = {                            # columns, each read from the top down
    "PART 1": part_columns(1), "PART 2": part_columns(2),
    "MOD": [["p%d_%s" % (p, k) for k in ks] for p in (1, 2) for ks in (("lrate", "ldep", "ldest", "lwave"), ("att", "rel", "acc", "pan"))],
}
QROWS = {                             # rows of four faders, each read from the left
    "STEPS 1": [["p1_f%d" % (4 * r + c) for c in range(1, 5)] for r in range(4)],
    "STEPS 2": [["p2_f%d" % (4 * r + c) for c in range(1, 5)] for r in range(4)],
    "SONG": [["sf%d" % (4 * r + c) for c in range(1, 5)] for r in range(4)],
}


def generate():
    path = root / "plugin.json"
    p = json.loads(path.read_text(encoding="utf-8"))
    p.update(name="Tribalz", manufacturer="GreasyCratez", author="GreasyCratez", kind="instrument", version=VERSION, uid=UID, category="Synth",
             license="MIT", url="https://greasy.wtf/cratez", description=DESCRIPTION)
    path.write_text(json.dumps(p, indent=2) + "\n", encoding="utf-8")
    assert len(ID) == len(params) and len({q["name"] for q in params}) == len(params)
    c = lambda s: json.dumps(s)
    src = ["// Written by tools/panel.py: do not edit. The order and the ids are permanent.", "#pragma once",
           '#include "mpc_plugin.h"', "namespace tb {", "enum Param {"]
    ids = ["p_" + q["id"] for q in params] + ["Count"]
    src += ["    " + ", ".join(ids[i:i + 12]) + "," for i in range(0, len(ids), 12)] + ["};"]
    src += ["constexpr int kKnobs = %d, kStepLanes = %d, kPart = p_p2_porta - p_p1_porta;     // a part-2 parameter = its part-1 twin + kPart"
            % (len(KNOBS), len(STEP_LANES)),
            "constexpr int kSoundCount = %d;" % len(SOUND), "constexpr int kSound[kSoundCount] = {" + ", ".join(map(str, SOUND)) + "};",
            "constexpr const char* kSegChars = %s;" % c(SEG_CHARS), "constexpr const char* kSegDots = %s;" % c(SEG_DOTS),
            "constexpr int kTimes = %d, kGates = %d, kRolls = %d;" % (len(TIMES), len(GATES), len(ROLLS))]
    for nm, a in (("kTimeText", TIMES), ("kGateText", GATES), ("kRollText", ROLLS)):
        src.append("constexpr const char* %s[] = {%s};" % (nm, ", ".join(c(t) for t in a)))
    src.append("constexpr const char* kUnit[] = {%s};" % ", ".join(c(q["unit"]) for q in params))
    src.append("inline void declare(mpc::Plugin& p)\n{")
    for q in params:
        k = q["kind"]
        if k == "choice":
            a = "{%s}, %d" % (", ".join(c(t) for t in q["choices"]), q["val"])
        elif k == "bool":
            a = "true" if q["val"] else "false"
        elif k == "int":
            a = "%d, %d, %d" % (q["lo"], q["hi"], q["val"])
        else:
            a = "%s, %s, %s, \"\", %d" % (float(q["lo"]), float(q["hi"]), float(q["val"]), q["dec"])
        call = 'mpc::%sParam("%s", "%s", %s)' % (k, q["id"], q["name"], a)
        src.append("    p.addParam(%s);" % call if q["auto"] else "    { auto q = %s; q.automatable = false; p.addParam(q); }" % call)
    src += ["}", "}  // namespace tb"]
    (root / "src").mkdir(exist_ok=True)
    (root / "src/tb_params.h").write_text("\n".join(src) + "\n", encoding="utf-8")
    print("panel: %d parameters (%d in a pattern, %d lamps), %d pages" %
          (len(params), len(SOUND), sum(q["group"] == "live" for q in params), len(TABS)))


if __name__ == "__main__":
    generate()
