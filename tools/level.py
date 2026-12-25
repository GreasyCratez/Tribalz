"""Measures every factory pattern part by part (tests/probe --level) and writes the trims that balance them: tools/bank_levels.json.

    python tools/bank.py --no-level && python tools/level.py && python tools/bank.py

Each part is measured by its loudest fifth of a second, so a sparse part is judged by its notes and not by its rests. The lower
part of a pattern sits 3 dB over the other one; a hiss or a ring far up sits lower. Then the whole pattern comes to one loudness.
"""
import json
import math
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import bank  # noqa: E402
import probe  # noqa: E402

LOW, HIGH, HISS = -17.0, -20.0, -24.0       # dB RMS of a part's loudest 0.2 s
TOTAL, PEAK = -16.5, 0.86


def measure():
    exe = probe.build()
    rows = [t.split("\t") for _, out in probe.spread(exe, [["--level", i, 8] for i in range(8)]) for t in out.splitlines() if t.count("\t") == 6]
    return {r[0]: [float(x) for x in r[1:]] for r in rows}


def main():
    trims = {}
    seen = measure()
    for p in bank.PATTERNS:
        rms, pk, one, two, cen, bal = seen[p["name"]]
        mean = [sum(v >> 1 & 127 for q, _, v in p["steps"] if q == k) / max(1, sum(q == k for q, _, v in p["steps"])) + max(0, p["sound"].get("p%d_ofs" % (k + 1), 0)) *
                (p["sound"].get("p%d_bal" % (k + 1), 0) > 50) for k in (0, 1)]
        t = []
        for k, lv in enumerate((one, two)):
            noisy = p["sound"].get("p%d_osc1" % (k + 1)) == bank.NOISE
            t.append((HISS if noisy else LOW if mean[k] < mean[1 - k] else HIGH) - lv)
        # what the two will add up to, against what they are now
        now = 10 * math.log10(10 ** (one / 10) + 10 ** (two / 10))
        then = 10 * math.log10(10 ** ((one + t[0]) / 10) + 10 ** ((two + t[1]) / 10))
        whole = min(4.0, max(-4.0, TOTAL - (rms + then - now)))
        whole = min(whole, 20 * math.log10(PEAK / pk) + now - then + 1.0)
        trims[p["name"]] = [round(max(-20.0, min(12.0, x + whole)), 1) for x in t]
        print("%-20s %6.1f dB peak %.2f  parts %6.1f %6.1f  trims %+5.1f %+5.1f  centre %5.0f Hz  L/R %+.1f dB" % (p["name"], rms, pk, one, two, *trims[p["name"]], cen, bal))
    (pathlib.Path(__file__).parent / "bank_levels.json").write_text(json.dumps(trims, indent=1, sort_keys=True) + "\n", encoding="utf-8")
    print("level: %d patterns" % len(trims))


if __name__ == "__main__":
    main()
