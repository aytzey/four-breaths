"""Used by tools/finish.py. What the 3D machine blurs is painted onto the model again.
thin (faces=<number>): fewer triangles without torn seams.
soft (soft=<metres>): the light and the snow on a crown follow its clumps, not its triangles.
leaves (leaf=<metres>): crowns come out as smooth green; they get their overlapping dabs of paint back, each a leaf in one tone, lighter at its tip.
ends (ends=<part of the height>): a scarf gets its two ends down the back, to that height above the ground.
rings (rings=<from>:<to>): the bands around the hem of a coat go all the way round.
cap, straw (cap=square, disc, back, with :orange, :turquoise or :grey behind the last two): a hat for a head that was painted bare. Its corners keep the mark _CAP, for bind.py.
hair (hair=<part of the height>): no skin at the back of the head.
blue (blue=<times as bright>): the blue of a coat, lighter or darker.
face (face=<part of the height, from the top>): the order of a person is an exact view from the front, so the face can be taken from there, sharper than drape.py lays it."""
import collections, itertools
import numpy as np
from mathutils import bvhtree, kdtree, Vector

def places(mesh, T, co=None, only=None):
    """Where on the model every point of its picture lies, which way it looks, and whether it lies on it at all. co: other values of the corners instead of their places; only: which corners count."""
    at = np.zeros((T, T, 3), np.float32); up = np.zeros((T, T, 3), np.float32); has = np.zeros((T, T), bool)
    uv = np.array([d.uv[:] for d in mesh.uv_layers.active.data]) * T - .5; mesh.calc_loop_triangles()
    for t in mesh.loop_triangles:
        if only is not None and not all(only[i] for i in t.vertices): continue
        a, b, d = uv[list(t.loops)]; x0, y0 = np.maximum(np.floor(np.minimum(np.minimum(a, b), d)).astype(int) - 1, 0); x1, y1 = np.minimum(np.ceil(np.maximum(np.maximum(a, b), d)).astype(int) + 2, T)
        y, x = np.mgrid[y0:y1, x0:x1]; area = (b[0] - a[0]) * (d[1] - a[1]) - (b[1] - a[1]) * (d[0] - a[0])
        if abs(area) < 1e-6 or not x.size: continue
        v = ((x - a[0]) * (d[1] - a[1]) - (y - a[1]) * (d[0] - a[0])) / area; w = ((b[0] - a[0]) * (y - a[1]) - (b[1] - a[1]) * (x - a[0])) / area
        edge = 1.5 / max(np.sqrt(abs(area)), 1); inside = (v > -edge) & (w > -edge) & (v + w < 1 + edge); P = np.array([(mesh.vertices[i].co[:] if co is None else co[i]) for i in t.vertices])
        at[y0:y1, x0:x1][inside] = (P[0] + v[..., None] * (P[1] - P[0]) + w[..., None] * (P[2] - P[0]))[inside]; up[y0:y1, x0:x1][inside] = t.normal[:]; has[y0:y1, x0:x1] |= inside
    return at, up, has

def unwrap(mesh):
    """Every triangle seen from one of six sides, and rather from that of its neighbours: smart_project cuts bodies of so few triangles into single ones, whose colours run into each other in the distance."""
    d = np.array([p.normal for p in mesh.polygons]); like = np.c_[d, -d]; edges = {}; near = [[] for _ in d]; uv = mesh.uv_layers.active.data
    for p in mesh.polygons:
        for e in p.edge_keys: near[p.index] += edges.get(e, []); [near[q].append(p.index) for q in edges.get(e, [])]; edges.setdefault(e, []).append(p.index)
    side = like.argmax(1)
    for _ in range(8):
        for f in range(len(d)): vote = like[f] + .6 * np.bincount(side[near[f]], minlength=6) if near[f] else like[f]; side[f] = np.where(like[f] > .12, vote, -9).argmax()
    # A piece that would lie on itself is cut: from the shoulder one comes to the outside of the hand and to the hip behind it, and both would share their colours.
    co = np.array([v.co[:] for v in mesh.vertices]); size = np.abs(co).max() * 3; grid = np.abs(co).max() / 400; flat = [co[list(p.vertices)][:, ((1, 2), (0, 2), (0, 1))[side[p.index] % 3]] for p in mesh.polygons]
    def cells(q):
        x0, y0 = np.floor(q.min(0) / grid).astype(int); x1, y1 = np.ceil(q.max(0) / grid).astype(int) + 1; x, y = np.meshgrid(np.arange(x0, x1), np.arange(y0, y1)); a, b, c = q / grid; area = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])
        if abs(area) < 1e-9: return set()
        v = ((x - a[0]) * (c[1] - a[1]) - (y - a[1]) * (c[0] - a[0])) / area; w = ((b[0] - a[0]) * (y - a[1]) - (b[1] - a[1]) * (x - a[0])) / area; k = (v > 0) & (w > 0) & (v + w < 1); return set(zip(x[k].tolist(), y[k].tolist()))
    mine = [cells(q) for q in flat]; piece = np.full(len(d), -1); n = 0
    for first in range(len(d)):
        if piece[first] >= 0: continue
        full = set(mine[first]); piece[first] = n; todo = collections.deque([first])
        while todo:
            for f in near[todo.popleft()]:
                if piece[f] < 0 and side[f] == side[first] and full.isdisjoint(mine[f]): piece[f] = n; full |= mine[f]; todo.append(f)
        n += 1
    for p in mesh.polygons:
        for l, q in zip(p.loop_indices, flat[p.index]): uv[l].uv = q[0] + size * piece[p.index], q[1]

