"""render_plates.py - Tribalz's panels, keys, knobs, dial and fader caps as 3D models, baked in Blender 5.1 (Cycles).

    python tools/panel_paint.py
    blender -b -P tools/render_plates.py -- --all [--draft]          every page in its key states, the dial and the caps
    blender -b -P tools/render_plates.py -- --page "PART 1" [--draft]
    blender -b -P tools/render_plates.py -- --parts

Writes tools/chassis/plate_<page>_<rest|lit|play>.png, dial.png (a film strip of the turning finger dip) and cap.png. make_skin.py cuts
every key and lamp out of the plates, so light and shadow always match. The normal build never runs Blender; the plates are checked in.
Positions come from panel_geom.py in screen pixels; the camera is orthographic, tilted G.TILT degrees. All geometry is original.
"""
import json
import math
import sys
from pathlib import Path

import bmesh
import bpy
from mathutils import Vector

TOOLS = Path(__file__).resolve().parent
sys.path.insert(0, str(TOOLS))
import panel_geom as G  # noqa: E402

ARGS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
DRAFT = "--draft" in ARGS
ALL = "--all" in ARGS
OUT = TOOLS / "chassis"
T, ST, CT, Z = math.radians(G.TILT), G.ST, G.CT, G.PANEL_Z
KEY_H = G.KEY_Z
DIP_FRAMES, DIP_BOX = 61, 88
RADIUS = {"rubber": 8, "step": 9, "round": 17, "black": 7, "tab": 7}


def wx(px):
    return (px - G.W / 2.0) / G.PPU


def wy(py, z):
    return ((G.H / 2.0 - py) / G.PPU - z * ST) / CT


def srgb(c):
    return tuple((v / 255.0) / 12.92 if v / 255.0 <= 0.04045 else ((v / 255.0 + 0.055) / 1.055) ** 2.4 for v in c)


def setup(clear=False):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    s = bpy.context.scene
    s.render.engine = "CYCLES"
    s.cycles.samples = 40 if DRAFT else 192
    s.cycles.use_denoising = True
    prefs = bpy.context.preferences.addons["cycles"].preferences
    for backend in ("OPTIX", "CUDA", "HIP", "METAL"):
        try:
            prefs.compute_device_type = backend
            prefs.refresh_devices()
            if any(d.type == backend for d in prefs.devices):
                for d in prefs.devices:
                    d.use = d.type == backend
                s.cycles.device = "GPU"
                break
        except (TypeError, RuntimeError):
            continue
    s.render.resolution_x, s.render.resolution_y, s.render.resolution_percentage = G.W, G.H, 100
    s.render.film_transparent = clear
    s.render.image_settings.color_mode = "RGBA" if clear else "RGB"
    s.world = bpy.data.worlds.new("Studio")
    s.world.use_nodes = True
    bg = s.world.node_tree.nodes["Background"]
    bg.inputs[0].default_value, bg.inputs[1].default_value = (0.90, 0.95, 1.0, 1), 0.30
    s.view_settings.view_transform, s.view_settings.look, s.view_settings.exposure = "Standard", "None", 0.24

    def area(loc, power, color, size, height, aim=(0, 0, 0.3)):
        bpy.ops.object.light_add(type="AREA", location=loc)
        o = bpy.context.object
        o.rotation_euler = (Vector(aim) - o.location).to_track_quat("-Z", "Y").to_euler()
        o.data.energy, o.data.color, o.data.shape, o.data.size, o.data.size_y = power, color, "RECTANGLE", size, height
    area((-5, 9, 14), 1500, (1.0, 0.985, 0.96), 9, 5)
    area((3, -11, 11), 480, (0.96, 0.98, 1.0), 14, 4)
    area((11, 4, 8), 260, (0.92, 0.96, 1.0), 4, 8)
    bpy.ops.object.camera_add(location=(0, -ST * 40, CT * 40), rotation=(T, 0, 0))
    cam = bpy.context.object
    cam.data.type, cam.data.ortho_scale, cam.data.clip_end = "ORTHO", G.W / G.PPU, 500
    s.camera = cam
    return s


def material(name, rgb, metal=0.0, rough=0.4, spec=0.5, glow=0.0, coat=0.0):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    p = m.node_tree.nodes["Principled BSDF"]
    c = (*srgb(rgb), 1)
    for k, v in (("Base Color", c), ("Metallic", metal), ("Roughness", rough), ("Specular IOR Level", spec), ("Coat Weight", coat), ("Coat Roughness", 0.08)):
        p.inputs[k].default_value = v
    if glow:
        p.inputs["Emission Color"].default_value, p.inputs["Emission Strength"].default_value = c, glow
    return m


