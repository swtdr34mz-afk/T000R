#!/usr/bin/env python3
"""T000R!'s parts as real objects: modelled here, lit by one studio lamp at the upper left, rendered with Blender's Cycles
   (the method of VORSPIEL's tools/parts/render_parts.py).
   pip install bpy;  python3 render_parts.py OUTDIR [knob|fader|morph|key|screw ...]     (PPU, SAMPLES: environment)
   Lengths are panel units (the panel is 1600 x 988). The camera looks down on the panel, tilted a hair (TILT); the
   picture is stretched by 1/cos so that round stays round. A lit key is two pictures: the key itself, and the light
   alone (white on black): the panel tints it and adds it."""
import bpy, math, sys, os, random
from mathutils import Vector
OUT = sys.argv[1]; WHAT = sys.argv[2:] or ["knob", "fader", "morph", "key", "screw"]
TILT = math.radians(-9)
PPU = float(os.environ.get("PPU", "0"))
SAMPLES = int(os.environ.get("SAMPLES", "160"))
os.makedirs(OUT, exist_ok=True)

def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    s = bpy.context.scene
    s.render.engine = "CYCLES"; s.cycles.device = "CPU"; s.cycles.samples = SAMPLES
    s.cycles.use_denoising = True; s.cycles.denoiser = "OPENIMAGEDENOISE"
    s.cycles.max_bounces = 8; s.render.film_transparent = True
    s.view_settings.view_transform = "Standard"
    s.render.image_settings.file_format = "PNG"; s.render.image_settings.color_mode = "RGBA"
    w = bpy.data.worlds.new("w"); s.world = w; w.use_nodes = True
    w.node_tree.nodes["Background"].inputs[0].default_value = (0.9, 0.95, 1.0, 1); w.node_tree.nodes["Background"].inputs[1].default_value = 0.36
    def area(loc, size, power, col=(1, 1, 1), sy=None):
        l = bpy.data.lights.new("a", "AREA"); l.energy = power; l.size = size; l.color = col
        if sy: l.shape = "RECTANGLE"; l.size_y = sy
        o = bpy.data.objects.new("a", l); s.collection.objects.link(o); o.location = loc
        o.rotation_euler = (Vector((0, 0, 0)) - Vector(loc)).to_track_quat("-Z", "Y").to_euler(); return o
    area((-170, 285, 430), 290, 3.2e6, (1.0, 0.985, 0.96))            # the lamp: upper left, a softbox
    area((60, -420, 260), 420, 1.6e5, (0.93, 0.96, 1.0), 60)          # the room in front: lets the near edge glint
    return s

def camera(s, w, h, cx, cy, ppu):
    c = bpy.data.cameras.new("c"); c.type = "ORTHO"; c.clip_end = 5000
    hh = h * math.cos(TILT)
    c.sensor_fit = "HORIZONTAL"; c.ortho_scale = w
    o = bpy.data.objects.new("c", c); s.collection.objects.link(o); s.camera = o
    o.rotation_euler = (TILT, 0, 0)
    d = Vector((0, -math.sin(TILT), math.cos(TILT))) * 1000
    o.location = Vector((cx, cy, 0)) + d
    s.render.resolution_x = round(w * ppu); s.render.resolution_y = round(hh * ppu); s.render.resolution_percentage = 100