def thin(m, faces, T, stone, hat=""):
    """The same body with so many triangles and one new unwrapped picture. Returns for each point of the new picture its row and column in the old one. (Thinned with its old picture a model tears at the seams, and the 3D machine itself folds triangles when it makes few.)"""
    import bpy, bmesh
    d = m.data; d.calc_loop_triangles(); co = np.array([v.co for v in d.vertices]); tri = np.array([t.vertices for t in d.loop_triangles]); uv = np.array([x.uv for x in d.uv_layers.active.data])[np.array([t.loops for t in d.loop_triangles])]
    old = bvhtree.BVHTree.FromPolygons(co.tolist(), tri.tolist())
    bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT"); bpy.ops.mesh.remove_doubles(threshold=1e-4 * m.dimensions.length); bpy.ops.mesh.customdata_custom_splitnormals_clear(); bpy.ops.object.mode_set(mode="OBJECT")
    v = max(m.dimensions) / 220; q = m.modifiers.new("t", "SOLIDIFY"); q.thickness = 1.8 * v; q.offset = 0; q = m.modifiers.new("r", "REMESH"); q.mode = "VOXEL"; q.voxel_size = v; q = m.modifiers.new("s", "SMOOTH"); q.iterations = 2
    for q in ("t", "r", "s"): bpy.ops.object.modifier_apply(modifier=q)   # one skin without folds; leaves thinner than a cell would fall out of it, and so would stones without a floor
    # So stones have an inner wall, which would cut through the outer one: what hardly any ray from the sky reaches goes, as does what is hidden in a crown.
    b = bmesh.new(); b.from_mesh(m.data); tree = bvhtree.BVHTree.FromBMesh(b); k = np.arange(40) + .5; h = 1 - (.95 if stone else 1.4) * k / 40; way = [Vector(x) for x in np.c_[np.sqrt(1 - h * h) * np.cos(k * 2.4), np.sqrt(1 - h * h) * np.sin(k * 2.4), h][np.random.default_rng(1).permutation(40)]]
    need = 3 if stone else 1
    def open_(f): free = (1 for w in way if w.dot(f.normal) > .1 and tree.ray_cast(f.calc_center_median() + f.normal * v, w)[0] is None); return sum(itertools.islice(free, need)) == need
    seen = {x for f in b.faces if open_(f) for x in f.verts}; bmesh.ops.delete(b, geom=[x for x in b.verts if x not in seen], context="VERTS"); b.to_mesh(m.data); b.free()
    q = m.modifiers.new("d", "DECIMATE"); q.ratio = faces / sum(len(p.vertices) - 2 for p in d.polygons); bpy.ops.object.modifier_apply(modifier="d")
    d = m.data; new = bpy.data.meshes.new(m.name); d.calc_loop_triangles(); V = np.array([v.co[:] for v in d.vertices]); F = np.array([t.vertices[:] for t in d.loop_triangles]); A = np.zeros_like(V)
    if hat: P, G, q = cap(hat, V); F = np.r_[F, G + len(V)]; V = np.r_[V, P]; A = np.r_[A, q]
    new.from_pydata(V.tolist(), [], F.tolist()); new.attributes.new("_CAP", "FLOAT_VECTOR", "POINT").data.foreach_set("vector", A.astype(np.float32).ravel()) if hat else None; new.validate(); new.materials.append(bpy.data.materials[0]); new.polygons.foreach_set("use_smooth", [True] * len(new.polygons)); new.uv_layers.new(); m.data = new   # what the old one still carried would not go into a glb
    unwrap(new); bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT"); bpy.ops.uv.select_all(action="SELECT"); bpy.ops.uv.pack_islands(margin=3 / T); bpy.ops.object.mode_set(mode="OBJECT")
    at, up, has = places(m.data, T); from_ = np.zeros((T, T, 2), int); ys, xs = np.nonzero(has)
    for y, x in zip(ys, xs):
        q, n = Vector(at[y, x]), Vector(up[y, x]); p, _, i, _ = min((h for h in old.find_nearest_range(q, 4 * v) if h[1].dot(n) > .3), key=lambda h: h[3], default=None) or old.find_nearest(q)   # not the lining behind it
        a, b, c = co[tri[i]]; w = np.linalg.lstsq(np.c_[b - a, c - a], np.array(p) - a, rcond=None)[0]; u = uv[i][0] + w @ (uv[i][1:] - uv[i][0]); from_[y, x] = np.clip(u[::-1] * T, 0, T - 1)
    for _ in range(8):   # the colour goes on past the edge of each piece, for the smaller pictures of the distance
        for ax in (0, 1):
            for st in (1, -1): near = np.roll(has, st, ax) & ~has; from_[near] = np.roll(from_, st, ax)[near]; has = has | near
    return from_[..., 0], from_[..., 1]

