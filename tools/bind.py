"""blender -b -P tools/bind.py -- [name ...] [show=1]   Gives the people (art/mesh/insan_*.glb, all that are new or changed, or those named) their skeleton of 21 bones, without handwork:
finds the joints by cutting the body into slices, writes them to data/beden.json, says for each corner which bones carry it (UV 1 and 2 of the model: four times bone + share), and adds three coarser bodies.
The model stands in a plain A, looks to -X once Unreal has read it, with air between arms and body and between the legs; what breaks that is reported as BAD. What moves the bones: engine/Source/Nefes/Life/NefesMoves.cpp.
show=1 writes build/bind/<name>.bin too, for tools/strip.sh."""
import bpy, sys, os, json, glob, hashlib, struct
import numpy as np
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); book = f"{R}/data/beden.json"; told = json.load(open(book)) if os.path.exists(book) else {}
rest = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []; show = "show=1" in rest; names = [r for r in rest if "=" not in r]
stamp = lambda n: hashlib.md5(open(f"{R}/art/mesh/{n}.glb", "rb").read()).hexdigest()[:8]
BONES = "pelvis spine chest neck head armL foreL handL armR foreR handR thighL shinL footL thighR shinR footR coatFL coatFR coatBL coatBR".split(); I = {b: i for i, b in enumerate(BONES)}
LODS = (1650, 500, 150)
step = lambda a, b, x: (lambda t: t * t * (3 - 2 * t))(np.clip((x - a) / (b - a), 0, 1))
def pieces(s):
    """What hangs together in one slice: a number for each filled cell, 0 outside, the largest first."""
    out = np.zeros(s.shape, int); n = 0; w = s.shape[1]; todo = set(np.flatnonzero(s)); flat = out.ravel(); sizes = []
    while todo:
        n += 1; st = [todo.pop()]; c = 0
        while st:
            i = st.pop(); flat[i] = n; c += 1
            for d in (-1, 1, -w, w, -w - 1, -w + 1, w - 1, w + 1):
                if i + d in todo: todo.remove(i + d); st.append(i + d)
        sizes.append(c)
    new = np.zeros(n + 1, int); new[1 + np.argsort(-np.array(sizes, int))] = 1 + np.arange(n); return new[out], n
def slices(Q, F):
    """The filled body: [height][ahead][left] in cells of h; o: where cell 0 is."""
    H = Q[:, 2].max(); h = H / 130; o = Q.min(0) - 2 * h; o[2] = 0; dim = np.ceil((Q.max(0) - o) / h).astype(int) + 3
    A, B, C = (Q[F[:, k]] for k in range(3)); far = np.maximum(np.linalg.norm(B - A, axis=1), np.maximum(np.linalg.norm(C - A, axis=1), np.linalg.norm(C - B, axis=1))); n = np.ceil(far / h * 2).astype(int) + 1; G = np.zeros((dim[2], dim[0], dim[1]), bool)
    for k in np.unique(n):
        u, v = np.meshgrid(np.arange(k + 1) / k, np.arange(k + 1) / k); g = u + v <= 1 + 1e-9; u, v = u[g], v[g]; f = n == k
        c = ((A[f][:, None] + u[None, :, None] * (B - A)[f][:, None] + v[None, :, None] * (C - A)[f][:, None] - o) / h).astype(int).reshape(-1, 3); G[c[:, 2], c[:, 0], c[:, 1]] = True
    out = np.zeros_like(G); out[:, 0] = out[:, -1] = out[:, :, 0] = out[:, :, -1] = True
    while True:   # what the air reaches from the side is outside
        new = out.copy(); new[:, 1:] |= out[:, :-1]; new[:, :-1] |= out[:, 1:]; new[:, :, 1:] |= out[:, :, :-1]; new[:, :, :-1] |= out[:, :, 1:]; new &= ~G
        if (new == out).all(): break
        out = new
    return ~out, h, o, H