def grain(m, scale, strength, stretch=(1, 1, 1)):
    nt = m.node_tree
    geo, mp, noise, bump = (nt.nodes.new("ShaderNode" + n) for n in ("NewGeometry", "Mapping", "TexNoise", "Bump"))
    mp.inputs["Scale"].default_value = stretch
    noise.inputs["Scale"].default_value = scale
    bump.inputs["Strength"].default_value, bump.inputs["Distance"].default_value = strength, 0.01
    nt.links.new(geo.outputs["Position"], mp.inputs["Vector"])
    nt.links.new(mp.outputs["Vector"], noise.inputs["Vector"])
    nt.links.new(noise.outputs["Fac"], bump.inputs["Height"])
    nt.links.new(bump.outputs["Normal"], nt.nodes["Principled BSDF"].inputs["Normal"])
    return m


def printed(m, picture, z, side, glow=0.0):
    """The panel print, laid on every surface that looks up at height z; the sides keep one colour."""
    nt = m.node_tree
    p = nt.nodes["Principled BSDF"]
    geo, mp, tex, sep, top, mix = (nt.nodes.new("ShaderNode" + n) for n in ("NewGeometry", "Mapping", "TexImage", "SeparateXYZ", "MapRange", "Mix"))
    mp.inputs["Scale"].default_value = (G.PPU / G.W, G.PPU * CT / G.H, 1)
    mp.inputs["Location"].default_value = (0.5, 0.5 + z * ST * G.PPU / G.H, 0)
    tex.image, tex.extension, tex.interpolation = bpy.data.images.load(str(OUT / picture)), "EXTEND", "Cubic"
    top.inputs["From Min"].default_value, top.inputs["From Max"].default_value = 0.60, 0.95
    mix.data_type = "RGBA"
    mix.inputs["A"].default_value = (*srgb(side), 1)
    for a, b in ((geo.outputs["Position"], mp.inputs["Vector"]), (mp.outputs["Vector"], tex.inputs["Vector"]), (geo.outputs["Normal"], sep.inputs["Vector"]),
                 (sep.outputs["Z"], top.inputs["Value"]), (top.outputs["Result"], mix.inputs["Factor"]), (tex.outputs["Color"], mix.inputs["B"]),
                 (mix.outputs["Result"], p.inputs["Base Color"])):
        nt.links.new(a, b)
    if glow:
        nt.links.new(mix.outputs["Result"], p.inputs["Emission Color"])
        p.inputs["Emission Strength"].default_value = glow
    return m


def mesh(name, loops, mat, caps=True, smooth=True):
    bm = bmesh.new()
    rows = [[bm.verts.new(v) for v in loop] for loop in loops]
    n = len(rows[0])
    for a, b in zip(rows, rows[1:]):
        for i in range(n):
            j = (i + 1) % n
            bm.faces.new((a[i], a[j], b[j], b[i]))
    if caps:
        bm.faces.new(rows[-1])
        bm.faces.new(list(reversed(rows[0])))
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    for f in me.polygons:
        f.use_smooth = smooth and len(f.vertices) == 4
    o = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(o)
    me.materials.append(mat)
    return o


def outline(q, r, z_at, inset, z, n=10):
    """A rounded rectangle on the screen as a loop in the world. q is where its top (at height z_at) shows."""
    x0, x1 = wx(q[0]) + inset, wx(q[2]) - inset
    y1, y0 = wy(q[1], z_at) - inset, wy(q[3], z_at) + inset
    r = max(0.002, r / G.PPU - inset)
    out = []
    for cx, cy, a0 in ((x1 - r, y1 - r, 0), (x0 + r, y1 - r, 90), (x0 + r, y0 + r, 180), (x1 - r, y0 + r, 270)):
        for i in range(n + 1):
            a = math.radians(a0 + 90.0 * i / n)
            out.append((cx + r * math.cos(a), cy + r * math.sin(a), z))
    return out


def tablet(name, q, r, z0, z1, mat, bevel=0.03):
    """A rounded block with a rolled top edge."""
    loops = [outline(q, r, z1, 0, z0)]
    for i in range(6):
        a = math.radians(90.0 * i / 5)
        loops.append(outline(q, r, z1, bevel * (1 - math.cos(a)), z1 - bevel * (1 - math.sin(a))))
    return mesh(name, loops, mat)


def lathe(name, px, py, profile, mat, flutes=0, depth=0.0, seg=160, z=Z):
    x, y = wx(px), wy(py, z)
    loops = []
    for h, r, k in profile:
        loop = []
        for i in range(seg):
            a = math.tau * i / seg
            g = (0.5 - 0.5 * math.cos(flutes * a)) ** 1.4 if flutes else 0.0
            q = r * (1 - depth * k * g)
            loop.append((x + q * math.cos(a), y + q * math.sin(a), z + h))
        loops.append(loop)
    return mesh(name, loops, mat)