def mat(name, col, rough, metal=0.0, spec=0.5, bump=0.0, bscale=3.0, aniso=0.0, emit=None, power=0.0, trans=0.0, rvar=0.0, stretch=(1, 1, 1)):
    m = bpy.data.materials.new(name); m.use_nodes = True; nt = m.node_tree; p = nt.nodes["Principled BSDF"]
    p.inputs["Base Color"].default_value = (*col, 1); p.inputs["Roughness"].default_value = rough; p.inputs["Metallic"].default_value = metal
    p.inputs["Specular IOR Level"].default_value = spec; p.inputs["Anisotropic"].default_value = aniso
    p.inputs["Transmission Weight"].default_value = trans
    if emit: p.inputs["Emission Color"].default_value = (*emit, 1); p.inputs["Emission Strength"].default_value = power
    if bump or rvar:
        t = nt.nodes.new("ShaderNodeTexCoord"); mp = nt.nodes.new("ShaderNodeMapping"); mp.inputs["Scale"].default_value = stretch
        nt.links.new(t.outputs["Object"], mp.inputs[0])
        n = nt.nodes.new("ShaderNodeTexNoise"); n.inputs["Scale"].default_value = bscale; n.inputs["Detail"].default_value = 6
        nt.links.new(mp.outputs[0], n.inputs["Vector"])
        if bump:
            b = nt.nodes.new("ShaderNodeBump"); b.inputs["Strength"].default_value = bump; b.inputs["Distance"].default_value = 0.25
            nt.links.new(n.outputs[0], b.inputs["Height"]); nt.links.new(b.outputs[0], p.inputs["Normal"])
        if rvar:
            n2 = nt.nodes.new("ShaderNodeTexNoise"); n2.inputs["Scale"].default_value = 0.06; n2.inputs["Detail"].default_value = 3
            nt.links.new(mp.outputs[0], n2.inputs["Vector"])
            r = nt.nodes.new("ShaderNodeMapRange"); r.inputs[3].default_value = rough - rvar; r.inputs[4].default_value = rough + rvar; r.inputs[1].default_value = 0.3; r.inputs[2].default_value = 0.7
            nt.links.new(n2.outputs[0], r.inputs[0]); nt.links.new(r.outputs[0], p.inputs["Roughness"])
    return m

def lathe(s, prof, mats, seg=256, name="l"):
    """prof: [(r, z, material of the ring up to the next point)]"""
    v, f, mi = [], [], []
    for r, z, _ in prof:
        for i in range(seg):
            a = 2 * math.pi * i / seg; v.append((r * math.cos(a), r * math.sin(a), z))
    for k in range(len(prof) - 1):
        for i in range(seg):
            j = (i + 1) % seg; f.append((k * seg + i, k * seg + j, (k + 1) * seg + j, (k + 1) * seg + i)); mi.append(prof[k][2])
    me = bpy.data.meshes.new(name); me.from_pydata(v, [], f)
    for m in mats: me.materials.append(m)
    for i, p in enumerate(me.polygons): p.material_index = mi[i]; p.use_smooth = True
    me.update(); o = bpy.data.objects.new(name, me); s.collection.objects.link(o)
    try: me.set_sharp_from_angle(angle=math.radians(24))
    except Exception: pass
    return o

def catcher(s, hole=None):
    if hole is None: bpy.ops.mesh.primitive_plane_add(size=1200)
    o = bpy.context.object; o.is_shadow_catcher = True
    o.data.materials.append(mat("panel", (0.26, 0.29, 0.35), 0.5)); return o

def render(s, name):
    f = os.path.join(OUT, name + ".png"); s.render.filepath = f; bpy.ops.render.render(write_still=True)
    # upright again (1/cos), and the shadow's last breath fades out before the picture's edge: no box round a part
    import numpy as np
    from PIL import Image
    im = Image.open(f).convert("RGBA"); im = im.resize((im.size[0], round(im.size[1] / math.cos(TILT))), Image.LANCZOS)
    a = np.asarray(im).astype(np.float32); h, w = a.shape[:2]; m = 0.10
    ex = np.clip(np.minimum(np.arange(w) + 0.5, w - 0.5 - np.arange(w)) / (m * w), 0, 1); ey = np.clip(np.minimum(np.arange(h) + 0.5, h - 0.5 - np.arange(h)) / (m * h), 0, 1)
    e = ex[None, :] * ey[:, None]; e = e * e * (3 - 2 * e); al = a[..., 3] / 255
    al = np.where(al < 0.97, np.clip((al - 0.02) / 0.98, 0, 1) * e, al); a[..., 3] = al * 255; a[al <= 0] = 0
    Image.fromarray(np.clip(a + 0.5, 0, 255).astype(np.uint8)).save(f, optimize=True)

def box(s, w, h, z0, z1, bev, m, loc=(0, 0)):
    bpy.ops.mesh.primitive_cube_add(size=1, location=(loc[0], loc[1], (z0 + z1) / 2)); o = bpy.context.object; o.scale = (w, h, z1 - z0)
    bpy.ops.object.transform_apply(scale=True); b = o.modifiers.new("b", "BEVEL"); b.width = bev; b.segments = 4; o.data.materials.append(m)
    for p in o.data.polygons: p.use_smooth = True
    return o


PLASTIC = (0.0068, 0.0078, 0.0112)