def ends(mesh, c, low):
    """Two narrow ends of a scarf, painted on the back from the neck down, the jacket seen between and beside them: the 3D machine makes a cape of them. The person looks to -X."""
    at, up, has = places(mesh, len(c)); H = max(v.co.z for v in mesh.vertices); y, z = np.abs(at[..., 1]) / H, at[..., 2] / H; mid = .034 + .05 * np.clip((.8 - z) / .3, 0, 1); off = np.abs(y - mid) / .02
    on = has & (up[..., 0] > .25) & (z > low + .012 * (at[..., 1] > 0)) & (z < .83) & (off < 1); front = has & (up[..., 0] < -.5) & (z > .8) & (z < .84); red = c[front & (c[..., 0] > c[..., 1] * 2)][:, :3]
    if on.any() and len(red): c[on, :3] = np.median(red, 0) * np.where(off[on] > .8, .62, 1 - .1 * off[on])[:, None]   # its edge a shade darker, as if it lay on the cloth

def rings(mesh, c, zone):
    """The bands around the hem of a coat, carried from the front, which the painter drew, round the sides to the back, where they come out torn. zone: from:to, parts of the height."""
    lo, hi = (float(v) for v in zone.split(":")); at, up, has = places(mesh, len(c)); H = max(v.co.z for v in mesh.vertices); y, z, x = np.abs(at[..., 1]) / H, at[..., 2] / H, up[..., 0]; front = has & (x < -.6) & (y > .04) & (y < .13); back = has & (x > .3) & (y < .1); above = (z > hi) & (z < hi + .06)
    if not (front & above).any() or not (back & above).any(): return
    dark = np.clip(np.median(c[back & above][:, :3]) / max(np.median(c[front & above][:, :3]), 1e-4), .6, 1.1); n = max(int((hi - lo) / .004), 2); k = np.clip(((z - lo) / (hi - lo) * n).astype(int), 0, n - 1); zone = (z > lo) & (z < hi)
    row = [np.median(c[m][:, :3], 0) if (m := front & zone & (k == i)).sum() > 5 else None for i in range(n)]; known = [i for i in range(n) if row[i] is not None]; row = np.array([row[min(known, key=lambda j: abs(i - j))] for i in range(n)])
    on = has & zone & (up[..., 2] > -.6); w = np.clip((x[on] + .75) / .3, 0, 1)[:, None]; c[on, :3] = c[on, :3] * (1 - w) + row[k[on]] * (1 + (dark - 1) * np.clip(x[on] + .5, 0, 1))[:, None] * w

def capped(mesh): a = mesh.attributes.get("_CAP"); return np.zeros((len(mesh.vertices), 3)) if a is None else np.array([v.vector[:] for v in a.data])

def neck_of(V, side):
    """The narrowest slice under the head: its part of the height, and its corners. side: the axis from hand to hand."""
    low, H = V[:, 2].min(), np.ptp(V[:, 2]); return min(((h, V[np.abs(V[:, 2] - low - h * H) < .006 * H]) for h in np.arange(.74, .9, .008)), key=lambda s: np.ptp(s[1][:, side]))