def knob(px, py, k, mat, ring):
    """Black, a skirt with bumps under a smooth rolled top. The white wedge is a film strip of the skin."""
    R, H = G.KNOB_R * k, G.KNOB_H * k
    lathe("Knob gap", px, py, [(0, R * 1.05, 0), (0.004, R * 1.05, 0)], ring)
    lathe("Knob", px, py, [(0.0, R, 0), (0.10 * H, R, 0), (0.16 * H, 0.985 * R, 0.4), (0.22 * H, 0.98 * R, 1), (0.55 * H, 0.95 * R, 1), (0.66 * H, 0.935 * R, 0.5),
                           (0.76 * H, 0.915 * R, 0), (0.88 * H, 0.885 * R, 0), (0.96 * H, 0.84 * R, 0), (1.0 * H, 0.77 * R, 0), (1.0 * H, 0.02 * R, 0)],
          mat, 18, 0.10, 324)


def dial_body(px, py, mat):
    R, H = G.DIAL_R, G.DIAL_H
    return lathe("Dial", px, py, [(0, R, 0), (0.60 * H, 0.985 * R, 0), (0.80 * H, 0.972 * R, 0), (0.93 * H, 0.945 * R, 0), (1.0 * H, 0.905 * R, 0)], mat, seg=220)


def dip_cutter(px, py, turn):
    a, d = G.DIP_R, 0.115
    r = (a * a + d * d) / (2 * d)
    x = wx(px) + G.DIP_AT * math.sin(turn)
    y = wy(py, Z) + G.DIP_AT * math.cos(turn)
    bpy.ops.mesh.primitive_uv_sphere_add(segments=96, ring_count=64, radius=r, location=(x, y, Z + G.DIAL_H + r - d))
    o = bpy.context.object
    bpy.ops.object.shade_smooth()
    o.hide_render = True
    return o


def dial_material():
    return grain(material("Dial", (50, 51, 54), 0.0, 0.42, 0.5), 260.0, 0.035)


def black_rubber():
    return material("Knob", (30, 30, 32), 0.0, 0.40, 0.42)


def led(px, py, color, lit, ring):
    lathe("Lamp ring", px, py, [(0, 0.066, 0), (0.008, 0.066, 0), (0.012, 0.060, 0), (0.012, 0.01, 0)], ring, seg=40)
    dark = tuple(int(v * 0.22) for v in color)
    m = material("Lamp", color if lit else dark, 0.0, 0.18, 0.6, glow=1.25 if lit else 0.0, coat=0.6)
    lathe("Lamp", px, py, [(0.01, 0.047, 0), (0.025, 0.044, 0), (0.040, 0.034, 0), (0.049, 0.018, 0), (0.051, 0.003, 0)], m, seg=40)


def scene_page(name, state, clear=False):
    s = setup(clear)
    lit = state != "rest"
    case = grain(material("Case", G.CASE, 0.0, 0.52, 0.4), 330.0, 0.09)
    slot = material("Slot", (6, 6, 7), 0.0, 0.7, 0.2)
    glass = material("Glass", (7, 6, 7), 0.0, 0.10, 0.35)
    black, ring = black_rubber(), material("Ring", (14, 13, 14), 0.0, 0.45, 0.3)
    pic = "print_%s_%s.png" % (G.slug(name), state)
    alu = grain(printed(material("Aluminium", G.ALU, 0.0, 0.5, 0.10), "print_%s_panel.png" % G.slug(name), Z, G.ALU), 60.0, 0.05, (0.10, 9.0, 1.0))
    mesh("Under", [outline((-200, -200, G.W + 200, G.H + 200), 2, 0, 0, 0.0), outline((-200, -200, G.W + 200, G.H + 200), 2, 0, 0, 0.02)], slot)
    tablet("Panel", (9, 5, G.W - 9, G.H - 6), 20, 0.1, Z, alu, 0.01)
    out, inn, top = (1, 0, G.W - 1, G.H - 1), G.PLATE, Z + 0.10
    loops = [outline(out, 30, top, 0, 0.0)]
    loops += [outline(out, 30, top, 0.05 * (1 - math.cos(a)), top - 0.05 * (1 - math.sin(a))) for a in (math.radians(18 * i) for i in range(6))]
    loops += [outline(inn, 13, Z, -0.035 * math.cos(a), top - 0.035 * (1 - math.sin(a)) if math.sin(a) > 0 else Z - 0.01) for a in (math.radians(90 - 18 * i) for i in range(6))]
    mesh("Case", loops, case, caps=False)

    glows = {"rest": 0.0, "lit": 0.34, "play": 0.42}
    side = G.RUBBER if not lit else G.RED if state == "play" else G.PINK
    face = printed(material("Key", G.RUBBER, 0.0, 0.44, 0.35), pic, Z + KEY_H, tuple(int(v * 0.90) for v in side), glows[state])
    for kname, (q, kind) in G.keys(name).items():
        r = RADIUS[kind]
        tablet("Key well", (q[0] - 3, q[1] - 2, q[2] + 3, q[3] + 5), r + 3, Z - 0.02, Z + 0.006, slot, 0.004)
        tablet("Key", q, r, Z, Z + KEY_H, face, 0.034)

    if name.startswith("PART"):
        x0, y0, x1, y1 = G.WINDOW
        tablet("Window frame", (x0 - 4, y0 - 4, x1 + 4, y1 + 4), 8, Z, Z + 0.03, ring, 0.02)
        tablet("Window", (x0, y0, x1, y1), 5, Z, Z + 0.036, glass, 0.004)
        lathe("Dial gap", *G.DIAL, [(0, G.DIAL_R * 1.045, 0), (0.004, G.DIAL_R * 1.045, 0)], slot)
        dial_body(*G.DIAL, dial_material())
    if name != "MOD":
        x0, y0, x1, y1 = G.INFO
        tablet("Info frame", (x0 - 3, y0 - 3, x1 + 3, y1 + 3), 7, Z, Z + 0.022, ring, 0.014)
        tablet("Info", (x0, y0, x1, y1), 5, Z, Z + 0.027, glass, 0.004)
        for row, color in zip(G.SEL_LEDS, (G.GREEN, G.LED_RED)):
            for x, y in row:
                led(x, y, color, lit, ring)
    lamps = G.PART_LEDS if name.startswith("PART") else G.STEPS_LEDS if name.startswith("STEPS") else {}
    for spots in lamps.values():
        for x, y in spots:
            led(x, y, G.LED_RED, lit, ring)
    for x, y, kind in G.knobs(name).values():
        knob(x, y, G.MINI if kind == "mini" else 1.0, black, slot)
    if name.startswith("STEPS") or name == "SONG":
        for k in range(16):
            tablet("Value glass", G.fader_window(name, k), 4, Z, Z + 0.012, glass, 0.004)
    return s