def knob(name, seed, ppu):
    """a satin black knob, R = 20: a steep skirt, a broad chamfer (its line is painted by the panel), a dished cap"""
    s = reset(); s.cycles.seed = seed; catcher(s); random.seed(seed); R = 20.0; H = 21.0
    m = mat("body", tuple(c * random.uniform(0.9, 1.15) for c in PLASTIC), 0.40, 0.0, 0.5, bump=0.10, bscale=3.2, rvar=0.05)
    top = mat("top", tuple(c * random.uniform(1.0, 1.3) for c in PLASTIC), 0.36, 0.0, 0.5, bump=0.08, bscale=3.0, rvar=0.09)
    prof = [(R * 1.0, 0.8, 0), (R * 1.0, 3.0, 0), (R * 0.985, 9.0, 0), (R * 0.965, 14.2, 0)]
    prof += [(R * 0.965 - 1.6 * (1 - math.cos(t)), 14.2 + 1.9 * math.sin(t), 0) for t in (0.3, 0.6, 0.9, 1.15)]
    prof += [(R * 0.80, 18.2, 0), (R * 0.70, 20.0, 0), (R * 0.665, 20.65, 0), (R * 0.635, H, 1), (R * 0.60, H - 0.05, 1), (R * 0.50, H - 0.55, 1), (R * 0.32, H - 1.05, 1), (R * 0.12, H - 1.25, 1), (0.001, H - 1.27, 1)]
    o = lathe(s, prof, [m, top]); o.rotation_euler[2] = seed
    camera(s, 80, 80, 0, 17.0 * math.tan(TILT) * -1.0 * -1.0, ppu); render(s, name)

def profile(s, w, pts, m, taper=0.5, seg=14):
    """a cap: the outline pts (y, z) drawn along x, its ends rounded over and drawn in a little"""
    xs = [];
    for k in range(seg + 1):
        t = math.pi / 2 * k / seg; xs.append((-w / 2 + 1.5 * (1 - math.sin(t)), 1 - 0.060 * (1 - math.cos(math.pi / 2 - t))))
    xs = [(x, q) for x, q in xs]; xs += [(-x, q) for x, q in reversed(xs)]
    xs.sort(); n = len(pts); v = []; f = []
    zt = max(z for _, z in pts)
    for x, q in xs:
        for y, z in pts: v.append((x * (1 + taper / w * 2 * (1 - z / zt)), y * q, z * (0.5 + 0.5 * q) if z > 0 else z))
    for a in range(len(xs) - 1):
        for b in range(n - 1): f.append((a * n + b, (a + 1) * n + b, (a + 1) * n + b + 1, a * n + b + 1))
    f.append(tuple(range(n))); f.append(tuple(reversed(range((len(xs) - 1) * n, len(xs) * n))))
    me = bpy.data.meshes.new("cap"); me.from_pydata(v, [], f); me.materials.append(m)
    for p in me.polygons: p.use_smooth = True
    me.update(); o = bpy.data.objects.new("cap", me); s.collection.objects.link(o)
    bpy.context.view_layer.objects.active = o; o.select_set(True); bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT"); bpy.ops.mesh.normals_make_consistent(inside=False); bpy.ops.object.mode_set(mode="OBJECT")
    me.set_sharp_from_angle(angle=math.radians(32)); return o

def fader(name, seed, ppu, red=False, upright=False):
    """a fader cap 40 x 28: two lips, a hollow between them for the finger, a white line let into its ridge"""
    s = reset(); s.cycles.seed = seed; catcher(s); random.seed(seed); L = 28.0
    col = (0.17, 0.006, 0.008) if red else tuple(c * random.uniform(0.95, 1.15) for c in PLASTIC)
    m = mat("cap", col, 0.50, 0.0, 0.42, bump=0.08, bscale=3.0, rvar=0.06)
    pts = [(-L / 2, 1.2), (-L / 2 + 0.6, 9.0), (-L / 2 + 1.5, 15.6), (-L / 2 + 2.3, 16.7), (-L / 2 + 3.4, 17.0), (-L / 2 + 4.6, 16.7)]
    for k in range(1, 19):
        t = k / 18.0; pts.append((-L / 2 + 4.6 + (L / 2 - 4.6 - 1.5) * t, 16.7 - 1.2 * t - 1.1 * math.sin(math.pi * t) ** 1.5))
    pts += [(-1.5, 15.5), (-1.1, 15.6)]; pts = pts + [(-y, z) for y, z in reversed(pts)]
    o = profile(s, 40.0 - 2.8, pts, m)
    line = box(s, 40.0 - 2.9, 1.9, 13.0, 15.82, 0.25, mat("line", (0.80, 0.82, 0.84), 0.45, 0.0, 0.4))
    if upright:
        for q in (o, line): q.rotation_euler[2] = math.radians(90)
    w, h = (80.0, 92.0) if upright else (92.0, 80.0)
    camera(s, w, h, 0, 13.0 * math.tan(TILT), ppu); render(s, name)

