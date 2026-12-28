"""blender -b -P tools/mend.py -- <id> ...   Mends finished houses where they contradict docs/MIMARI.md, in place: art/mesh/<id>.glb. Again after tools/finish.py has made one anew, never twice on the same; then tools/lamba.py -- <id>.
Every house is a function below. x: away from the front, z: up, metres. At the end the smoke is set in data/nokta.json."""
import bpy, bmesh, sys, os, json
import numpy as np
from mathutils import Vector, Matrix, kdtree
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); sys.path.insert(0, R + "/tools"); sys.dont_write_bytecode = True
import repaint

def tree(P):
    t = kdtree.KDTree(len(P)); [t.insert(p, i) for i, p in enumerate(P)]; t.balance(); return t

def lit(c):
    """0 to 1: how much of a lamp's amber a colour has (NefesLamp in engine/Shaders), a little wider, for the edges where it is mixed with the lattice."""
    e = np.clip(c[..., :3], 0, 1) ** 2.2; far = np.linalg.norm(e / np.maximum(e[..., :1], 1e-3) - [1, .54, .07], axis=-1); return np.clip((.24 - far) * 12, 0, 1) * np.clip((e[..., 0] - .1) * 6, 0, 1)

def dark(c, where):
    """Unlit panes: smoked paper behind the lattice; also the yellow specks between."""
    w = lit(c) * where; wide = w.copy()
    for _ in range(4): wide = np.maximum.reduce([wide] + [np.roll(wide, s, a) for s in (1, -1) for a in (0, 1)])
    w = np.maximum(w, np.minimum(wide * 1.5, 1) * where * np.clip((c[..., 0] - c[..., 2]) * 6 - .9, 0, 1) * (c[..., 1] > c[..., 0] * .55))[..., None]
    c[..., :3] = c[..., :3] * (1 - w) + (c[..., :3] @ [.3, .59, .11])[..., None] * np.array([.49, .385, .3]) * w

def bright(c, where):
    """The one window that glows does so clearly."""
    w = np.where(where, np.clip(lit(c) * 1.4, 0, 1), 0)[..., None]; c[..., :3] = c[..., :3] * (1 - w) + np.array([1, .76, .29]) * w

def gold(c, where):
    """Horns do not glow at night: their yellow goes to bronze, out of the hue of the lamps."""
    w = np.where(where, np.clip(lit(c) * 2, 0, 1), 0); e = np.clip(c[..., :3], 0, 1) ** 2.2; e[..., 1] -= w * np.clip(e[..., 1] - e[..., 0] * .4, 0, 1); c[..., :3] = e ** (1 / 2.2)

def soot(c, at, x, y, z, wide=.45):
    """Where the smoke comes out between the horns."""
    c[..., :3] *= 1 - .6 * np.clip(1.2 - np.linalg.norm(at - [x, y, z], axis=-1) / wide, 0, 1)[..., None]

def mirror(m, y):
    """The half on the side of +y stands on both sides. The light on the edges comes over from the old corners."""
    d = m.data; old = np.array([d.vertices[l.vertex_index].co[:] for l in d.loops]); side = np.repeat([p.normal[:] for p in d.polygons], [p.loop_total for p in d.polygons], 0); light = [Vector(n.vector) for n in d.corner_normals]; near = tree(old + .03 * side)
    b = bmesh.new(); b.from_mesh(d); bmesh.ops.bisect_plane(b, geom=b.verts[:] + b.edges[:] + b.faces[:], plane_co=(0, y, 0), plane_no=(0, -1, 0), clear_outer=True); bmesh.ops.triangulate(b, faces=b.faces[:])
    two = bmesh.ops.duplicate(b, geom=b.verts[:] + b.edges[:] + b.faces[:])["geom"]; new = [g for g in two if isinstance(g, bmesh.types.BMFace)]
    for v in two:
        if isinstance(v, bmesh.types.BMVert): v.co.y = 2 * y - v.co.y
    bmesh.ops.reverse_faces(b, faces=new); b.faces.index_update(); other = {f.index for f in new}; b.to_mesh(d); d.update(); N = []
    for p in d.polygons:
        s = Vector((1, -1 if p.index in other else 1, 1)); n = p.normal * s
        for l in p.loop_indices: q = d.vertices[d.loops[l].vertex_index].co.copy(); q.y = q.y if p.index not in other else 2 * y - q.y; e = light[near.find(q + .03 * n)[1]] * s; e.y *= abs(q.y - y) > .01; N.append(e.normalized())
    d.normals_split_custom_set(N)