def cap(kind, V):
    """A hat for a bare head: the 3D machine makes sticks and boards of hats. square: plaited straw, tilted back, the head goes into it. disc: a huge thin cone of paper on ribs. back: the same disc hanging on the back from a cord around the neck. V: the body, looking to -Y. Returns corners, triangles and for each corner its place on the hat, from -1 to 1, and what it is: 1 worn, 2 on the back, 3 the cord."""
    H = np.ptp(V[:, 2]); low = V[:, 2].min(); top = V[:, 2].max(); head = V[V[:, 2] > top - .07 * H]; mid = (head.min(0) + head.max(0)) / 2; n = 32; k = np.arange(n); a = k * 2 * np.pi / n; d = np.c_[np.cos(a), np.sin(a)]; square, back = kind.startswith("square"), kind.startswith("back")
    if square: d /= (np.abs(d) ** 10).sum(1, keepdims=True) ** .1; size, tilt, rows = .175, .44, [(.01, .074), (.25, .070), (.5, .058), (.75, .042), (.93, .031), (.99, .024), (1, .014), (.99, .005), (.93, 0), (.7, .004), (.4, .012)]
    else: size, tilt, rows = .235, .1, [(.01, .068), (.25, .053), (.5, .038), (.75, .023), (.97, .0098), (1, .005), (.97, .001), (.7, .018), (.4, .036)]
    ring = lambda m, rows: np.concatenate([np.c_[np.r_[k, k], np.r_[k, (k + 1) % n] + n, np.r_[(k + 1) % n + n, (k + 1) % n]] + n * r for r in range(rows - 1)])
    q = np.concatenate([d * r for r, _ in rows]); z = np.repeat([h for _, h in rows], n); F = np.r_[ring(n, len(rows)), np.c_[np.zeros(n - 2, int), k[1:-1], k[2:]]]
    if not back:
        z = z - rows[0][1] + .014; r = (V[:, :2] - mid[:2]) / (size * H); far = np.abs(r).max(1) if square else np.hypot(*r.T); roof = top + (np.interp(far, [x for x, _ in rows[:5]], [h for _, h in rows[:5]]) - rows[0][1] + .006 - r[:, 1] * size * tilt) * H; V[far < .95, 2] = np.minimum(V[far < .95, 2], roof[far < .95])   # hair is pressed down
        return np.c_[mid[:2] + q * size * H, top + (z - q[:, 1] * size * tilt) * H], F, np.c_[q, np.ones(len(q))]
    # It hangs loosely, the upper rim at the shoulders, the lower one standing off. A child is all head: its disc is smaller and stays above the ground when it crouches. The neck is the narrowest slice under the head.
    h, s = neck_of(V, 0); small = h < .845; size = .15 if small else .2; neck = (s.min(0) + s.max(0)) / 2; wide = np.ptp(s, 0) / 2; at = h - (.03 if small else .06) - size
    off = lambda v: .3 * size * (1 - v) * H; v = (V[:, 2] - low - at * H) / (size * H); under = np.hypot((V[:, 0] - neck[0]) / (size * H), v) < 1; under &= np.abs(V[:, 0] - neck[0]) < .12 * H; spine = (V[under, 1] - off(v[under])).max() + .006 * H
    P = np.c_[neck[0] - q[:, 0] * size * H, spine + off(q[:, 1]) + z * H, low + (at + q[:, 1] * size) * H]; run = np.c_[neck[:2] + d * wide[:2] * .9, np.full(n, low + (h - (.02 if small else .05)) * H)]   # the front of it lies in the neck: the child's is painted on the skin, the woman's goes under her scarf
    b = np.clip(d[:, 1] * 1.6 - .6, 0, 1); run[:, 1] += (spine + .01 * H - run[:, 1]) * b; run[:, 2] += (low + (at + size * .9) * H - run[:, 2]) * b; out = np.c_[d, np.zeros(n)]; up = np.array([0, 0, 1.]); r = .0045 * H
    run, out = run[2:15], out[2:15]; cord = np.concatenate([run + out * r, run + up * r, run - out * r, run - up * r, run + out * r]); e = (np.arange(4)[:, None] * 13 + np.arange(12)).ravel()   # only from the sides of the neck to the disc
    return np.r_[P, cord], np.r_[F, np.r_[np.c_[e, e + 1, e + 14], np.c_[e, e + 14, e + 13]] + len(P)], np.r_[np.c_[q, np.full(len(q), 2.)], np.tile([0, 0, 3.], (len(cord), 1))]