KEYS = {"a": (46, 26), "c": (36, 26), "d": (40, 22), "e": (40, 15), "f": (66, 26), "g": (62, 56), "h": (44, 44)}
def key(name, w, h, ppu, glow, seed):
    """a key: a glossy rounded rim, a satin face let into it a hair; the big ones with a lamp's little window on top"""
    s = reset(); s.cycles.seed = seed; random.seed(seed); big = h > 50
    cap = tuple(c * q * random.uniform(0.9, 1.05) for c, q in zip(PLASTIC, (0.85, 1.0, 1.25)))
    rim = mat("rim", tuple(c * 0.6 for c in cap), 0.24, 0.0, 0.5, bump=0.03, bscale=1.5)
    face = mat("face", cap, 0.40, 0.0, 0.5, bump=0.09, bscale=3.4, rvar=0.08)
    z = 7.5 if big else 5.0; r = 3.2 if big else 2.4
    def rounded(w, h, z0, z1, rad, bev, m):
        n = 10; ring = []
        for cx, cy, a0 in ((w / 2 - rad, h / 2 - rad, 0), (-w / 2 + rad, h / 2 - rad, 90), (-w / 2 + rad, -h / 2 + rad, 180), (w / 2 - rad, -h / 2 + rad, 270)):
            for i in range(n + 1): a = math.radians(a0 + 90 * i / n); ring.append((cx + rad * math.cos(a), cy + rad * math.sin(a), math.cos(a), math.sin(a)))
        lv = [(0, z0)] + [(bev * (1 - math.cos(t)), z1 - bev + bev * math.sin(t)) for t in [math.pi / 2 * k / 8 for k in range(9)]]
        N = len(ring); v = [(x - c * d, y - q * d, zz) for d, zz in lv for x, y, c, q in ring]
        f = [(j * N + i, j * N + (i + 1) % N, (j + 1) * N + (i + 1) % N, (j + 1) * N + i) for j in range(len(lv) - 1) for i in range(N)] + [tuple(range((len(lv) - 1) * N, len(lv) * N))]
        me = bpy.data.meshes.new("r"); me.from_pydata(v, [], f); me.materials.append(m)
        for p in me.polygons: p.use_smooth = len(p.vertices) == 4
        o = bpy.data.objects.new("r", me); s.collection.objects.link(o); return o
    seat = mat("seat", (0.002, 0.002, 0.0025), 0.7, 0.0, 0.1)
    if glow:
        for l in list(s.objects):
            if l.type == "LIGHT": bpy.data.objects.remove(l)
        s.world.node_tree.nodes["Background"].inputs[1].default_value = 0.0; s.render.film_transparent = False
        bpy.ops.mesh.primitive_plane_add(size=1200); bpy.context.object.data.materials.append(mat("panel", (0.30, 0.30, 0.30), 0.55))
    else: catcher(s)
    rounded(w + 1.6, h + 1.6, -1, 0.5, r + 0.8, 0.3, seat)
    rounded(w, h, 0.2, z, r, 1.7 if big else 1.4, rim)
    e = 2.6 if big else 2.1; fw, fh = w - 2 * e, h - 2 * e
    q = rounded(fw, fh, z - 1, z + 0.35, max(0.9, r - 1.2), 0.45, face)
    if glow:
        for m, k0 in ((face, 1.0), (rim, 0.34)):
            nt = m.node_tree; p = nt.nodes["Principled BSDF"]; t = nt.nodes.new("ShaderNodeTexCoord"); mp = nt.nodes.new("ShaderNodeMapping"); mp.vector_type = "TEXTURE"
            cy = h * 0.27 if big else 0.0
            mp.inputs["Location"].default_value = (0, cy, 0); mp.inputs["Scale"].default_value = ((w * 0.80, h * 0.92, 1e4) if big else (w * 0.66, h * 0.95, 1e4))
            g = nt.nodes.new("ShaderNodeTexGradient"); g.gradient_type = "SPHERICAL"; c = nt.nodes.new("ShaderNodeValToRGB"); ce = c.color_ramp.elements
            ce[0].color = (0.035, 0.035, 0.035, 1); ce[1].color = (1, 1, 1, 1); x = ce.new(0.45); x.color = (0.17, 0.17, 0.17, 1); x = ce.new(0.75); x.color = (0.44, 0.44, 0.44, 1)
            nt.links.new(t.outputs["Object"], mp.inputs[0]); nt.links.new(mp.outputs[0], g.inputs[0]); nt.links.new(g.outputs[0], c.inputs[0]); nt.links.new(c.outputs[0], p.inputs["Emission Color"]); p.inputs["Emission Strength"].default_value = k0 * (0.75 if big else 0.9)
    if big:
        ww, wh = 15.0, 5.0
        lens = mat("lens", (0.05, 0.055, 0.065), 0.18, 0.0, 0.6) if not glow else mat("lens", (0.5, 0.5, 0.5), 0.3, emit=(1, 1, 1), power=2.6)
        o = rounded(ww, wh, z - 1, z + 0.62, 1.0, 0.25, lens); o.location.y = h * 0.27
        o = rounded(ww + 1.4, wh + 1.4, z - 1, z + 0.42, 1.4, 0.1, seat); o.location.y = h * 0.27
    M = 26.0; camera(s, w + 2 * M, h + 2 * M, 0, z * 0.8 * math.tan(TILT), ppu)
    if not glow: return render(s, name)
    s.render.image_settings.color_mode = "RGB"; f = os.path.join(OUT, name + ".png"); s.render.filepath = f; bpy.ops.render.render(write_still=True)
    import numpy as np
    from PIL import Image
    im = Image.open(f).convert("L"); im = im.resize((im.size[0], round(im.size[1] / math.cos(TILT))), Image.LANCZOS); a = np.asarray(im).astype(np.float32); hh, wwd = a.shape; mm = 0.16
    ex = np.clip(np.minimum(np.arange(wwd) + 0.5, wwd - 0.5 - np.arange(wwd)) / (mm * wwd), 0, 1); ey = np.clip(np.minimum(np.arange(hh) + 0.5, hh - 0.5 - np.arange(hh)) / (mm * hh), 0, 1)
    k = ex[None, :] * ey[:, None]; Image.fromarray(np.clip(a * k * k * (3 - 2 * k), 0, 255).astype(np.uint8)).save(f)