def kor_ev1(m, c):
    mirror(m, 0); at, _, on = repaint.places(m.data, len(c)); shown = on & (at[..., 0] < 0) & (at[..., 2] > 2.8) & (at[..., 2] < 4.6)
    bright(c, shown); dark(c, on & ~shown & (at[..., 2] < 4.6)); gold(c, on & (at[..., 2] > 4.6)); soot(c, at, -1.2, 0, 5.6); return [[-1.2, 0, 5.6, .5]]   # x and y of the middle between the horns

def kor_ev2(m, c):
    d = m.data; T = len(c); V = np.array([v.co[:] for v in d.vertices]); at, up, on = repaint.places(d, T); red = on & (c[..., 0] - c[..., 1] > .2) & (up[..., 2] > .2) & (at[..., 2] > 3.45); side = np.degrees(np.arctan2(up[..., 1], up[..., 0])); mid = np.array([2.27, 1.48])
    turn = lambda P, a: (P[..., :2] @ [np.cos(np.radians(a)), np.sin(np.radians(a))], P[..., :2] @ [-np.sin(np.radians(a)), np.cos(np.radians(a))])   # how far out, how far along the eaves
    # The chimney stood on the hip of the great roof. It is laid down onto it and gets boards of the great roof's side.
    near = np.hypot(at[..., 0] - mid[0], at[..., 1] - mid[1]) < 1.8; k = red & near & (np.abs(side - 38) < 14) & (at[..., 2] < 7); far, tall = turn(at[k], 38)[0], at[k][:, 2]; cut = np.arange(1.4, 3.4, .1); some = [np.abs(far - s) < .06 for s in cut]; hip = np.polyfit(cut[[s.sum() > 5 for s in some]], [np.percentile(tall[s], 30) for s in some if s.sum() > 5], 4)   # a low share: the ridges beside it stand higher
    ground = lambda P: np.polyval(hip, np.clip(turn(P, 38)[0], 1.4, 3.4))
    uv = np.array([l.uv[:] for l in d.uv_layers.active.data]); L = np.array([l.vertex_index for l in d.loops]); q = np.clip((uv * T).astype(int), 0, T - 1); own = np.zeros((len(V), 3)); own[L] = c[q[:, 1], q[:, 0], :3]; grey = own[:, 0] - own[:, 1] < .16
    z = V[:, 2]; r = np.hypot(*(V[:, :2] - mid).T); stone = (z > ground(V) - .12) & (grey & (r < np.interp(z, [3.6, 4.4, 6.5, 8.3], [1.5, 1.35, .85, .62])) | (z > 6.6) & (r < np.interp(z, [6.6, 7.2], [.5, .55])))
    F = np.array([p.vertices[:] for p in d.polygons]); stone = np.isin(np.arange(len(V)), F[stone[F].sum(1) >= 2]) & (z > ground(V) - .12); V[stone, 2] = ground(V[stone]) + .015; e = .02; N = [Vector(n.vector) for n in d.corner_normals]
    for i in np.nonzero(stone[L])[0]: P = V[L[i]] + np.array([[e, 0, 0], [-e, 0, 0], [0, e, 0], [0, -e, 0]]); g = ground(P); N[i] = Vector((g[1] - g[0], g[3] - g[2], 2 * e)).normalized()
    d.vertices.foreach_set("co", V.ravel()); d.update(); d.normals_split_custom_set(N)
    new = on & (repaint.places(d, T, np.repeat(stone[:, None], 3, 1).astype(float))[0][..., 0] > .02); at = repaint.places(d, T)[0]; new |= on & (c[..., 0] - c[..., 1] < .17) & (up[..., 2] > -.2) & (at[..., 2] > 3.3) & (at[..., 2] < 6) & (np.hypot(at[..., 0] - mid[0], at[..., 1] - mid[1]) < 1.5); high = ground(at[new]); u = turn(at[new], 38)[1]
    k = red & ~new & near & (np.abs(side - 38) < 14); steps = [h for h in np.arange(3.6, 7, .3) if (k & (np.abs(at[..., 2] - h) < .25)).sum() > 60]; old = [k & (np.abs(at[..., 2] - h) < .25) for h in steps]; own = [np.median(c[s][:, :3], 0) for s in old]   # the hip lies in the shade of the ridges, more so higher up
    k = red & ~new & (np.abs(side - 105) < 14); o = turn(at[k], 105)[1]; big = tree(np.c_[o, at[k][:, 2], 0 * o]); C = c[k][:, :3]; far = [np.median(C[np.abs(at[k][:, 2] - h) < .25], 0) for h in steps]; tone = np.array(own) / np.array(far)
    c[new, :3] = [C[big.find((a - np.median(u) + np.median(o), h, 0))[1]] for a, h in zip(u, high)] * np.stack([np.interp(high, steps, tone[:, i]) for i in range(3)], 1)
    for _ in range(4):   # and over the edge of its pieces, or the old grey shows as a line
        for s, a in ((1, 0), (-1, 0), (1, 1), (-1, 1)): g = np.roll(new, s, a) & ~new & ~on; c[g] = np.roll(c, s, a)[g]; new |= g
    z = at[..., 2]; shown = on & ((np.linalg.norm(at - [-1.12, .76, 4.9], axis=-1) < 1.1) | (np.linalg.norm(at - [1.08, -2.94, 3.8], axis=-1) < .6)); bright(c, shown); dark(c, on & ~shown & (z > 1.7) & (z < 4.2)); gold(c, on & ~shown & (z > 4.2));   # the two gables
    soot(c, at, -.55, 1.1, 8); print("CHIMNEY", int(stone.sum()), "corners laid down"); return [[-.55, 1.1, 8., .5]]