def straw(mesh, c, kind):
    """The colours of that hat: plaited straw, or paper on ribs with a painted ring (disc:orange, disc:turquoise, disc:grey is an old one)."""
    A = capped(mesh); at, up, has = places(mesh, len(c), A, A[:, 2] > .5); x, y = at[has][:, 0], at[has][:, 1]; u = up[has][:, 0 if kind.startswith("back") else 2]
    if kind.startswith("square"):
        q = np.c_[x, y] * 6.5; cell = np.floor(q); f = q - cell; odd = cell.sum(1) % 2 > 0; rib = np.where(odd, f[:, 0], f[:, 1]) * 3 % 1; side = np.where(np.abs(x) > np.abs(y), y, x) * 11 + u * 1.2
        rgb = np.array([.78, .64, .42]) * np.where(np.abs(u) < .6, .9 - .14 * (side % 1 < .22), .98 + .05 * odd - .13 * (rib < .2) - .1 * (np.minimum(f, 1 - f).min(1) < .06))[:, None]
    else:
        r = np.hypot(x, y); w = np.arctan2(y, x) / np.pi * 14 % 1; ink = {"orange": (.86, .47, .19), "turquoise": (.33, .60, .60)}.get(kind[5:]); rgb = np.tile(np.array([.74, .69, .60] if kind.endswith("grey") else [.90, .82, .66]), (len(r), 1))
        if ink: on = (r > .62) & (r < .82); rgb[on] = ink
        rgb *= (1 - .2 * (np.minimum(w, 1 - w) * r < .035) - .16 * (r > .96) - .1 * (np.abs(r - .4) < .012))[:, None]
    if kind.startswith("back"):
        B = np.array([v.co[:] for v in mesh.vertices])[A[:, 2] < .5]; h, s = neck_of(B, 1); H = np.ptp(B[:, 2]); s = B[np.abs(B[:, 2] - B[:, 2].min() - h * H) < .022 * H]; mid = (np.percentile(s, 5, 0) + np.percentile(s, 95, 0)) / 2; p, _, skin = places(mesh, len(c), None, A[:, 2] < .5); d = p[..., :2] - mid[:2]; r = np.hypot(d[..., 0], d[..., 1])
        if h < .845: c[skin & (r < .062 * H) & (np.abs(p[..., 2] - B[:, 2].min() - (h - .022 + .014 * d[..., 0] / np.maximum(r, .01 * H)) * H) < .0042 * H), :3] = .36, .25, .17
    c[has, :3] = np.where(at[has][:, 2:] > 2.5, [.36, .25, .17], rgb * np.where(u < -.3, .68, 1.)[:, None]); return has

def hair(mesh, c, part):
    """The back of a head that was painted from the front gets holes with skin in them: what lies above part of the height and looks back or up from behind the ears is hair all over."""
    at, up, has = places(mesh, len(c), None, capped(mesh)[:, 2] < .5); H = at[has][:, 2].max(); head = has & (at[..., 2] > part * H); mid = np.median(at[head][:, 0]); on = head & (at[..., 0] > mid - .01 * H) & (up[..., 0] > -.3); light = c[..., :3] @ [.3, .59, .11]
    if on.sum() < 50: return
    dark = np.median(light[on]); base = np.median(c[on & (light < dark * 1.05)][:, :3], 0); skin = on & ((light > dark * 1.22) | (c[..., 0] - c[..., 2] > (base[0] - base[2]) * 1.6)); near = skin.copy()
    for _ in range(3):
        for ax in (0, 1): near = near | np.roll(near, 1, ax) | np.roll(near, -1, ax)
    near &= on; y, z = at[near][:, 1] / H, at[near][:, 2] / H; curl = np.sin(z * 230 + 2 * np.sin(y * 130)) * np.sin(y * 210 + 2 * np.sin(z * 110)); c[near, :3] = np.clip(base * (1 + .08 * curl)[:, None], 0, 1)

def blue(c, k):
    """A Tide coat goes through the blue once more every winter: k times as bright, and the darker the fuller, or night blue would be the black of Ember."""
    grey = c[..., :3].mean(-1, keepdims=True); w = np.clip((c[..., 2:3] - c[..., :1]) / np.maximum(c[..., 2:3], .02) * 6 - .6, 0, 1); c[..., :3] += (np.clip((grey + (c[..., :3] - grey) * max(1, k ** -.8)) * k, 0, 1) - c[..., :3]) * w