def screw(name, seed, ppu):
    """a round-headed screw, nickel, its hexagon socket"""
    s = reset(); s.cycles.seed = seed; catcher(s); R = 6.4
    ni = mat("ni", (0.55, 0.55, 0.56), 0.28, 1.0, bump=0.05, bscale=1.5, rvar=0.08); dk = mat("dk", (0.015, 0.015, 0.017), 0.6)
    lathe(s, [(R + 0.9, 0.05, 1), (R + 0.1, 0.1, 1), (R, 0.2, 0), (R, 0.9, 0)] + [(R * math.cos(t), 0.9 + 2.2 * math.sin(t), 0) for t in [0.15 * k for k in range(1, 9)]] + [(2.75, 3.05, 0), (2.6, 2.9, 1), (2.55, 1.0, 1), (0.001, 1.0, 1)], [ni, dk], 128)
    o = lathe(s, [(2.62, 2.75, 0), (2.35, 2.55, 0), (2.3, 1.0, 1), (0.001, 0.98, 1)], [ni, dk], 6, "hex"); o.rotation_euler[2] = seed * 0.7
    for p in o.data.polygons: p.use_smooth = False
    camera(s, 30, 30, 0, 0, ppu); render(s, name)

if "knob" in WHAT:
    for i in range(int(os.environ.get("VARIANTS", "4"))): knob(f"knob{i}", 11 + i, PPU or 7)
if "fader" in WHAT:
    for i in range(2): fader(f"fader{i}", 31 + i, PPU or 6)
if "morph" in WHAT: fader("morph", 41, PPU or 6, True, True)
if "key" in WHAT:
    for k in os.environ.get("KEYS", "acdefgh"):
        w, h = KEYS[k]; key(f"key_{k}", w, h, PPU or 5, False, 50 + ord(k)); key(f"glow_{k}", w, h, PPU or 5, True, 50)
if "screw" in WHAT:
    for i in range(3): screw(f"screw{i}", 71 + i, PPU or 8)