def kor_fener(m, c):
    at, _, on = repaint.places(m.data, len(c)); gold(c, on & (at[..., 2] > 7.9)); return None

def kor_firin(m, c):
    """The loaves lay on the table outside of the roof, in the snow. They come onto the ledge before the mouth of the oven, turned by a quarter; the table gets three boards over the place."""
    d = m.data; T = len(c); V = np.array([v.co[:] for v in d.vertices]); F = np.array([p.vertices[:] for p in d.polygons]); L = np.array([p.loop_indices[:] for p in d.polygons]); uv = np.array([l.uv[:] for l in d.uv_layers.active.data]); mid = V[F].mean(1); high = V[F][..., 2].max(1)
    lies = ((-2.2, .06), (-3.42, -2.54), (1.55, 1.95)); loaf = box(mid, *lies) & (high > 1.612); x, y = -1.05, -2.98
    at, _, on = repaint.places(d, T); k = on & box(at, *lies) & (at[..., 2] > 1.612); c[k, :3] = c[k][:, :3] * [1.4, 1.25, 1.05]      # in the shade now
    wood = box(V[F].reshape(-1, 3), (-2.75, .4), (-2.66, -2.3), (1.58, 1.61)).reshape(-1, 3).all(1) & ~loaf; P = np.c_[V[F[wood]].reshape(-1, 3)[:, :2], np.ones(3 * wood.sum())]; U = uv[L[wood]].reshape(-1, 2)
    for _ in range(8): fit = np.linalg.lstsq(P, U, rcond=None)[0]; e = np.linalg.norm(P @ fit - U, axis=1); k = e <= max(np.median(e) * 3, .002); P, U = P[k], U[k]      # the free strip of the table beside the loaves, one piece of the picture
    print("BREAD", int(loaf.sum()), "faces, strip", P.min(0)[:2].round(2), P.max(0)[:2].round(2), "fits to", round(float(e.max()) * T, 1), "dots")
    b = bmesh.new(); b.from_mesh(d); b.faces.ensure_lookup_table(); lay = b.loops.layers.uv.active; gone = [b.faces[i] for i in np.flatnonzero(loaf)]; stay = [f for f, q in zip(gone, mid[loaf]) if q[1] > y or abs(q[0] - x) < .66]   # five in front, three behind: the arch is in the way of the others
    two = bmesh.ops.duplicate(b, geom=list({v for f in stay for v in f.verts}) + list({e for f in stay for e in f.edges}) + stay)["geom"]
    for v in two:
        if isinstance(v, bmesh.types.BMVert): v.co = Vector((-.1 - (v.co.y - y), .5 + v.co.x - x, v.co.z - .08))
    bmesh.ops.delete(b, geom=gone, context="FACES"); X, Y, (lo, hi) = (-2.67, .32), np.linspace(-3.62, -2.32, 4), (P[:, 1].min() + .03, P[:, 1].max() - .03)
    def board(Q, U):
        f = b.faces.new([b.verts.new(q) for q in Q]); f.smooth = False
        for l, u in zip(f.loops, U): l[lay].uv = np.array([*u, 1]) @ fit
    for i in range(3):
        s = (-2.55, .2)[::-1 if i % 2 else 1]; board([(X[0], Y[i], 1.615), (X[1], Y[i], 1.615), (X[1], Y[i + 1], 1.615), (X[0], Y[i + 1], 1.615)], [(s[0], lo), (s[1], lo), (s[1], hi), (s[0], hi)])
    ring = [(X[0], Y[0]), (X[1], Y[0]), (X[1], Y[3]), (X[0], Y[3])]
    for i in range(4): p, q = ring[i], ring[(i + 1) % 4]; board([(*p, 1.55), (*q, 1.55), (*q, 1.615), (*p, 1.615)], [(-2.55, lo), (.2 if i % 2 == 0 else -1.3, lo), (.2 if i % 2 == 0 else -1.3, lo + .05), (-2.55, lo + .05)])
    b.normal_update(); b.to_mesh(d); d.update(); return None

