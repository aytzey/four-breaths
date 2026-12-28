"""blender -b -P tools/blades.py [-- <folder>]
Lays the small plants leaf by leaf into art/mesh: two grasses, fern and two flowers. The 3D machine closes thin leaves to lumps; here a tuft takes 700 to 1200 faces, both sides counted (the paint of plants is one-sided).
Colours are those of art/raw/<name>.png, from the foot of a leaf to its tip."""
import bpy, os, sys
import numpy as np
from math import sin, cos, pi

T, CELL = 128, 16
PLANTS = dict(
    doga_yaylaotu=[((122, 112, 58), (204, 184, 122)), ((136, 118, 62), (222, 206, 156))],
    doga_ot=[((78, 92, 50), (158, 168, 96)), ((92, 102, 56), (200, 188, 114))],
    doga_egrelti=[((40, 50, 28), (80, 102, 50)), ((46, 56, 32), (94, 112, 58)), ((78, 50, 40), (150, 104, 76))],
    doga_cicek=[((72, 88, 46), (142, 158, 88)), ((84, 98, 52), (164, 172, 104)), ((222, 212, 190), (251, 247, 238)), ((214, 140, 20), (250, 196, 50))],
    doga_gelincik=[((62, 76, 40), (132, 146, 74)), ((78, 90, 46), (156, 160, 88)), ((70, 104, 196), (120, 156, 244)), ((214, 140, 20), (250, 196, 50)), ((96, 120, 210), (176, 184, 246))])


