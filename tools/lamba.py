"""blender -b -P tools/lamba.py -- [name ...]   Finds the lanterns and lit windows of finished buildings (art/mesh/<name>.glb; without names: all that are new or have changed) and writes their places to data/nokta.json:
"wide": how much of its lot the building fills in eight slices from the ground to the top, first from front to back, then from side to side (for the hand that points at it). "lamps": [x, y, z, radius, 1 lantern or 0 window] in metres, x to the north, y to the east, z up. The game hangs a halo there and lights the ground below.
Plants and stones (doga_*) get their shape only.
"hand": true keeps the lamps as somebody wrote them here; "stands" [x, y, z]: a post with a lantern that the game puts there (Life/NefesGoods.cpp).
They are painted in one pure amber (tools/finish.py), which is all the shader needs to let them glow; here the amber spots are gathered into bodies in space."""
import bpy, sys, os, json, glob, hashlib
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); T = 1024
folk = ("kor_", "akar_", "kaya_", "esin_"); common = {"ocak", "zanaat", "ambar", "pazar", "iskele", "konuk", "cesme", "cember"}
book = f"{R}/data/nokta.json"; spots = json.load(open(book)) if os.path.exists(book) else {}
rest = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
stamp = lambda n: hashlib.md5(open(f"{R}/art/mesh/{n}.glb", "rb").read()).hexdigest()[:8]
names = rest or [n for n in (os.path.basename(f)[:-4] for f in sorted(glob.glob(f"{R}/art/mesh/*.glb"))) if (n.startswith((*folk, "doga_")) or n in common) and spots.get(n, {}).get("of") != stamp(n)]
for n in names:
    bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.gltf(filepath=f"{R}/art/mesh/{n}.glb")
    m = next(o for o in bpy.data.objects if o.type == "MESH"); d = m.data; d.transform(m.matrix_world); d.calc_loop_triangles()
    img = max((i for i in bpy.data.images if i.size[0]), key=lambda i: i.size[0]); img.scale(T, T)
    a = np.empty(T * T * 4, np.float32); img.pixels.foreach_get(a); c = a.reshape(T, T, 4)[..., :3]
    V = np.empty(len(d.vertices) * 3, np.float32); d.vertices.foreach_get("co", V); V = V.reshape(-1, 3)
    if n.startswith("doga_"):      # a plant or a stone has no lot and no lamp: "half" is how far it reaches from its foot, in metres, without the few tips that stand out
        high = V[:, 2].max(); slices = [np.abs(V[(V[:, 2] >= high * k / 8) & (V[:, 2] <= high * (k + 1) / 8), :2]) for k in range(8)]
        reach = np.array([np.percentile(q, 92, axis=0) if len(q) else [0, 0] for q in slices]); half = np.maximum(reach.max(0), .05)
        spots[n] = {"wide": (reach / half).T.round(2).tolist(), "half": half.round(2).tolist(), "high": round(float(high), 2), "of": stamp(n)}; print(n, spots[n]); continue
    F = np.empty(len(d.loop_triangles) * 3, np.int32); L = F.copy(); d.loop_triangles.foreach_get("vertices", F); d.loop_triangles.foreach_get("loops", L); F, L = F.reshape(-1, 3), L.reshape(-1, 3)
    U = np.empty(len(d.loops) * 2, np.float32); d.uv_layers[0].data.foreach_get("uv", U); U = U.reshape(-1, 2) * T - .5
    A = V[F]; N = np.cross(A[:, 1] - A[:, 0], A[:, 2] - A[:, 0]); area = np.linalg.norm(N, axis=1) / 2; N /= np.maximum(area[:, None] * 2, 1e-9)
    # every texel learns where on the model it lies
    at = np.full((T, T, 3), np.nan, np.float32); up = np.zeros((T, T, 3), np.float32); size = np.zeros((T, T), np.float32)
    for f, (q, p) in enumerate(zip(U[L], A)):
        x0, y0 = np.maximum(np.floor(q.min(0)).astype(int), 0); x1, y1 = np.minimum(np.ceil(q.max(0)).astype(int), T - 1)
        det = (q[1, 0] - q[0, 0]) * (q[2, 1] - q[0, 1]) - (q[2, 0] - q[0, 0]) * (q[1, 1] - q[0, 1])
        if abs(det) < 1e-9 or x1 < x0 or y1 < y0: continue
        X, Y = np.meshgrid(np.arange(x0, x1 + 1), np.arange(y0, y1 + 1)); X, Y = X.ravel(), Y.ravel()
        u = ((X - q[0, 0]) * (q[2, 1] - q[0, 1]) - (q[2, 0] - q[0, 0]) * (Y - q[0, 1])) / det; v = ((q[1, 0] - q[0, 0]) * (Y - q[0, 1]) - (X - q[0, 0]) * (q[1, 1] - q[0, 1])) / det
        ok = (u > -.02) & (v > -.02) & (u + v < 1.02); X, Y, u, v = X[ok], Y[ok], u[ok], v[ok]
        at[Y, X] = p[0] + u[:, None] * (p[1] - p[0]) + v[:, None] * (p[2] - p[0]); up[Y, X] = N[f]; size[Y, X] = area[f] / (abs(det) / 2)
    c = np.clip(c, 0, 1) ** 2.2; amber = (np.linalg.norm(c / np.maximum(c[..., :1], 1e-3) - [1, .54, .07], axis=-1) < .08) & (c[..., 0] > .35) & ~np.isnan(at[..., 0])   # the rule of NefesLamp in engine/Shaders: honey wood and ochre walls are close by
    y, x = np.nonzero(amber); P, S = at[y, x], size[y, x]; lamps, told = [], []
    cell = .2; key = np.floor(P / cell).astype(np.int64); grid = {}
    for i, k in enumerate(map(tuple, key)): grid.setdefault(k, []).append(i)
    high = V[:, 2].max(); tree = BVHTree.FromPolygons(V.tolist(), F.tolist())
    while grid:
        todo = [next(iter(grid))]; body = grid.pop(todo[0])
        while todo:
            i, j, k = todo.pop()
            for w in ((i + p, j + q, k + s) for p in (-1, 0, 1) for q in (-1, 0, 1) for s in (-1, 0, 1)):
                if w in grid: body += grid.pop(w); todo.append(w)
        body = np.array(body); p = P[body]; nn = up[y, x][body]; s = S[body]; total = s.sum(); mid = (p * s[:, None]).sum(0) / total; ext = p.max(0) - p.min(0)
        if total < .06 or ext[2] < .1: continue      # light that only lies on a floor is painted, no lamp
        if n == "ocak" and np.hypot(*mid[:2]) < 2: continue      # the fire itself, which the game lights
        flat = np.linalg.norm((nn * s[:, None]).sum(0)) / total; lantern = int(flat < .7 and ext.max() < 1.5 and ext.max() < ext.min() * 2.5 + .12) or int(n == "ocak")      # the hearth has no windows
        # a tip of copper under the open sky may have caught the amber: no lamp hangs up there
        if lantern and mid[2] > high * .6 and tree.ray_cast(Vector((mid[0], mid[1], p[:, 2].max() + .06)), Vector((0, 0, 1)))[0] is None: continue
        big = np.sort(ext)[1:].prod() ** .5 / 2      # a lattice is mostly dark wood, its light comes from the whole window
        lamps.append([round(float(v), 2) for v in (mid[0], -mid[1], mid[2], ((total / 3.14) ** .5 * big) ** .5 if not lantern else ext.max() / 2)] + [lantern])   # Unreal turns y round
        told.append((round(float(total), 2), "lantern" if lantern else "window", "flat %.2f" % flat, np.round(mid, 1).tolist(), np.round(ext, 2).tolist()))
    if n == "ocak" and lamps:      # four lamps at four corners, also where the painter took another yellow
        mean = np.abs([l[:4] for l in lamps]).mean(0).round(2).tolist()
        lamps += [[mean[0] * i, mean[1] * j, *mean[2:], 1] for i in (1, -1) for j in (1, -1) if not any(l[0] * i > 0 and l[1] * j > 0 for l in lamps)]
    lamps = sorted(lamps, key=lambda l: (-l[4], -l[3]))[:14]
    part = np.abs(V[:, :2]) / np.abs(V[:, :2]).max(0); wide = [[round(float(part[(V[:, 2] >= high * k / 8) & (V[:, 2] <= high * (k + 1) / 8), i].max(initial=0)), 2) for k in range(8)] for i in (0, 1)]
    old = spots.get(n, {}); lamps = old["lamps"] if old.get("hand") else lamps      # set by hand, because the picture has none or shows them badly: they stay
    spots[n] = {**old, "lamps": lamps, "wide": wide, "high": round(float(high), 2), "of": stamp(n)}
    print("LAMBA", n, f"{amber.mean() * 100:.1f}% glows, {sum(l[4] for l in lamps)} lanterns, {sum(1 - l[4] for l in lamps)} windows, high {high:.1f}")
    for t in sorted(told, reverse=True)[:40 if rest else 0]: print("  ", *t)
with open(book, "w") as f: f.write("{\n" + ",\n".join(f"  {json.dumps(k)}: {json.dumps(v)}" for k, v in sorted(spots.items())) + "\n}\n")