def inside(c, at, where, low, high, warm=.15):
    """An opening without leaf or pane: one looks into the shade, a little lighter towards the floor. Only what is wood or light there, never the grey wall around it."""
    w = where & (c[..., 0] - c[..., 2] > warm); deep = np.clip((at[..., 2] - low) / (high - low), 0, 1)[..., None]; c[w, :3] = (np.array([.25, .195, .16]) * (1 - deep) + np.array([.13, .1, .09]) * deep)[w]; return w

def box(at, *lim): return np.all([(at[..., i] > a) & (at[..., i] < b) for i, (a, b) in enumerate(lim)], 0)

def esin_ev2(m, c):
    at, _, on = repaint.places(m.data, len(c)); inside(c, at, on & box(at, (-3, -.3), (-.2, .3), (.24, 1.25)), .25, 1.2)

def esin_konak(m, c):
    hung["esin_konak"] = []
    at, up, on = repaint.places(m.data, len(c)); wide = 6
    for x, y, r, low, high in ((.87, 2.87, 1.26, 2.45, 4.1), (.92, 2.88, 1.06, 4.95, 6.4), (-2.57, -2.92, 1.32, 4.35, 5.95), (-2.57, -2.92, 1.1, 6.85, 8.35)):
        d = at[..., :2] - [x, y]; far = np.hypot(d[..., 0], d[..., 1]); wall = on & (np.abs(up[..., 2]) < .8) & (far < r + .06) & (far > r - .7) & (at[..., 2] > low) & (at[..., 2] < high); turn = np.degrees(np.arctan2(d[..., 1], d[..., 0])) % 360
        # Where the panes are, seen from the axis of the tower: a map of 6 degrees by 10 cm. What is wood without a pane near it is trim.
        a, h = (turn // wide).astype(int) % 60, ((at[..., 2] - low) / .1).astype(int); full = np.zeros((60, 20)); np.add.at(full, (a[wall], h[wall]), 1.); pane = np.zeros((60, 20)); k = wall & (lit(c) > .5); np.add.at(pane, (a[k], h[k]), 1.); pane = pane / np.maximum(full, 1) > .35
        near = pane | np.roll(pane, 1, 0) | np.roll(pane, -1, 0); near |= np.roll(near, 1, 1) | np.roll(near, -1, 1); w = inside(c, at, wall & near[a, h.clip(0, 19)], low, high, .27); rows = pane.sum(1) > 1
        for e in range(60):
            if not rows[e] or rows[e - 1]: continue
            n = next(k for k in range(1, 61) if not rows[(e + k) % 60] or k == 60)
            if n < 3: continue
            mid = np.radians((e + n / 2) * wide); some = w & ((turn - e * wide) % 360 < n * wide); z = at[some][:, 2]; z = z if len(z) else np.array([low]); hang = np.array([x + np.cos(mid) * r, y + np.sin(mid) * r, np.percentile(z, 5) * .4 + np.percentile(z, 95) * .6]); q = np.linalg.norm(at - hang, axis=-1)
            hung["esin_konak"].append((*hang, .3))
            c[w & (q < .45), :3] += (np.array([.26, .15, .06]) * np.clip(1.2 - q / .45, 0, 1)[..., None])[w & (q < .45)]; c[w & (np.hypot(np.radians((turn - np.degrees(mid) + 180) % 360 - 180) * r, at[..., 2] - hang[2]) < .17), :3] = 1, .76, .29   # one lamp hangs in it
    hung["esin_konak"] = hung["esin_konak"][::2]                 # a halo for every other one is enough

def esin_ucurtma(m, c):
    at, up, on = repaint.places(m.data, len(c)); inside(c, at, on & box(at, (0, 3), (.95, 1.6), (1.3, 2.45)) & (up[..., 0] < -.3), 1.4, 2.4); inside(c, at, on & box(at, (0, 3), (1.8, 2.75), (1.9, 2.7)) & (up[..., 0] < -.3), 1.9, 2.7)

def esin_kitaplik(m, c):
    """The door stood alone between the posts of the entrance; the frame stays."""
    b = bmesh.new(); b.from_mesh(m.data); go = [f for f in b.faces if all(-3.6 < v.co.x < -1.9 and -.97 < v.co.y < -.3 and .5 < v.co.z < 1.97 for v in f.verts)]; bmesh.ops.delete(b, geom=go, context="FACES"); b.to_mesh(m.data)

def basin(m, c, foot, step, edge=.42, more=(), old_water=.055, wide=.2, water=.085, rim=.16, deep=-2.2, clear=.9):
    """The square basin of a Tide house becomes round: the same water, around it a ring of white stones that goes down into the ground, `edge` metres away from the foot. foot: the circles it consists of, [(x, y, radius)]; more: circles outside of it that stay too (lamps, stairs).
    What is new takes its paint from places of the old water and of a step: (its height, x and y of its middle, from and to radius)."""
    from mathutils.bvhtree import BVHTree; from mathutils.geometry import barycentric_transform as bary
    d = m.data; uv = d.uv_layers.active.data; faces = [p.vertices[:] for p in d.polygons]; loops = [p.loop_indices[:] for p in d.polygons]; P = np.array([v.co[:] for v in d.vertices]); half = np.abs(P[P[:, 2] < 0, :2]).max(0); old = BVHTree.FromPolygons([tuple(p) for p in P], faces); dice = np.random.default_rng(7)
    away = lambda x, y, F: min(np.hypot(x - a, y - b) - r for a, b, r in F)
    def paint(x, y, z):
        """Where on the picture the old top at x, y is, if it is as high as z."""
        h, n, f, _ = old.ray_cast(Vector((x, y, z + .06)), Vector((0, 0, -1)))
        if h is None or abs(h.z - z) > .035 or n.z < .9: return None
        return np.array(bary(h, *[d.vertices[i].co for i in faces[f][:3]], *[Vector((*uv[i].uv, 0)) for i in loops[f][:3]]))[:2]
    def patch(w, h, z, stone):
        """A piece w by h of the old water, or of the step."""
        for _ in range(3000):
            a = dice.uniform(0, 6.3)
            if stone: q = dice.uniform(step[3] + h / 2, step[4] - h / 2); x, y = step[1] + q * np.cos(a), step[2] + q * np.sin(a); a += np.pi / 2
            else: x, y = dice.uniform(-1, 1, 2) * (half - .4)
            if not stone and away(x, y, foot) < .1: continue
            e, g = np.array([np.cos(a), np.sin(a)]), np.array([-np.sin(a), np.cos(a)]); U = [paint(*(np.array([x, y]) + e * w * i + g * h * j), z) for i, j in ((-.5, -.5), (.5, -.5), (.5, .5), (-.5, .5), (0, 0))]
            if any(u is None for u in U) or np.abs(U[4] - (U[0] + U[2]) / 2).max() > .002 or np.abs(U[4] - (U[1] + U[3]) / 2).max() > .002: continue
            return U[:4]
    waters = [w for w in (patch(.42, .3, old_water, False) for _ in range(40)) if w]; stones = [s for s in (patch(.4, min(.2, (step[4] - step[3]) * .8), step[0], True) for _ in range(48)) if s]; print("PATCH", len(waters), len(stones))
    look = lambda U: np.array([c[int(v * len(c)) % len(c), int(u * len(c)) % len(c), :3] for i in np.linspace(0, 1, 9) for j in np.linspace(0, 1, 9) for u, v in [(U[0] * (1 - i) + U[1] * i) * (1 - j) + (U[3] * (1 - i) + U[2] * i) * j]])
    clean = min(waters, key=lambda U: look(U)[:, 0].max()); stones.sort(key=lambda U: np.ptp(look(U), 1).mean() * 2 - np.percentile(look(U).mean(1), 10)); stones = stones[:8]      # water without the light of a lamp in it, the whitest stones
    turned = lambda U, i: U if i % 2 else [U[j] for j in (1, 0, 3, 2)]                                    # every other piece turned round, so that the seams close
    mid = np.mean([f[:2] for f in foot], 0); a = np.radians(np.arange(720) / 2); ray = np.stack([np.cos(a), np.sin(a)], 1)
    def line(k):
        """The outline k metres outside of the foot, from its middle in 720 directions."""
        lo, hi = np.zeros(720), np.full(720, 12.)
        F = np.array(foot)
        for _ in range(30): q = (lo + hi) / 2; X = mid + ray * q[:, None]; inside = (np.hypot(X[:, None, 0] - F[:, 0], X[:, None, 1] - F[:, 1]) - F[:, 2]).min(1) < k; lo, hi = np.where(inside, q, lo), np.where(inside, hi, q)
        most = half + .1 - (edge - k); return np.clip(mid + ray * lo[:, None], -most, most)               # never over the edge of its plot: there the foot covers the ring
    out, inn, low, wet = line(edge), line(edge - wide), line(edge - .03), line(-.6); s = np.r_[0, np.cumsum(np.linalg.norm(np.roll(out, -1, 0) - out, axis=1))]; N = 2 * int(round(s[-1] / .84)); at = [int(np.searchsorted(s, s[-1] * i / N)) % 720 for i in range(N)]; new = []
    for i in range(N):
        a, b = at[i], at[(i + 1) % N]; z = rim + dice.uniform(-.012, .012); V = lambda q, h: Vector((*q, h)); stone = lambda: stones[dice.integers(len(stones))]; side = lambda U: [U[j] for j in (0, 3, 2, 1)]
        new += [((V(inn[a], z), V(out[a], z), V(out[b], z), V(inn[b], z)), side(stone())), ((V(inn[a], 0), V(inn[a], z), V(inn[b], z), V(inn[b], 0)), side(stone())), ((V(out[b], -.3), V(out[b], z), V(out[a], z), V(out[a], -.3)), side(stone())),
            ((V(low[b], deep), V(low[b], rim - .03), V(low[a], rim - .03), V(low[a], deep)), side(turned(stones[0], i))), ((V(wet[a], water), V(inn[a], water), V(inn[b], water), V(wet[b], water)), side(turned(clean, i)))]
    b = bmesh.new(); b.from_mesh(d); lay = b.loops.layers.uv.active; stay = [*foot, *more]
    def gone(q): k = away(q.x, q.y, stay); return q.z < 0 or (k > 0 and q.z < clear) or (k > .3 and q.z < clear + .5)
    bmesh.ops.delete(b, geom=[f for f in b.faces if gone(f.calc_center_median())], context="FACES")
    for Q, U in new:
        f = b.faces.new([b.verts.new(q) for q in Q]); f.smooth = False
        for l, u in zip(f.loops, U): l[lay].uv = u
    b.normal_update(); b.to_mesh(d); d.update()

def akar_ev1(m, c): basin(m, c, [(.22, -.02, 2.46)], (.325, .22, -.02, 2.08, 2.4), edge=.4)
def akar_ev2(m, c): basin(m, c, [(1.9, 1.93, 1.96), (.65, -1.35, 2.3), (-.6, .35, 2.35)], (.48, -.6, .35, 1, 2), old_water=.14, edge=.38)
def akar_konak(m, c): basin(m, c, [(.2, 0, 3.75), (1, .9, 2.98), (1, -.9, 2.98), (-1.9, 0, 2.05)], (.8, .2, 0, 3.3, 3.6), old_water=.06, edge=.36)
def akar_buzhane(m, c): basin(m, c, [(0, 0, 2.66)], (.395, 0, 0, 2.2, 2.62), old_water=.14, edge=.38)
def akar_ilac(m, c): basin(m, c, [(0, 0, 2.68), (-.3, -.3, 2.6)], (.245, 0, 0, 2.53, 2.67), old_water=.055, edge=.32)
def akar_balikci(m, c):
    for v in m.data.vertices:                                  # the post with the lamp comes into the round
        if np.hypot(v.co.x + 2.5, v.co.y + 2.1) < .45 and v.co.z > .12: v.co += Vector((.55, .5, -.16))
    m.data.update(); hung["akar_balikci"] = [(-1.95, -1.6, .84, .3)]
    basin(m, c, [(0, 0, 2.52), (1.75, 1.2, 1.3), (1.75, -1.2, 1.3)], (.17, 1.4, 0, 1.9, 2.2), old_water=.1, water=.11, rim=.19, edge=.34)
def akar_havuz(m, c): basin(m, c, [(0, 0, 4.52)], (.5, 0, 0, 4.18, 4.42), old_water=.02, edge=.4, deep=-2.35, more=[(-4.4, 0, .6)])
def akar_sera(m, c): basin(m, c, [(0, 0, 3.68)], (.385, 0, 0, 3.2, 3.62), old_water=.075, edge=.36, more=[(x, y, .36) for x in (-3.4, 3.4) for y in (-1.7, 1.7)])

def lintel(m, y, z, front, back, stone):
    """A second stone under the lintel of a gate, from y[0] to y[1] and z[0] to z[1]: whoever comes in bows. Its paint is that of the lintel between the heights stone[0] and stone[1]."""
    from mathutils.bvhtree import BVHTree; from mathutils.geometry import barycentric_transform as bary
    d = m.data; uv = d.uv_layers.active.data; old = BVHTree.FromPolygons([v.co[:] for v in d.vertices], [p.vertices[:] for p in d.polygons]); N = 6
    def paint(u, v):
        h, _, f, _ = old.ray_cast(Vector((-9, y[0] + (y[1] - y[0]) * u, stone[0] + (stone[1] - stone[0]) * v)), Vector((1, 0, 0))); p = d.polygons[f]; return np.array(bary(h, *[d.vertices[i].co for i in p.vertices[:3]], *[Vector((*uv[i].uv, 0)) for i in p.loop_indices[:3]]))[:2]
    b = bmesh.new(); b.from_mesh(d); lay = b.loops.layers.uv.active
    def face(Q, U):
        f = b.faces.new([b.verts.new(q) for q in Q]); f.smooth = False
        for l, u in zip(f.loops, U): l[lay].uv = u
    for i in range(N):                                          # the front, and the side one sees from below
        u, w = i / N, (i + 1) / N; A, B = (y[0] + (y[1] - y[0]) * k for k in (u, w)); U = [paint(k, v) for k, v in ((w, 0), (w, 1), (u, 1), (u, 0))]
        face([(front, B, z[0]), (front, B, z[1]), (front, A, z[1]), (front, A, z[0])], U); face([(back, B, z[0]), (front, B, z[0]), (front, A, z[0]), (back, A, z[0])], U)
    b.normal_update(); b.to_mesh(d); d.update()

def kaya_ev2(m, c): lintel(m, (-.42, .7), (1.36, 2), -3.67, -3.2, (2.06, 2.42))
def kaya_konak(m, c): lintel(m, (-1, 1), (2.2, 2.92), -5.24, -4.8, (3.05, 3.6))

book = f"{R}/data/nokta.json"; hung = {}      # lamps that a function below has hung or moved: [x, y, z, radius]
for n in sys.argv[sys.argv.index("--") + 1:]:
    f = f"{R}/art/mesh/{n}.glb"; bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.gltf(filepath=f); m = next(o for o in bpy.data.objects if o.type == "MESH")
    if m.get("mended"): print("MENDED ALREADY", n); continue
    world = m.matrix_world.copy(); m.parent = None; m.data.transform(world); m.matrix_world = Matrix(); img = max((i for i in bpy.data.images if i.size[0]), key=lambda i: i.size[0]); T = img.size[0]; c = np.empty(T * T * 4, np.float32); img.pixels.foreach_get(c); c = c.reshape(T, T, 4)
    smoke = globals()[n](m, c); m["mended"] = 1
    new = bpy.data.images.new("color", T, T); new.pixels.foreach_set(np.clip(c, 0, 1).ravel()); new.filepath_raw = f + ".jpg"; new.file_format = "JPEG"; bpy.context.scene.render.image_settings.quality = 93; new.save(); new = bpy.data.images.load(f + ".jpg")
    for t in m.data.materials[0].node_tree.nodes:
        if t.type == "TEX_IMAGE": t.image = new
    bpy.ops.export_scene.gltf(filepath=f, export_format="GLB", export_image_format="AUTO", use_selection=False, export_animations=False, export_attributes=True, export_extras=True); os.remove(f + ".jpg")
    if smoke or n in hung:
        spots = json.load(open(book))
        if smoke: spots[n]["smoke"] = [[x, -y, z, w] for x, y, z, w in smoke]   # Unreal turns y round
        if n in hung: spots[n] |= {"hand": True, "lamps": [[round(float(x), 2), round(float(-y), 2), round(float(z), 2), wide, 1] for x, y, z, wide in hung[n]]}
        with open(book, "w") as o: o.write("{\n" + ",\n".join(f"  {json.dumps(k)}: {json.dumps(v)}" for k, v in sorted(spots.items())) + "\n}\n")
    print("MENDED", n, len(m.data.polygons), "faces", os.path.getsize(f) >> 10, "KB")
