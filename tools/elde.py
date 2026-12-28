"""blender -b -P tools/elde.py   Makes what the 3D machine cannot. In the hand: art/mesh/elde_olta.glb, a rod is too long and thin for the 3D machine, and elde_ag.glb, a net it makes round: here the painting art/raw/elde_ag.png itself lies on both sides of a flat, folded body. And kor_perde.glb, the Wind Screen, which has one painting for each side.
The grip of what is in the hand is the origin, ahead is -X; Life/NefesFolk.cpp puts them into the hand."""
import bpy, os
import numpy as np
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
def write(name, V, U, F, c, turned=False):
    """V: corners, U: where each lies in the picture, F: faces, c: the picture, first row at the bottom. turned: every face looks outwards already."""
    out = f"{R}/art/mesh/{name}.glb"; bpy.ops.wm.read_factory_settings(use_empty=True); H, W = c.shape[:2]
    img = bpy.data.images.new("color", W, H); img.pixels.foreach_set(np.dstack([np.clip(c, 0, 1), np.ones((H, W))]).astype(np.float32).ravel()); img.filepath_raw = out + ".jpg"; img.file_format = "JPEG"; img.save()
    me = bpy.data.meshes.new(name); me.from_pydata([tuple(map(float, v)) for v in V], [], F); uv = me.uv_layers.new(name="UVMap")
    for l in me.loops: uv.data[l.index].uv = U[l.vertex_index]
    me.shade_smooth(); mat = bpy.data.materials.new("m"); mat.use_nodes = True; t = mat.node_tree; b = t.nodes["Principled BSDF"]; b.inputs["Roughness"].default_value = .9; i = t.nodes.new("ShaderNodeTexImage"); i.image = bpy.data.images.load(out + ".jpg"); t.links.new(i.outputs[0], b.inputs["Base Color"])
    me.materials.append(mat); m = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(m); m.select_set(True); bpy.context.view_layer.objects.active = m
    if not turned: bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT"); bpy.ops.mesh.normals_make_consistent(inside=False); bpy.ops.object.mode_set(mode="OBJECT")
    bpy.ops.export_scene.gltf(filepath=out, export_format="GLB", export_image_format="AUTO", export_animations=False); os.remove(out + ".jpg")
    print("DONE", name, "metres", np.ptp(np.array(V), 0).round(2).tolist(), "faces", sum(len(p.vertices) - 2 for p in me.polygons), os.path.getsize(out) >> 10, "KB")
def tube(rings, sides, uv):
    """rings: (middle, radius) along X. uv: from x, y, z and the part of the way round."""
    n = sides + 1; V = [(x, r * np.cos(a), r * np.sin(a)) for x, r in rings for a in np.linspace(0, 2 * np.pi, n)]
    return V, [uv(*v, k % n / sides) for k, v in enumerate(V)], [(i * n + k, i * n + k + 1, i * n + n + k + 1, i * n + n + k) for i in range(len(rings) - 1) for k in range(sides)]