def joints(Q, F):
    G, h, o, H = slices(Q, F); bad = []; Lb = []
    for z in range(len(G)): Lb.append(pieces(G[z]))
    at = lambda z, c: np.append((np.argwhere(Lb[z][0] == c).mean(0) + .5) * h + o[:2], (z + .5) * h)
    side = lambda z, c: (np.argwhere(Lb[z][0] == c)[:, 1] + .5) * h + o[1]
    # legs: two pieces from the floor up, until they are one: that is the hem, or the crotch
    low = int(.06 * H / h); legs = {}; two = sorted((c for c in range(1, Lb[low][1] + 1) if (Lb[low][0] == c).sum() > 12), key=lambda c: -(Lb[low][0] == c).sum())[:2]
    if len(two) < 2 or np.sign(at(low, two[0])[1]) == np.sign(at(low, two[1])[1]): bad.append("no air between the legs"); hem = low; legs = {1: [np.array([0, .05 * H, .06 * H])], -1: [np.array([0, -.05 * H, .06 * H])]}
    else:
        now = {1: max(two, key=lambda c: at(low, c)[1]), -1: min(two, key=lambda c: at(low, c)[1])}; legs = {s: [at(low, c)] for s, c in now.items()}; size = {s: (Lb[low][0] == c).sum() for s, c in now.items()}; hem = low
        for z in range(low + 1, int(.6 * H / h)):
            new = {}
            for s, c in now.items(): u = Lb[z][0][Lb[z - 1][0] == c]; u = u[u > 0]; new[s] = np.bincount(u).argmax() if len(u) else 0
            if new[1] == new[-1] or 0 in new.values(): break
            now = new; hem = z
            for s, c in now.items():
                if (Lb[z][0] == c).sum() < 2.2 * size[s]: legs[s].append(at(z, c))
    # arms: a piece on either side that does not reach the middle; the highest slice with both is the armpit
    def sides(z):
        r = {}
        for c in range(1, Lb[z][1] + 1):
            y = side(z, c)
            if len(y) > 5 and np.abs(y).min() > .035 * H and np.abs(y.mean()) > .1 * H: s = int(np.sign(y.mean())); r[s] = c if s not in r or abs(y.mean()) > abs(side(z, r[s]).mean()) else r[s]
        return r
    free = [z for z in range(int(.3 * H / h), int(.86 * H / h)) if len(sides(z)) == 2]; arms = {1: [], -1: []}; gap = {1: {}, -1: {}}
    if len(free) < .12 * H / h: bad.append(f"the arms touch the body: only {len(free) * h * 100:.0f} cm of air between them")
    if len(free) < .03 * H / h: pit = int(.7 * H / h); tip = {s: np.array([0, s * .2 * H, .4 * H]) for s in arms}
    else:
        pit = free[-1]
        for s in arms:
            whole = {}
            for z in range(pit, int(.2 * H / h), -1):
                r = sides(z)
                now = at(z, r[s]) if s in r else None
                # A sleeve may touch the coat for a finger's breadth; a flap of the coat, farther in and not hanging together with the arm above, is none, nor is the tail under the finger tips.
                if s not in r or whole and abs(arms[s][-1][1]) - abs(now[1]) > .035 * H and not (whole[min(whole)] & (Lb[z][0] == r[s])).any():
                    if z < min(whole) - .09 * H / h: break
                    continue
                arms[s].append(now); whole[z] = Lb[z][0] == r[s]
            # A thumb is a piece of its own for some slices: what hangs together with the arm above or below belongs to it.
            for zs, step_ in ((sorted(whole, reverse=True), 1), (sorted(whole), -1)):
                for z in zs:
                    for c in set(Lb[z][0][whole.get(z + step_, whole[z])]) - {0}:
                        if np.abs(side(z, c)).min() > .035 * H: whole[z] = whole[z] | (Lb[z][0] == c)
            for z, all_ in whole.items():
                inner = np.abs((np.argwhere(all_)[:, 1] + .5) * h + o[1]).min(); y = G[z].any(0); k = int((s * inner - o[1]) / h)
                while 0 < k < len(y) - 1 and (y[k] or not y[k - s]) and s * ((k + .5) * h + o[1]) > .01 * H: k -= s      # over the air to the body
                gap[s][z] = (inner + s * ((k + .5) * h + o[1])) / 2
        for g in gap.values():      # in the highest slice the air may already reach into the body: then half of the chest would go with the arm
            if len(g) > 2: g[max(g)] = float(np.median([g[z] for z in sorted(g)[-3:]]))
        tip = {s: arms[s][-1] for s in arms}
    # neck: the narrowest slice under the head
    wide = lambda z: np.ptp(np.flatnonzero((Lb[z][0] == Lb[z][0][int((0 - o[0]) / h), int((0 - o[1]) / h)]).any(0))) if G[z][int((0 - o[0]) / h), int((0 - o[1]) / h)] else 999
    zs = range(max(pit + int(.06 * H / h), int(.70 * H / h)), int(.91 * H / h)); w = np.array([wide(z) for z in zs]); w = np.convolve(np.pad(w, 1, mode="edge"), [1 / 3] * 3, "valid"); neck = (zs[int(w.argmin())] + .5) * h
    for s, g in gap.items():
        if g and max(g) * h < .6 * H: g[int(.67 * H / h)] = .1 * H      # the sleeve hangs on the coat: the armpit is where it is with everybody
        if g: all_ = sorted(g); gap[s] = {z: float(np.interp(z, all_, [g[c] for c in all_])) for z in range(all_[0], all_[-1] + 1)}
    J = {}; J["head"] = np.array([0, 0, neck + .02 * H]); mid = lambda z: (np.argwhere(G[int(z / h)])[:, 0].mean() + .5) * h + o[0]
    for b, k in dict(neck=.965, chest=.80, spine=.68, pelvis=.605).items(): J[b] = np.array([0, 0, neck * k])
    for b in ("pelvis", "spine", "chest", "neck", "head"): J[b][0] = np.clip(mid(J[b][2]), -.03 * H, .03 * H)
    for s, n in ((1, "L"), (-1, "R")):
        P = np.array(arms[s]) if arms[s] else np.array([[0, s * .14 * H, .7 * H], tip[s]]); T = P[-1] + [0, 0, -.5 * h]; z = neck * .935; up = P[: max(2, len(P) // 2)]
        d = np.polyfit(up[:, 2], up[:, 1], 1) if len(up) > 3 else (-.5 * s, 0); y = abs(np.polyval(d, z)) if len(up) > 3 else .1 * H; S = np.array([J["chest"][0], s * np.clip(y, .085 * H, .125 * H), z])
        line = np.vstack([S, P]); far = np.r_[0, np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))]; on = lambda k: np.array([np.interp(k * far[-1], far, line[:, i]) for i in range(3)])
        J["arm" + n], J["fore" + n], J["hand" + n], J["tip" + n] = S, on(.44), on(.78), T
        L = np.array(legs[s]); foot = L[0]; hip = np.array([J["pelvis"][0], s * np.clip(abs(L[:, 1].mean()) * .95, .04 * H, .085 * H), neck * .59]); ankle = np.array([L[len(L) // 3 if len(L) > 3 else 0][0], np.median(L[:, 1]), neck * .055])
        knee = hip + (ankle - hip) * ((hip[2] - neck * .32) / (hip[2] - ankle[2])); J["thigh" + n], J["shin" + n], J["foot" + n] = hip, knee, ankle
    coat = (hem + 1) * h < .82 * J["thighL"][2]; J["hem"] = np.array([0, 0, (hem + 1) * h if coat else 0.]); J["pit"] = np.array([0, abs(np.mean([abs(a[0][1]) for a in arms.values() if a] or [.1 * H])), (pit + 1) * h]); J["top"] = np.array([0, 0, H])
    return J, bad, gap, h
def shares(Q, J, gap, h):
    """For each corner how much each bone carries it."""
    H = J["top"][2]; W = np.zeros((len(Q), len(BONES))); a, y, z = Q.T; mix = lambda W, X, k: W * (1 - k[:, None]) + X * k[:, None]
    # the trunk, from below: each joint is soft over a hand's breadth, the neck over two fingers
    for b in ("pelvis", "spine", "chest", "neck", "head"):
        X = np.zeros_like(W); X[:, I[b]] = 1; r = (.03 if b in ("spine", "chest") else .012) * H; W = mix(W, X, step(J[b][2] - r, J[b][2] + r, z) if b != "pelvis" else np.ones(len(z)))
    # below the belt: a coat or tails on four bones, legs by height
    hip, hem, belt, mid = J["thighL"][2], J["hem"][2], J["spine"][2], J["pelvis"][0]; left = step(-.03 * H, .03 * H, y); T = np.zeros_like(W); C = np.zeros_like(W); near = np.full(len(Q), 9.)
    for n, own in (("L", left), ("R", 1 - left)):
        P = [J[b + n] for b in ("thigh", "shin", "foot")]; k = step(P[1][2] - .035 * H, P[1][2] + .035 * H, z); f = 1 - step(P[2][2] - .008 * H, P[2][2] + .022 * H, z)
        T[:, I["thigh" + n]], T[:, I["shin" + n]], T[:, I["foot" + n]] = own * k, own * (1 - k) * (1 - f), own * f
        for p, q in zip(P, P[1:]): t = np.clip(((Q - p) @ (q - p)) / ((q - p) @ (q - p)), 0, 1); near = np.minimum(near, np.linalg.norm(Q - p - t[:, None] * (q - p), axis=1))
    fr, lf = step(-.05 * H, .05 * H, a - mid), step(-.06 * H, .06 * H, y); C[:, I["coatFL"]], C[:, I["coatFR"]], C[:, I["coatBL"]], C[:, I["coatBR"]] = fr * lf, fr * (1 - lf), (1 - fr) * lf, (1 - fr) * (1 - lf)
    low = 1 - step(belt - .17 * H, belt - .01 * H, z)
    if hem: W = mix(W, C, low); leg = np.maximum(1 - step(hem - .004 * H, hem + .012 * H, z), (near < .045 * H) & (np.hypot(a - mid, y) < .07 * H) & (z < hip - .02 * H))      # legs that go on inside of an open bell
    else:
        # A coat that is open in front down to the crotch: what stands farther off the leg than its inner side does is a tail.
        zs = np.linspace(J["shinL"][2], hip - .06 * H, 9); inside = [near[(np.abs(z - c) < .03 * H) & (np.abs(y) < np.abs(np.interp(c, [J["shinL"][2], hip], [J["shinL"][1], J["thighL"][1]])) - .015 * H)] for c in zs]
        thick = np.interp(z, zs, [np.clip(np.percentile(i, 80), .032 * H, .062 * H) if len(i) > 4 else .055 * H for i in inside])
        tail = step(1.12 * thick, 1.38 * thick, near) * (z < hip) * low
        W = mix(W, C, tail); leg = (1 - step(hip - .05 * H, hip + .035 * H, z)) * (1 - tail)
    W = mix(W, T, np.maximum(leg, z < J["footL"][2] + .02 * H))
    # arms: what lies beyond the air; above the armpit, what is outside of the plane from there to the top of the shoulder
    for s, n in ((1, "L"), (-1, "R")):
        S, E, K, tip = (J[b + n] for b in ("arm", "fore", "hand", "tip")); d = (tip - S) / np.linalg.norm(tip - S); pit = max(gap[s], default=0)
        foot, top = np.array([gap[s].get(pit, .1 * H), (pit + 1) * h]), np.array([abs(S[1]) - .012 * H, S[2] + .05 * H]); v = (top - foot) / np.linalg.norm(top - foot); out = (y * s - foot[0]) * v[1] - (z - foot[1]) * v[0]
        w = step(-.022 * H, .028 * H, out) * (1 - step(S[2] + .05 * H, S[2] + .085 * H, z)) * (y * s > .02 * H)
        rows = sorted(gap[s]); line = np.interp((z / h).astype(int), rows, [gap[s][c] for c in rows]) if rows else np.full(len(z), 9.); w = np.where(z < foot[1], (y * s > line) & (z > tip[2] - .045 * H), w)
        u = (Q - S) @ d; e, k = (E - S) @ d, (K - S) @ d; lo, ha = step(e - .022 * H, e + .022 * H, u), step(k - .012 * H, k + .012 * H, u); A = np.zeros_like(W); A[:, I["arm" + n]], A[:, I["fore" + n]], A[:, I["hand" + n]] = 1 - lo, lo * (1 - ha), lo * ha; W = mix(W, A, w)
    return W
def carried(d, W):
    """Writes the four strongest bones of each corner into UV 1 and 2: bone + share. (glTF counts V from above.)"""
    k = np.argsort(-W, axis=1)[:, :4]; w = np.take_along_axis(W, k, 1); w[w < .03] = 0; w /= w.sum(1, keepdims=True); c = np.where(w > 0, k + np.minimum(w, .98), 0); L = np.empty(len(d.loops), int); d.loops.foreach_get("vertex_index", L)
    while len(d.uv_layers) > 1: d.uv_layers.remove(d.uv_layers[-1])
    for i in (0, 1): u = d.uv_layers.new(name=f"bones{i}"); u.data.foreach_set("uv", np.c_[c[L, 2 * i], 1 - c[L, 2 * i + 1]].astype(np.float32).ravel())
    d.uv_layers.active_index = 0; return k, w
def bind(n):
    file = f"{R}/art/mesh/{n}.glb"; bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.gltf(filepath=file); s = bpy.context.scene
    for o in list(s.objects):
        if o.type != "MESH" or "_far" in o.name: bpy.data.objects.remove(o)
    m = s.objects[0]; m.data.transform(m.matrix_world); m.parent = None; m.matrix_world.identity(); bpy.context.view_layer.objects.active = m; m.select_set(True)
    bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT"); bpy.ops.mesh.remove_doubles(threshold=1e-4); bpy.ops.object.mode_set(mode="OBJECT"); m.name = m.data.name = n
    corners = lambda d: np.array([v.co for v in d.vertices]) * [-1, -1, 1]      # ahead, left, up
    d = m.data; d.calc_loop_triangles(); Q = corners(d); F = np.array([t.vertices for t in d.loop_triangles])
    # Hats are pieces of their own and no part of the body: tools/finish.py says for each corner 1 on the head, 2 on the back, 3 the cord round the neck.
    cap = d.attributes.get("_CAP"); hat = np.zeros(len(Q)) if cap is None else np.round([v.vector[2] for v in cap.data]); own = np.flatnonzero(hat < .5); new = np.full(len(Q), -1); new[own] = np.arange(len(own)); G = new[F]
    J, bad, gap, h = joints(Q[own], G[(G >= 0).all(1)]); W = shares(Q, J, gap, h)
    E = np.array([e.vertices for e in d.edges]); many = np.bincount(E.ravel(), minlength=len(Q))[:, None]
    for _ in range(3): X = np.zeros_like(W); np.add.at(X, E[:, 0], W[E[:, 1]]); np.add.at(X, E[:, 1], W[E[:, 0]]); W = W * .5 + X / np.maximum(many, 1) * .5; W /= W.sum(1, keepdims=True)
    for b, on in (("head", hat == 1), ("chest", hat > 1)): W[on] = 0; W[on, I[b]] = 1
    H = J["top"][2]; arm = W[:, [i for b, i in I.items() if b[:3] in ("arm", "for", "han")]].sum(1); loose = 0
    for n_ in "LR": p, q = J["hand" + n_], J["tip" + n_]; t = np.clip((Q - p) @ (q - p) / ((q - p) @ (q - p)), 0, 1); loose += int(((hat < .5) & (np.linalg.norm(Q - p - t[:, None] * (q - p), axis=1) < .05 * H) & (arm < .7)).sum())
    if loose: bad.append(f"{loose} corners at the hands do not go with the arm")
    k, w = carried(d, W)
    if show:
        os.makedirs(f"{R}/build/bind", exist_ok=True); img = next(i for i in bpy.data.images if i.size[0]); img.scale(256, 256); px = np.empty(256 * 256 * 4, np.float32); img.pixels.foreach_get(px); t = d.loop_triangles; uv = np.empty(len(d.loops) * 2, np.float32); d.uv_layers[0].data.foreach_get("uv", uv); uv = uv.reshape(-1, 2); L = np.array([x.loops for x in t])
        with open(f"{R}/build/bind/{n}.bin", "wb") as f: f.write(struct.pack("2i", len(Q), len(F)) + Q.astype("f4").tobytes() + k.astype("i4").tobytes() + w.astype("f4").tobytes() + F.astype("i4").tobytes() + uv[L].astype("f4").tobytes() + (px.reshape(-1, 4)[:, :3] * 255).astype("u1").tobytes())
        bpy.ops.wm.read_factory_settings(use_empty=True); return J, bad
    from mathutils.kdtree import KDTree
    tree = KDTree(len(Q)); [tree.insert(q, i) for i, q in enumerate(Q)]; tree.balance(); all_ = len(F)
    for j, want in enumerate(LODS):
        c = m.copy(); c.data = d.copy(); c.name = c.data.name = f"{n}_far{j + 1}"; s.collection.objects.link(c); bpy.context.view_layer.objects.active = c; q = c.modifiers.new("d", "DECIMATE"); q.ratio = min(1, want / all_); bpy.ops.object.modifier_apply(modifier="d")
        carried(c.data, np.array([sum(W[i] / (r + .004) for _, i, r in tree.find_n(p, 3 if j < 2 else 1)) for p in corners(c.data)]))
    bpy.ops.export_scene.gltf(filepath=file, export_format="GLB", export_image_format="AUTO", use_selection=False, export_animations=False, export_attributes=cap is not None)      # so that it can be bound again
    return J, bad
for n in names or [n for n in sorted(os.path.basename(f)[:-4] for f in glob.glob(f"{R}/art/mesh/insan_*.glb")) if (told.get(n) or {"stamp": ""})["stamp"] != stamp(n)]:
    J, bad = bind(n); H = J["top"][2]; print("BIND", n, f"{H:.2f} m, neck {J['neck'][2] / H:.2f}, armpit {J['pit'][2] / H:.2f}, hem {J['hem'][2] / H:.2f}, hands to {J['tipL'][2] / H:.2f} {J['tipR'][2] / H:.2f}", *("BAD: " + b for b in bad))
    told[n] = {k: [round(float(x), 4) for x in v] for k, v in J.items()} | {"stamp": told.get(n, {}).get("stamp", "") if show else stamp(n)}
with open(book, "w") as f: f.write("{\n" + ",\n".join(f"  {json.dumps(k)}: {json.dumps(v)}" for k, v in sorted(told.items())) + "\n}\n")