def kinds(c):
    """What a point of a tree is, by its colour: 1 leaf, 2 blossom or fruit, 3 snow or white bark, 4 other bark."""
    r, g, b = c[..., 0], c[..., 1], c[..., 2]; hi, lo = c[..., :3].max(-1), c[..., :3].min(-1); full = (hi - lo) / np.maximum(hi, 1e-4)
    return np.select([(r > g * 1.6) & (r > .42) & (full > .58), (lo > .5) & (full < .3), (full > .22) & (g > b * 1.08) & (g > r * .86) | (hi < .5) & (g > r) | (full > .55) & (hi > .45) & (g > r * .72)], [2, 3, 1], 4)

def leaves(mesh, c, size, picture, hue, grey, pink):
    """c: picture of the model, rows from below, colour 0 to 1. Every kind of thing gets the tones it has in the painting, from dark to light; the leaves of a crown the light ones on top and the dark ones below, one tone for each dab. hue: degrees the leaves turn towards green; grey, pink: how far leaves and blossoms go there (so that the lands keep their own colours from afar)."""
    at, up, has = places(mesh, len(c)); mine = kinds(c) * has; ys, xs = np.nonzero(mine % 3 == 1); dice = np.random.default_rng(1); k = dice.choice(len(ys), 5000); vote = mine[ys[k], xs[k]] == 1; tree = kdtree.KDTree(len(k))
    for i, q in enumerate(at[ys[k], xs[k]]): tree.insert(Vector(q), i)
    tree.balance(); mine[ys, xs] = [1 if np.mean([vote[i] for _, i, _ in tree.find_n(Vector(q), 50)]) > .4 else 4 for q in at[ys, xs]]   # the 3D machine leaves brown clouds in a crown: what most around it are counts
    plain = np.median(picture[-6:].reshape(-1, 3), 0); P = picture[np.abs(picture - plain).max(-1) > .09]; theirs = kinds(P)
    if (mine[has] == 1).mean() < (theirs == 1).mean() / 2: mine[mine == 4] = 1   # bamboo is green all over; the 3D machine makes it brown
    ink = np.array([.299, .587, .114])
    def tones(k):
        q = P[theirs == k]
        if len(q) < 400: return None
        if k == 1: rich = (q.max(1) - q.min(1)) / q.max(1) - .5 * (q[:, 0] > q[:, 1]) * (np.median(q[:, 0] - q[:, 1]) < 0); q = q[rich >= np.median(rich)]   # the mean of leaf, outline and tan cane would be khaki
        q = q[np.argsort(q @ ink)]; T = np.array([x.mean(0) for x in np.array_split(q[len(q) // 50:-len(q) // 50], 16)]); light = (T @ ink)[:, None]
        if k == 1: a = np.radians(hue); e = np.sin(a) / 3 ** .5; m = (1 - np.cos(a)) / 3; T = T @ (np.eye(3) * np.cos(a) + m + e * np.array([[0, 1, -1], [-1, 0, 1], [1, -1, 0]])); T *= light / (T @ ink)[:, None]; T += (light * [1, 1.03, .9] - T) * grey; T *= np.linspace(.6, 1.45, 16)[:, None] * [.92, 1.07, .95] if pink else 1      # a smooth blossom bush needs leaves that differ, or it is a stone with moss
        if k == 2: T += ((.7 + light) * [.95, .6, .68] - T) * pink
        return np.clip(T, 0, 1)
    def tone(T, t): t = np.clip(t, 0, 1) * 15; i = np.minimum(t.astype(int), 14); return T[i] + (T[i + 1] - T[i]) * (t - i)[:, None]
    for k in (2, 3, 4):
        T, m = tones(k), mine == k
        if T is not None and m.any(): light = c[m][:, :3] @ ink; c[m, :3] = tone(T, np.argsort(np.argsort(light)) / len(light))
    print("LEAVES", [round(float((mine[has] == k).mean()), 2) for k in (1, 2, 3, 4)], "in the picture", [round(float((theirs == k).mean()), 2) for k in (1, 2, 3, 4)]); T = tones(1); ys, xs = np.nonzero(mine == 1); p, n = at[ys, xs], up[ys, xs]
    # Leaves lie so close that the ground between them hardly shows: one for every third of a leaf's square.
    texel = np.sqrt(sum(t.area for t in mesh.loop_triangles) / max(has.sum(), 1)); many = int(len(ys) * texel ** 2 / (size ** 2 * .3)); k = dice.choice(len(ys), min(many, len(ys)), False)
    down = -np.array([0, 0, 1]) + n[k] * n[k][:, 2:]; down += dice.normal(0, .35, down.shape); down -= n[k] * (down * n[k]).sum(1, keepdims=True); down /= np.maximum(np.linalg.norm(down, axis=1, keepdims=True), 1e-4); side = np.cross(n[k], down)
    tree = kdtree.KDTree(len(k))
    for i, q in enumerate(p[k]): tree.insert(Vector(q), i)
    tree.balance(); high = lambda z: np.clip((z + .5) / 1.45, 0, 1); own = .04 + high(n[k][:, 2]) * (.45 if pink else .6) + dice.uniform(0, .5 if pink else .2, len(k)); new = tone(T, .04 + high(n[:, 2]) * .6)
    for j, q in enumerate(p):
        near = [i for _, i, _ in tree.find_n(Vector(q), 20) if n[k[i]] @ n[j] > .2] or [0]; e = (q - p[k[near]]) / size; u, v = (e * down[near]).sum(1), np.abs((e * side[near]).sum(1))
        over = np.flatnonzero((np.abs(u) < .5) & (v < .36 * np.sqrt(np.clip((u + .5) * 3, 0, 1)) * np.sqrt(np.clip((.5 - u) * 1.8, 0, 1))))
        if len(over):
            m = over[np.argmax(p[k[near]][over, 2] - u[over] * .01)]; i = near[m]   # as on a roof the upper ones lie on top; those of the other side of the leaf are near too, but not seen
            new[j] = tone(T, own[i:i + 1] + u[m] * .2)[0]
    # Blossoms and fruit are too small for the 3D machine: as many as the picture shows are laid onto the leaves.
    T, r = tones(2), size * .42; share = (theirs == 2).sum() / max((theirs == 1).sum(), 1) - (mine == 2).sum() / len(p)
    if T is not None and share > .004:
        good = np.flatnonzero(n[:, 2] > -.4); tree = kdtree.KDTree(len(p))
        for i, q in enumerate(p): tree.insert(Vector(q), i)
        tree.balance()
        some = list(dice.choice(good, int(share * len(p) * texel ** 2 / (np.pi * r * r)) + 1))
        if pink:   # blossoms stand in loose groups, more of them above, each with five petals and a golden middle; fruit is round and lies anywhere
            top = np.clip(n[good, 2] + .5, .1, None); heads = dice.choice(good, len(some) // 3 + 1, p=top / top.sum())
            some = [h[1] for i in heads for h in (tree.find(Vector(p[i] + dice.normal(0, 2.2 * r, 3) * (j > 0))) for j in range(dice.integers(1, 7)))]
        for i in some:
            R = r * dice.uniform(.75, 1.25) if pink else r; hit = tree.find_range(Vector(p[i]), R); h = np.array([x[1] for x in hit]); far = np.array([x[2] for x in hit]) / R
            if pink:
                s = np.cross(n[i], [.3, .5, .8]); s /= np.linalg.norm(s); e = p[h] - p[i]; far = far / (.68 + .32 * np.abs(np.cos(2.5 * np.arctan2(e @ np.cross(n[i], s), e @ s) + dice.uniform(0, 6)))); h, far = h[far < 1], far[far < 1]
            new[h] = tone(T, 1 - far * (.6 if pink else .4))
            if pink: new[h[far < .24]] = [.86, .66, .34]
    c[ys, xs, :3] = np.clip(new, 0, 1)

def face(mesh, c, part, picture, hat=0):
    """hat: part of the height at the top that is left alone and not looked at (a wide brim is seen a little differently there). picture: rows from below. The model looks to -X, so -Y is to the right in its picture."""
    at, up, has = places(mesh, len(c), None, capped(mesh)[:, 2] < .5); H, W = 320, 240; high = at[has][:, 2].max(); k = 300 / high; ink = np.array([.299, .587, .114])
    plain = np.median(picture[-6:].reshape(-1, 3), 0); there = np.abs(picture - plain).max(-1) > .07; ys, xs = np.nonzero(there); y0, y1, mid = ys.min(), ys.max(), (xs.min() + xs.max()) / 2; f = (y1 - y0) / 300
    def sample(img, y, x):   # between four points
        y, x = np.clip(y, 0, img.shape[0] - 1.01), np.clip(x, 0, img.shape[1] - 1.01); i, j = y.astype(int), x.astype(int); a, b = (y - i)[..., None], (x - j)[..., None]
        return (img[i, j] * (1 - a) + img[i + 1, j] * a) * (1 - b) + (img[i, j + 1] * (1 - a) + img[i + 1, j + 1] * a) * b
    # The model seen from the front, 300 points high: of all its points on one line of sight the nearest.
    y, x, d, rgb = at[has][:, 2] * k + 10, -at[has][:, 1] * k + W / 2, at[has][:, 0], c[has][:, :3]; i, j = np.clip(np.round(y).astype(int), 0, H - 1), np.clip(np.round(x).astype(int), 0, W - 1)
    near = np.full((H, W), 9.); np.minimum.at(near, (i, j), d); front = np.tile(plain, (H, W, 1)); last = np.argsort(-d); front[i[last], j[last]] = rgb[last]
    # Shift and size at which both heads agree best.
    r0, r1 = int(310 - 300 * part), int(310 - 300 * hat) if hat else H; gy, gx = np.mgrid[r0:r1, 0:W]; m = front[r0:r1] @ ink; m = m - m.mean(); best = (-1, 0, 0, 1)
    blur = f / 2; soft = picture.copy()
    for ax in (0, 1): soft = sum(np.roll(soft, round(s * blur), ax) for s in (-1, 0, 1)) / 3
    def look(img, dy, dx, z): return sample(img, y0 + (310 + (gy - 310) * z + dy - 10) * f, mid + ((gx - W / 2) * z + dx) * f)
    def trial(dy, dx, z): p = look(soft, dy, dx, z) @ ink; p = p - p.mean(); return (p * m).sum() / np.sqrt((p * p).sum() * (m * m).sum()), dy, dx, z
    for step in (3, 1): _, cy, cx, cz = best; best = max(best, *(trial(cy + a * step, cx + b * step, cz + e * .02 * step) for a in range(-3, 4) for b in range(-3, 4) for e in range(-2, 3)))
    fit, dy, dx, z = best; g = np.array([310 + (y - 310) * z + dy - 10, (x - W / 2) * z + dx]); py, px = y0 + g[0] * f, mid + g[1] * f
    body = there.astype(float)
    for ax in (0, 1): body = np.minimum.reduce([np.roll(body, round(s * 2 * f), ax) for s in (-1, 0, 1)])   # its rim would bring the grey of the paper
    T = sample(picture, py, px)
    ease = lambda v, a, b: (lambda t: t * t * (3 - 2 * t))(np.clip((v - a) / (b - a), 0, 1))
    w = ease(-up[has][:, 0], .2, .55) * (d < near[i, j] + .035) * sample(body[..., None], py, px)[:, 0] * ease(y, r0, r0 + 14) * (y < r1) * (fit > .66)
    new = c[has]; new[:, :3] = np.clip(rgb, 0, 1) * (1 - w[:, None]) + T * w[:, None]; c[has] = new
    print("FACE agrees", round(float(fit), 2), "shift", dy, dx, "size", round(z, 2))
def soft(m, reach):
    """Every corner of a crown looks where all faces within reach metres look that look about the same way: light and snow follow the whole clump, not its triangles. The two sides of a thin shelf of leaves stay apart."""
    d = m.data; n = len(d.vertices); at = np.empty(n * 3, np.float32); d.vertices.foreach_get("co", at); at = at.reshape(-1, 3); own = np.empty(n * 3, np.float32); d.vertices.foreach_get("normal", own); own = own.reshape(-1, 3)
    f = len(d.polygons); mid, way, big = np.empty(f * 3, np.float32), np.empty(f * 3, np.float32), np.empty(f, np.float32); d.polygons.foreach_get("center", mid); d.polygons.foreach_get("normal", way); d.polygons.foreach_get("area", big); mid, way = mid.reshape(-1, 3), way.reshape(-1, 3)
    near = np.exp(-2 * ((at[:, None] - mid[None]) ** 2).sum(-1) / reach ** 2) * big
    for _ in range(4): own = (near * np.clip(own @ way.T + .25, 0, None)) @ way + 1e-6 * own; own /= np.maximum(np.linalg.norm(own, axis=1, keepdims=True), 1e-9)
    assert np.isfinite(own).all()
    if hasattr(d, "use_auto_smooth"): d.use_auto_smooth, d.auto_smooth_angle = True, np.pi      # Blender before 4.1 forgets them otherwise
    d.normals_split_custom_set_from_vertices(own)