# The rod: bamboo, from knot to knot thinner, the grip wound with red cloth, the line wound up before it.
A, B, W, H = .3, -1.6, 32, 512      # metres of the butt and of the tip; the picture runs once round and once along
knots = [.02, -.34, -.66, -.95, -1.2, -1.42]; thick = lambda x: np.interp(-x, [-.3, .2, 1.6], [.017, .016, .007])
rings = [(A, .0004), (A, thick(A)), (.19, .02), (.18, .023), (-.2, .023), (-.21, .02), (B, thick(B)), (B, .0004)]
for x in knots[1:]: rings += [(x + .012, thick(x)), (x, thick(x) * 1.35), (x - .012, thick(x))]
rings = rings[:1] + sorted(rings[1:7] + rings[8:], key=lambda r: -r[0]) + rings[7:8]
dice = np.random.default_rng(4); x = (np.arange(H) + .5) / H * (A - B) + B; c = np.ones((H, W, 3)) * [.60, .45, .24]
c *= (1 + .10 * dice.standard_normal((1, W, 1)).cumsum(1) / 4 + .05 * np.interp(np.arange(H), np.arange(0, H, 16), dice.standard_normal(H // 16))[:, None, None])
c *= (1 - .45 * np.exp(-(np.min([np.abs(x - k) for k in knots], 0) / .012) ** 2))[:, None, None]; c *= np.interp(x, [B, B + .5], [.62, 1])[:, None, None]      # dark at the knots and towards the tip
grip = (x < .185) & (x > -.205); wind = np.arange(W)[None, :] / W + x[:, None] / .034; c[grip] = (np.array([.36, .075, .06]) * (.72 + np.abs((wind % 1) - .5)[..., None]))[grip]
line = (x < -.23) & (x > -.31); c[line] = np.array([.72, .68, .58]) * (.7 + .3 * (np.arange(H)[line, None, None] % 3 > 0))
write("elde_olta", *tube(rings, 6, lambda x, y, z, k: (k, (x - B) / (A - B))), c)

# The net: two folded sheets under a bar, stones along the edge.
WIDE, TALL, THICK, FOLDS, STONES, BAR = .30, .45, .045, 5, 7, .055      # metres, half its thickness, the folds and stones of the picture, how far below its top the middle of the bar lies
pic = bpy.data.images.load(f"{R}/art/raw/elde_ag.png"); W, H = pic.size; c = np.empty(W * H * 4, np.float32); pic.pixels.foreach_get(c); c = c.reshape(H, W, 4)[..., :3]
there = np.abs(c - np.median(c[:20], (0, 1))).max(2) > .12; rows = np.where(there.mean(1) > .05)[0]; cols = np.where(there.mean(0) > .05)[0]; lo, hi, left, right = rows[0], rows[-1], cols[0], cols[-1]; high, wide = hi - lo, right - left
z = lambda row: ((row - lo) / high - 1 + BAR) * TALL; x = lambda col: ((col - left) / wide - .5) * WIDE; at = lambda col, row: ((col - left) / wide, (row - lo) / high)
V, U, F = [], [], []
def add(v, u, f): F.extend(tuple(k + len(V) for k in q) for q in f); V.extend(v); U.extend(u)
N = FOLDS * 2; heights = [hi - BAR * high, hi - .16 * high, hi - .5 * high, lo + .09 * high]
for side in (-1, 1):
    v, u = [], []
    for k, row in enumerate(heights):
        edge = np.where(there[int(row if k else hi - .13 * high)])[0]; cs = np.linspace(edge[0] + 6, edge[-1] - 6, N + 1)
        for i, col in enumerate(cs): v.append((x(col), side * THICK * (.35 + .22 * k) * max(0, 1 - (2 * i / N - 1) ** 2) ** .25 * (1 + .28 * (-1) ** (i + 1) * (k > 0)), z(row))); u.append(at(col, row))
    add(v, u, [(k * (N + 1) + i, k * (N + 1) + i + 1, (k + 1) * (N + 1) + i + 1, (k + 1) * (N + 1) + i) for k in range(3) for i in range(N)])
r = BAR * TALL * .8; add(*tube([(-WIDE / 2, .002), (-WIDE / 2 + .004, r), (WIDE / 2 - .004, r), (WIDE / 2, .002)], 6, lambda x, y, z, k: (.05 + .9 * (x / WIDE + .5), 1 - BAR + z / TALL * .8)))
for i in range(STONES):
    q = wide / STONES / 2; col = left + q * (2 * i + 1); row = lo + q * 1.05; dirs = [(np.cos(a), 0, np.sin(a)) for a in np.arange(6) * np.pi / 3 + .52] + [(0, 1, 0), (0, -1, 0)]      # six corners round, one in front, one behind
    add([(x(col + X * q), Y * THICK * 1.15, z(row + Z * q)) for X, Y, Z in dirs], [at(col + X * q * .7, row + Z * q * .7) for X, Y, Z in dirs], [(e, (e + 1) % 6, s) for e in range(6) for s in (6, 7)])
k = max(1, high // 320); write("elde_ag", V, U, F, c[lo:hi:k, left:right:k])

# The Wind Screen (kor_perde): three leaves of felt, the outer two folded forward round those who sleep behind it, all leaning a little over them. The painting of the inner side lies on what looks to the front, that of the outer side on what looks to the back.
def load(name): p = bpy.data.images.load(f"{R}/art/raw/{name}.png"); a = np.empty(p.size[0] * p.size[1] * 4, np.float32); p.pixels.foreach_get(a); return a.reshape(p.size[1], p.size[0], 4)[..., :3]
two = np.concatenate([load("kor_perde_arka"), load("kor_perde")]); H, W = len(two) // 2, two.shape[1]; GROUND, M, LEAN = 740, 2.75 / 660, .055      # the row of the ground, metres of a pixel, metres forward for each metre up
POSTS = [(-.6, 2.45), (.5, 1.06), (.5, -1.06), (-.6, -2.45)]; COLS = {-1: [187, 611, 1120, 1577], 1: [182, 612, 1128, 1583]}      # where they stand (x, y) and where they are in the two paintings (-1: inner, 1: outer side)
V, U, F = [], [], []
def face(p, uv, out, side):
    """A sheet of points in rows, uv: column and row of the painting of that side; out: roughly where it looks."""
    p, uv = np.array(p, float), np.array(uv, float); n, k = p.shape[:2]; p[..., 0] -= LEAN * p[..., 2]; b = len(V); V.extend(p.reshape(-1, 3)); U.extend((c / W, (1 - r / H + (side < 0)) / 2) for c, r in uv.reshape(-1, 2))
    turn = np.cross(p[0, -1] - p[0, 0], p[-1, 0] - p[0, 0]) @ out > 0
    for i in range(n - 1):
        for j in range(k - 1): q = (b + i * k + j, b + i * k + j + 1, b + i * k + k + j + 1, b + i * k + k + j); F.append(q if turn else q[::-1])
def beam(a, b, up, high, deep, strip, ends=True):
    """A squared timber from a to b, high along up; strip(side) -> middle of its painted strip at a and at b, half its width as a vector."""
    a, b, up = (np.array(v, float) for v in (a, b, up)); l = (b - a) / np.linalg.norm(b - a); w = np.cross(l, up); w /= np.linalg.norm(w); h = np.cross(w, l); w *= -np.sign(w[0] or 1) * deep / 2; h *= high / 2
    for o, e in ((w, h), (-w, h), (h, w), (-h, w)):
        s = -1 if o[0] <= 0 else 1; m0, m1, half = (np.array(v, float) for v in strip(s)); face([[a + o + e, b + o + e], [a + o - e, b + o - e]], [[m0 - half, m1 - half], [m0 + half, m1 + half]], o, s)
    for c, o, m in ((a, -l, 0), (b, l, 1)):
        if ends: s = -1 if o[0] <= 0 else 1; k = strip(s); half = np.array(k[2], float); mid = np.array(k[m], float) * .97 + np.array(k[1 - m], float) * .03; side = np.array([half[1], -half[0]]); face([[c + w + h, c - w + h], [c + w - h, c - w - h]], [[mid - half - side, mid - half + side], [mid + half - side, mid + half + side]], o, s)
def on(i, s, side):
    """The point of leaf i that lies s of the way along it, x and y, and its column in the painting: seen from behind left is right."""
    a, b = np.array(POSTS[i]), np.array(POSTS[i + 1]); c = COLS[side]; return a + (b - a) * s, (c[i] + (c[i + 1] - c[i]) * s if side < 0 else c[3 - i] + (c[2 - i] - c[3 - i]) * s)
TOPS = [[(0, 142), (1, 200)], [(0, 170), (.5, 100), (1, 170)], [(0, 200), (1, 142)]]; z = lambda row: (GROUND - row) * M
wood = lambda side: ((70, 792), (255, 734), (4, 10)); STAND = .12      # a strip of charred timber in both paintings; how high the feet are
for i, top in enumerate(TOPS):
    (ax, ay), (bx, by) = POSTS[i:i + 2]; out = np.array([-(ay - by), -(bx - ax), 0]) / np.hypot(ax - bx, ay - by); out *= -np.sign(out[0]); edge = lambda s: np.interp(s, *zip(*top))
    for side in (-1, 1):
        ss = np.linspace(.035, .965, 7); P, Q = [], []
        for v in (0, .25, .5, .75, 1, 2):
            rows = [edge(s) + 10 + (622 - edge(s) - 10) * v if v <= 1 else GROUND for s in ss]; P.append([]); Q.append([])
            for s, row in zip(ss, rows): (x, y), col = on(i, s, side); belly = .1 * np.sin(np.pi * s) * np.sin(np.pi * min(v, 1)) ** .7; P[-1].append(np.array([x, y, z(row)]) + out * (belly - side * .02)); Q[-1].append((col, min(row, 712)))      # below it the painting shows the feet
        face(P, Q, -side * out, side)
    for (s0, r0), (s1, r1) in [*zip(top, top[1:]), ((0, 623), (1, 623))]:
        if s1 == .5: s1, r1 = .512, 98      # the two halves of the gable reach into each other
        if s0 == .5: s0, r0 = .488, 98
        a, b = (np.append(on(i, s, -1)[0], z(row)) for s, row in ((s0, r0), (s1, r1))); beam(a, b, (0, 0, 1), .14, .13, lambda side: ((on(i, s0 * .86 + .07, side)[1], r0 + (r1 - r0) * .07 + 4 * (side > 0 and r0 > 600)), (on(i, s1 * .86 + .07, side)[1], r1 - (r1 - r0) * .07 + 4 * (side > 0 and r0 > 600)), (0, 13)), False)
for i, (x, y) in enumerate(POSTS):
    far = i in (0, 3); s = np.sign(y); high = z(84 if far else 126); foot = np.array([[x - .25, y - .06 * s, 0], [x + (.62 if far else .36), y + (.2 * s if far else 0), 0]])
    def strip(side): k = i if side < 0 else 3 - i; c = COLS[side][k]; lean = {0: 9, 3: -11}.get(k, 0); return (c + lean, 736), (c - lean - (3 if far else 0) * np.sign(1.5 - k), 90 if far else 130), (21, 0)
    beam((x, y, STAND * .6), (x, y, high), (0, 1, 0), .19, .19, strip)
    up = np.array([0, 0, STAND / 2]); beam(foot[0] + up, foot[1] + up, (0, 0, 1), STAND, .2, wood); end = foot[1] + [-.06, 0, STAND * .8]; beam(end, (x + .05, y, 1.45), (0, 0, 1), .11, .11, wood)
    if far:      # a stone on the foot and the rope that it holds
        stone = np.array([x + .3, y + .19 * s, STAND + .17]); size = np.array([.22, .22, .2]); turns, lifts = np.linspace(0, 2 * np.pi, 9), np.linspace(-np.pi / 2, np.pi / 2, 5)
        for half, side in ((slice(2, 7), -1), (slice(6, 11), 1)):
            t9 = np.r_[turns, turns[1:3] + 2 * np.pi][half]; left = (s > 0) == (side < 0); cx, cy = (106, 716) if left else (1662, 704)
            D = np.array([[(np.cos(l) * np.cos(a), np.cos(l) * np.sin(a), np.sin(l)) for a in t9] for l in lifts]); face(stone + D * size, np.stack([cx + D[..., 1] * 54 * side, cy - D[..., 2] * 46], -1), (side, 0, 0), side)
        beam(stone + [0, 0, .17], (x + .09, y + .06 * s, z(128)), (0, 1, 0), .06, .06, lambda side: ((106, 650), (151, 165), (6, 0)), False)
k = np.linspace(0, len(two) - 1, 1024).astype(int); write("kor_perde", V, U, F, two[k][:, np.linspace(0, W - 1, 1024).astype(int)], True)