class Plant:
    def __init__(s, name): s.name, s.R, s.V, s.N, s.U = name, np.random.default_rng(len(name)), [], [], []

    def tri(s, p, uv, n, back=True):
        if np.cross(p[1] - p[0], p[2] - p[0]) @ n[0] < 0: p, uv, n = p[::-1], uv[::-1], n[::-1]
        for k in ((0, 1, 2), (2, 1, 0))[:1 + back]: s.V += [p[i] - n[i] * (.004 * (k[0] > 0)) for i in k]; s.N += [n[i] for i in k]; s.U += [uv[i] for i in k]

    def leaf(s, at, turn, long, wide, rise, droop, n, cell, fold=.25, saw=False, blunt=.55, only=None):
        """One leaf from at, looking to turn: it leaves the ground at rise, bends down by droop, and is folded along its middle. only: which points of it are enough from afar."""
        out, side = np.array([cos(turn), sin(turn), 0.]), np.array([-sin(turn), cos(turn), 0.]); p, rib, up = np.array(at, float), [], []
        for i in range(n + 1):
            a = rise - droop * (i / n) ** 1.3; rib.append(p); up.append(np.array([0, 0, 1.2]) + np.array([0, 0, cos(a)]) - out * sin(a) * .6); p = p + (out * cos(a) + np.array([0, 0, sin(a)])) * long / n
        if only: rib, up, n = [rib[i] for i in only], [up[i] for i in only], len(only) - 1
        def edge(i, k, more=1.): w = wide * sin(pi * min(1, .14 + .86 * (i / n) ** blunt)) * more; return rib[i] + side * k * w + np.array([0, 0, w * fold])
        uv = lambda t, x: ((cell + .5 + x * .42) * CELL / T, .03 + .94 * t)
        for k in (-1, 1):
            m = [u / np.linalg.norm(u) for u in (np.array(u) + side * k * -.35 for u in up)]
            for i in range(n):
                t, d, a, b = i / n, (i + 1) / n, rib[i], rib[i + 1]
                if saw:   # leaflets: each its own point, looking forward
                    w = wide * sin(pi * (.2 + .75 * t)); q = a * .35 + b * .65 + side * k * w + (b - a) * .9 - np.array([0, 0, w * .25]); low = a + (b - a) * .25 + side * k * w * .4
                    s.tri((a, low, q), (uv(t, 0), uv(t, k * .6), uv(d, k)), (m[i],) * 3); s.tri((a, q, b), (uv(t, 0), uv(d, k), uv(d, 0)), (m[i], m[i], m[i + 1]))
                    continue
                c, e = edge(i, k), edge(i + 1, k)
                s.tri((a, c, e), (uv(t, 0), uv(t, k), uv(d, k)), (m[i], m[i], m[i + 1]))
                if i < n - 1: s.tri((a, e, b), (uv(t, 0), uv(d, k), uv(d, 0)), (m[i], m[i + 1], m[i + 1]))
        return rib[-1]

    def flower(s, at, turn, high, size, petal, heart):
        c = s.leaf(at, turn, high, .016, 1.5, .25, 2, 0, blunt=.3); r = s.R
        for k in range(5): a = turn + k * 2 * pi / 5; s.leaf(c, a, size * r.uniform(.92, 1.08), size * .56, .75 - .4 * cos(a - turn), .5, 2, petal[k % len(petal)], .2, blunt=.8)
        ring = [c + np.array([cos(a) * size * .26, sin(a) * size * .26, size * .2]) for a in np.arange(5) * 2 * pi / 5]; u = np.array([0, 0, 1.]); x = (heart + .5) * CELL / T
        for k in range(5): s.tri((ring[k], ring[(k + 1) % 5], c + u * size * .36), ((x, .3), (x, .3), (x, .95)), (u,) * 3, back=False)

    def save(s, folder, *far):
        """far: the same plant with fewer faces, for the import (engine/Tools/import.py: simpler)."""
        i = s.paint()
        for k, p in enumerate((s, *far)): p.body(s.name + (f"_far{k}" if k else ""), i); print("BLADES", s.name, "faces", len(p.V) // 3, "metres", np.round(np.ptp(np.array(p.V), axis=0), 2))
        bpy.ops.export_scene.gltf(filepath=f"{folder}/{s.name}.glb", export_format="GLB", export_image_format="JPEG", export_animations=False)
        for o in list(bpy.data.objects): bpy.data.objects.remove(o)

    def body(s, name, m):
        V = np.array(s.V); V[:, 2] -= .02; me = bpy.data.meshes.new(name); n = len(V); me.from_pydata(V.tolist(), [], np.arange(n).reshape(-1, 3).tolist())
        me.uv_layers.new().data.foreach_set("uv", np.array(s.U, np.float32).ravel()); me.polygons.foreach_set("use_smooth", [True] * (n // 3)); N = np.array(s.N); me.normals_split_custom_set((N / np.linalg.norm(N, axis=1)[:, None]).tolist())
        me.materials.append(m); bpy.context.scene.collection.objects.link(bpy.data.objects.new(name, me))

    def paint(s):
        a = np.ones((T, T, 4), np.float32); a[..., :3] = .4; y = np.linspace(0, 1, T)[:, None, None]; x = np.abs(np.linspace(-1, 1, CELL))[None, :, None]
        for k, (foot, tip) in enumerate(PLANTS[s.name]):   # the brush runs along the leaf; its middle is a light line
            brush = s.R.normal(0, .035, (1, CELL, 1)) + s.R.normal(0, .02, (T // 8, CELL, 1)).repeat(8, 0); a[:, k * CELL:(k + 1) * CELL, :3] = (np.array(foot) * (1 - y ** .8) + np.array(tip) * y ** .8) / 255 * (1 + brush + .12 * (x < .15) - .06 * (x > .85))
        i = bpy.data.images.new(s.name, T, T); i.pixels.foreach_set(a.clip(0, 1).ravel()); i.pack(); m = bpy.data.materials.new("leaf"); m.use_nodes = True; t = m.node_tree.nodes.new("ShaderNodeTexImage"); t.image = i
        m.node_tree.links.new(t.outputs[0], m.node_tree.nodes["Principled BSDF"].inputs["Base Color"]); return m


def grass(p, r):
    for k in range(26): a = k * 2.4; d = .015 * k ** .7; p.leaf((cos(a) * d, sin(a) * d, 0), a + r.uniform(-.3, .3), r.uniform(.5, .95), r.uniform(.028, .045), 1.45 - .028 * k, r.uniform(.7, 1.7), 4, int(k % 3 == 0))

def fern(p, r, far=False):   # far: the same fronds without the low ones, each a plain blade
    for k in range(9 if far else 13): low = k >= 9; a = k * 2 * pi / (4 if low else 9) + r.uniform(-.15, .15); p.leaf((0, 0, .02), a, r.uniform(.55, .7) if low else r.uniform(.95, 1.25) * (1.06 if far else 1), .13 if low else .17 * (.95 if far else 1), .7 if low else (1.35 if k % 2 else 1.0), 1.1 if low else 1.6, 7, 2 if low and k % 2 else k % 2, saw=not far, only=(0, 4, 7) if far else None)

def flowers(p, r, count, high, size, petal, heart, leaves, long, wide):
    for k in range(leaves): a = k * 2.4; d = .62 * ((k + .5) / leaves) ** .5; p.leaf((cos(a) * d, sin(a) * d, 0), a + r.uniform(-.6, .6), long * r.uniform(.8, 1.2), wide, r.uniform(.8, 1.2), r.uniform(1.2, 1.9), 3, k % 2)
    for k in range(count): a = k * 2.4 + 1; d = .6 * ((k + .3) / count) ** .5; p.flower((cos(a) * d, sin(a) * d, 0), a, high * r.uniform(.8, 1.15), size * r.uniform(.85, 1.1), petal, heart)


folder = sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else os.path.join(os.path.dirname(os.path.abspath(__file__)), "../art/mesh")
bpy.ops.wm.read_factory_settings(use_empty=True)
for name, lay in dict(doga_ot=grass, doga_yaylaotu=grass, doga_egrelti=fern, doga_cicek=lambda p, r: flowers(p, r, 11, .42, .13, [2], 3, 18, .32, .085), doga_gelincik=lambda p, r: flowers(p, r, 8, .4, .2, [2, 4, 2], 3, 18, .36, .11)).items():
    p, far = Plant(name), Plant(name); lay(p, p.R)
    if lay is fern: fern(far, far.R, True)
    p.save(folder, *[far] * (lay is fern))
