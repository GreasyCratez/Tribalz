"""Bakes the whole panel: python tools/bake.py [--draft]. Paints the print, then runs Blender in three side-by-side jobs."""
import os
import subprocess
import sys
from pathlib import Path

root = Path(__file__).resolve().parents[1]
blender = os.environ.get("BLENDER", r"C:\Program Files\Blender Foundation\Blender 5.1\blender.exe")
extra = [a for a in sys.argv[1:] if a == "--draft"]
subprocess.run([sys.executable, str(root / "tools/panel_paint.py")], check=True)
jobs = [["--page", "PART 1", "--page", "PART 2"], ["--page", "STEPS 1", "--page", "STEPS 2"], ["--page", "SONG", "--page", "MOD", "--parts"]]
run = [subprocess.Popen([blender, "-b", "-P", str(root / "tools/render_plates.py"), "--"] + j + extra, stdout=subprocess.PIPE, stderr=subprocess.STDOUT) for j in jobs]
bad = 0
for p in run:
    out = p.communicate()[0].decode(errors="replace")
    if p.returncode or "Traceback" in out:
        bad += 1
        print(out[-3000:])
print("bake: %s" % ("%d job(s) FAILED" % bad if bad else "done"))
sys.exit(bad)