def render(s, path, box=None):
    s.render.use_border = bool(box)
    if box:
        x0, y0, x1, y1 = box
        s.render.use_crop_to_border = True
        s.render.border_min_x, s.render.border_max_x = x0 / G.W, x1 / G.W
        s.render.border_min_y, s.render.border_max_y = 1 - y1 / G.H, 1 - y0 / G.H
    s.render.filepath = str(OUT / path)
    bpy.ops.render.render(write_still=True)


def dial_box():
    cx, cy = G.DIAL[0], G.DIAL[1] - G.DIAL_H * ST * G.PPU
    x, y = int(round(cx - DIP_BOX / 2)), int(round(cy - DIP_BOX / 2))
    return (x, y, x + DIP_BOX, y + DIP_BOX)


def render_parts():
    s = scene_page("PART 1", "rest")
    s.cycles.samples = 32 if DRAFT else 128
    dial = bpy.data.objects["Dial"]
    (OUT / "dial").mkdir(exist_ok=True)
    for f in range(DIP_FRAMES):
        cut = dip_cutter(*G.DIAL, math.radians(-G.SWEEP / 2 + G.SWEEP * f / (DIP_FRAMES - 1)))
        cut.data.materials.append(dial.data.materials[0])
        mod = dial.modifiers.new("Dip", "BOOLEAN")
        mod.operation, mod.object, mod.solver = "DIFFERENCE", cut, "EXACT"
        render(s, "dial/%02d.png" % f, dial_box())
        dial.modifiers.remove(mod)
        bpy.data.objects.remove(cut)
    s = setup(True)
    body, white = material("Cap", (46, 47, 50), 0.0, 0.40, 0.5), material("Cap line", (250, 250, 246), 0.0, 0.4, 0.3, 0.35)
    w, h, z1 = G.CAP_W, G.CAP_H, 0.62
    q = (100, 100, 100 + w, 100 + h)
    tablet("Cap", (q[0] + 2, q[1] + 1, q[2] - 2, q[3] - 5), 5, z1 - 0.16, z1, body, 0.05)
    tablet("Line", (q[0] + 4, q[1] + 10.5, q[2] - 4, q[1] + 14.5), 1, z1 - 0.02, z1 + 0.004, white, 0.003)
    render(s, "cap.png", q)


OUT.mkdir(exist_ok=True)
pages = G.PAGES if ALL else [b for a, b in zip(ARGS, ARGS[1:]) if a == "--page"]
for pname in pages:
    for st in ("rest", "lit") if pname == "MOD" else ("rest", "lit", "play"):
        render(scene_page(pname, st), "%s_%s_%s.png" % ("draft" if DRAFT else "plate", G.slug(pname), st))
if ALL or "--parts" in ARGS:
    render_parts()
(OUT / "dial.json").write_text(json.dumps({"box": dial_box(), "frames": DIP_FRAMES}) + "\n")
