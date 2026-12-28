"""drape.py <raw.glb> <picture.png> <out.glb> [look.png] [bright=.82] [rich=.62]      on ev3070: ~/sehir/v/bin/python
Lays the picture over the model that was made from it. The 3D machine keeps the shapes but blurs the brush and turns lit windows brown.
1. Finds the camera: where the model, seen in perspective, covers its picture best and their contours meet. 2. What the picture shows is taken from there, unless it contradicts what the same raw colour becomes elsewhere.
3. The sides it does not show learn from the rest: the same raw colour, roughness, slope and height means the same paint.
Lit windows and lamps of the picture become pure amber, smooth and unmetallic, everything else rough: so finish.py finds them (like= is not needed any more).
bright, rich: from how much red and how much colour on amber is light; more where straw or cloth shines, less where nothing else is yellow. dark=.6: no lamps above that part of the height, where a golden tree stands. raw=.5: where no picture reaches (panes under low eaves), what the raw model shows in amber, redder than this, is a lamp too. look: the picture and the model from its camera, before and after.

drape.py <raw.glb> view <name>       draws the raw model from above, front right and back left, to <name>_a.png and <name>_b.png, for a painter to go over (art/over.txt)
drape.py <raw.glb> <name>_a.png <out.glb> ...   takes these two paintings: their cameras are known, they fit to the point, and hardly a side is left to guess. front=.6 (with the first picture after the look): the walls it shows, up to that part of the height, come from the first picture, which looks under the eaves. For buildings, whose roofs and backs the player sees most."""
import sys, json, struct, io
import numpy as np, cv2, numba
from PIL import Image
from concurrent.futures import ThreadPoolExecutor
from scipy.optimize import minimize
from scipy.spatial import cKDTree
from scipy.ndimage import distance_transform_edt
src, pic, out, *rest = sys.argv[1:]; SIDES = dict(a=35, b=215); look = next((r for r in rest if "=" not in r), ""); o = dict(bright=.82, rich=.62, front=0., dark=9., raw=0.) | {k: float(v) for k, v in (r.split("=") for r in rest if "=" in r)}
A = np.array([[.4122, .5363, .0515], [.2119, .6807, .1074], [.0883, .2817, .6300]]); B = np.array([[.2105, .7936, -.0041], [1.9780, -2.4286, .4506], [.0259, .7828, -.8087]])
lab = lambda x: np.cbrt(np.clip(x, 0, 1) ** 2.2 @ A.T) @ B.T
rgb = lambda x: np.clip((x @ np.linalg.inv(B).T) ** 3 @ np.linalg.inv(A).T, 0, 1) ** (1 / 2.2)
step = lambda a, b, x: np.clip((x - a) / (b - a), 0, 1)

d = open(src, "rb").read(); n = struct.unpack("<I", d[12:16])[0]; J = json.loads(d[20:20 + n]); D = d[28 + n:]
def read(i): a = J["accessors"][i]; v = J["bufferViews"][a["bufferView"]]; k = {"VEC3": 3, "VEC2": 2, "SCALAR": 1}[a["type"]]; return np.frombuffer(D, {5126: "f4", 5125: "u4", 5123: "u2"}[a["componentType"]], a["count"] * k, v.get("byteOffset", 0) + a.get("byteOffset", 0)).reshape(-1, k)
def img(i): v = J["bufferViews"][J["images"][i]["bufferView"]]; return np.asarray(Image.open(io.BytesIO(D[v["byteOffset"]:v["byteOffset"] + v["byteLength"]])).convert("RGB")) / 255.
p = J["meshes"][0]["primitives"][0]; V = read(p["attributes"]["POSITION"]).astype(float); F = read(p["indices"]).reshape(-1, 3).astype(np.int64); UV = read(p["attributes"]["TEXCOORD_0"]).astype(float); orm = img(1); T = len(orm); col = cv2.resize(img(0), (T, T))   # small things come with a small picture
mid = (V.max(0) + V.min(0)) / 2; V = V - mid; size = np.linalg.norm(V.max(0) - V.min(0)); N = np.cross(V[F[:, 1]] - V[F[:, 0]], V[F[:, 2]] - V[F[:, 0]]); N /= np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-12)

@numba.njit(cache=True, nogil=True)
def raster(P, F, H, W, pad):
    """P: x, y in points and 1/depth. Which triangle is nearest at every point, and where in it."""
    who = np.full((H, W), -1, np.int64); near = np.zeros((H, W)); bar = np.zeros((H, W, 2))
    for f in range(len(F)):
        a, b, c = P[F[f, 0]], P[F[f, 1]], P[F[f, 2]]; area = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])
        if abs(area) < 1e-9: continue
        e = pad / max(np.sqrt(abs(area)), 1.)
        for y in range(max(int(min(a[1], b[1], c[1]) - pad), 0), min(int(max(a[1], b[1], c[1]) + pad) + 2, H)):
            for x in range(max(int(min(a[0], b[0], c[0]) - pad), 0), min(int(max(a[0], b[0], c[0]) + pad) + 2, W)):
                v = ((x - a[0]) * (c[1] - a[1]) - (y - a[1]) * (c[0] - a[0])) / area; w = ((b[0] - a[0]) * (y - a[1]) - (b[1] - a[1]) * (x - a[0])) / area
                if v < -e or w < -e or v + w > 1 + e: continue
                z = a[2] + v * (b[2] - a[2]) + w * (c[2] - a[2])
                if z > near[y, x]: near[y, x] = z; who[y, x] = f; bar[y, x, 0] = v * b[2] / z; bar[y, x, 1] = w * c[2] / z   # even in space, not on the screen
    return who, near, bar

# Long needles narrower than a point of the texture would show the colours of whatever lies beside them there (a glowing line across the floor): they get the one colour of the surface next to them.
E = (UV * T)[F]; E = np.stack([E[:, 1] - E[:, 0], E[:, 2] - E[:, 1], E[:, 0] - E[:, 2]], 1); long = np.linalg.norm(V[F] - V[np.roll(F, 1, 1)], axis=-1).max(1); needle = (np.abs(E[:, 0, 0] * E[:, 1, 1] - E[:, 0, 1] * E[:, 1, 0]) < 1.2 * np.linalg.norm(E, axis=-1).max(1)) & (long > .03 * size)
NV = read(p["attributes"]["NORMAL"]).astype(float); w, _, b = raster(np.c_[UV * T - .5, np.ones(len(UV))], F[~needle], T, T, 0.); ys, xs = np.nonzero(w >= 0); f = F[~needle][w[ys, xs]]; b = b[ys, xs]; at = V[f[:, 0]] + b[:, :1] * (V[f[:, 1]] - V[f[:, 0]]) + b[:, 1:] * (V[f[:, 2]] - V[f[:, 0]])
_, i = cKDTree(np.c_[at, N[~needle][w[ys, xs]] * .1]).query(np.c_[V[F[needle]].mean(1), N[needle] * .1]); g = F[needle].ravel(); F = F.copy(); F[needle] = len(V) + np.arange(len(g)).reshape(-1, 3); V, NV, UV = np.r_[V, V[g]], np.r_[NV, NV[g]], np.r_[UV, np.repeat((np.c_[xs, ys][i] + .5) / T, 3, 0)]

def on(X, who, bar): t = F[who]; return X[t[..., 0]] + bar[..., :1] * (X[t[..., 1]] - X[t[..., 0]]) + bar[..., 1:] * (X[t[..., 2]] - X[t[..., 0]])
def sample(im, x, y): return cv2.remap(im.astype(np.float32), x.astype(np.float32), y.astype(np.float32), cv2.INTER_LINEAR, borderMode=cv2.BORDER_REPLICATE)
def eye(yaw, pitch): f = np.array([np.sin(yaw) * np.cos(pitch), np.sin(pitch), np.cos(yaw) * np.cos(pitch)]); r = np.array([np.cos(yaw), 0, -np.sin(yaw)]); return np.stack([r, np.cross(r, f), -f])   # right, down, away
def see(q, X):
    """q: yaw, pitch, 1/distance in sizes, zoom, shift x, shift y; to points of a square picture of side 1, and 1/depth."""
    R = eye(q[0], q[1]); R[1] *= np.sign(R[1, 1]) * -1; Y = X @ R.T; z = 1 + Y[:, 2] / size * q[2]; return np.c_[Y[:, 0] / size / z * q[3] + q[4], Y[:, 1] / size / z * q[3] + q[5], 1 / z]

def seen(q, H, tex): P = see(q, V); P = np.c_[P[:, :2] * H - .5, P[:, 2]]; who, z, bar = raster(P, F, H, H, 0.); uv = on(UV, who, bar); return who, z, sample(tex, uv[..., 0] * len(tex) - .5, uv[..., 1] * len(tex) - .5)
def above(side): q = np.array([np.radians(SIDES[side]), np.radians(35), .25, 1, 0, 0]); P = see(q, V); lo, hi = P[:, :2].min(0), P[:, :2].max(0); q[3] = .86 / (hi - lo).max(); q[4:] = .5 - (hi + lo) / 2 * q[3]; return q
if pic == "view":
    for side in SIDES:   # a little light and dark edges: a painter has to see the shape
        q = above(side); who, z, c = seen(q, 2048, col); f = eye(q[0], .9)[2] * -1; c = c * (.72 + .28 * np.clip(N[who] @ f, 0, 1))[..., None]; c[who < 0] = .784; away = np.where(who >= 0, 1 / np.maximum(z, 1e-6), 9); c[cv2.dilate(away, np.ones((4, 4))) - away > .012] *= .5
        Image.fromarray((np.clip(cv2.resize(c, (1024, 1024), interpolation=cv2.INTER_AREA), 0, 1) * 255).astype(np.uint8)).save(f"{out}_{side}.png")
    sys.exit()

def picture(f):
    """The picture, square, its paper, and where it is not paper."""
    P0 = np.asarray(Image.open(f).convert("RGB")) / 255.; h, w = P0.shape[:2]; S = max(h, w); paper = np.median(np.r_[P0[:12, :12].reshape(-1, 3), P0[:12, -12:].reshape(-1, 3)], 0); pct = np.tile(paper, (S, S, 1)); pct[(S - h) // 2:(S - h) // 2 + h, (S - w) // 2:(S - w) // 2 + w] = P0
    like = (np.abs(cv2.GaussianBlur(pct, (0, 0), 1.5) - paper).max(-1) < .035).astype(np.uint8); m = np.zeros((S + 2, S + 2), np.uint8)
    for x in range(0, S, 7):
        for c in ((x, 0), (x, S - 1), (0, x), (S - 1, x)):
            if like[c[1], c[0]] == 1: cv2.floodFill(like, m, c, 2)
    return pct, paper, like != 2
small = cv2.resize(col, (256, 256), interpolation=cv2.INTER_AREA); near_lab = lambda im: lab(im) * [.5, 1.5, 1.5]
def card(im, m, soft): return cv2.GaussianBlur(np.dstack([near_lab(im), m * .35]).astype(np.float32), (0, 0), soft) if soft else np.dstack([near_lab(im), m * .35])
def miss(q, H, soft):
    """How unlike the picture the model looks from q, between 0 and 1; soft: seen with half closed eyes, so that a search finds its way."""
    if (H, soft) not in goal: g = card(cv2.resize(pct, (H, H), interpolation=cv2.INTER_AREA), cv2.resize(there.astype(np.float32), (H, H), interpolation=cv2.INTER_AREA), soft); goal[H, soft] = g, there.mean() * H * H
    if not (-.05 < q[1] < 1.2 and 0 <= q[2] < 1.2): return 9.
    g, full = goal[H, soft]; who, _, c = seen(q, H, small); c[who < 0] = paper; return np.minimum(np.linalg.norm(card(c, who >= 0, soft) - g, axis=-1) * 4, 1).sum() / full
def lines(im): e = cv2.Canny(cv2.GaussianBlur((np.clip(im, 0, 1) * 255).astype(np.uint8), (0, 0), 1.2), 30, 80); return e > 0, np.minimum(cv2.distanceTransform(255 - e, cv2.DIST_L2, 5), 12)
def apart(q, H, soft):
    """miss, and how far the contours lie from each other: round roofs and galleries look alike from everywhere, only their posts do not."""
    u = miss(q, H, soft)
    if u == 9: return u
    if H not in goal: goal[H] = lines(cv2.resize(pct, (H, H), interpolation=cv2.INTER_AREA))
    who, _, c = seen(q, H, small); c[who < 0] = paper; (e, d), (eg, dg) = lines(c), goal[H]; return u + (dg[e].mean() + d[eg].mean()) * 100 / H if e.any() else 9.
def polish(q, H, soft, k, how=miss): s = np.array([.08, .08, .12, .03, .02, .02]) * k; return minimize(how, q, (H, soft), "Nelder-Mead", options=dict(initial_simplex=np.vstack([q, q + np.diag(s)]), maxiter=260, xatol=1e-4, fatol=1e-5))
def all_of(qs, H, soft, k, how=miss): how(np.array(qs[0][1]), H, soft); return sorted((r.fun, tuple(r.x)) for r in ThreadPoolExecutor(4).map(lambda q: polish(np.array(q[1]), H, soft, k, how), qs))
def teach(q):
    """The raw colours are too dark and too red, which hides whether things lie right: with what this view shows they are set right."""
    global small; who, _, c = seen(q, 256, small); g = cv2.resize(pct, (256, 256), interpolation=cv2.INTER_AREA); m = (who >= 0) & (cv2.resize(there.astype(np.float32), (256, 256)) > .9); _, nn = cKDTree(lab(c[m])).query(lab(small.reshape(-1, 3)), k=80, workers=-1); small = rgb(np.median(lab(g[m])[nn], 1)).reshape(small.shape); goal.clear()
def search():
    ys, xs = np.nonzero(there); box = np.array([xs.min(), ys.min(), xs.max() + 1, ys.max() + 1]) / S; tries = []
    for yaw in np.radians(np.arange(-60, 61, 6)):
        for pitch in np.radians(np.arange(4, 53, 8)):
            for far in (.15, .4, .7):
                q = np.array([yaw, pitch, far, 1, 0, 0]); P = see(q, V); lo, hi = P[:, :2].min(0), P[:, :2].max(0); q[3] = ((box[2:] - box[:2]) / (hi - lo)).mean(); q[4:] = (box[2:] + box[:2]) / 2 - (hi + lo) / 2 * q[3]; tries.append((miss(q, 128, 2.5), tuple(q)))
    tries.sort(); best = []
    while tries and len(best) < 8:   # the best of eight different sides
        _, q = tries.pop(0)
        if all(abs(q[0] - b[1][0]) > .1 or abs(q[1] - b[1][1]) > .2 for b in best): best.append((0, q))
    best = all_of(best, 128, 2.5, 1)[:4]
    for _ in range(2): teach(np.array(best[0][1])); best = all_of(best[:3] + [(0, tuple(np.array(best[0][1]) + [np.radians(t), 0, 0, 0, 0, 0])) for t in (-7, 7)], 192, 1, .4)   # and a little to both sides
    best = all_of([(0, tuple(np.array(best[0][1]) + [np.radians(t), 0, 0, 0, 0, 0])) for t in (-8, -4, 0, 4, 8)], 256, .8, .3, apart); return polish(np.array(best[0][1]), 384, .6, .1, apart).x

# every point of the texture: where it is in the picture, and whether the picture shows it
P = np.c_[UV * T - .5, np.ones(len(UV))]; tw, _, tb = raster(P, F, T, T, 1.); has = tw >= 0; at = on(V, tw, tb); up = N[tw]
def lay(q):
    _, z, _ = seen(q, S, small); s = see(q, at.reshape(-1, 3)).reshape(T, T, 3); x, y = s[..., 0] * S - .5, s[..., 1] * S - .5
    cam = eye(q[0], q[1]); cam[1] *= np.sign(cam[1, 1]) * -1; ray = at / size + cam[2] / max(q[2], 1e-3); ray /= np.linalg.norm(ray, axis=-1, keepdims=True)
    face = -(up * ray).sum(-1); away = np.where(z > 0, 1 / np.maximum(z, 1e-6), 1e3); first = cv2.erode(away, np.ones((7, 7))); here = 1 / s[..., 2]; slope = np.sqrt(np.clip(1 - face ** 2, 0, 1)) / np.maximum(face, .1)
    k = 2 * int(S * (.004 if known else .012)) + 1; before = cv2.erode(away, np.ones((k, k)))   # beside what stands well in front the picture still shows that, if it lies a little beside the model: no lamp on the floor behind it
    free = (here < sample(first, x, y) + q[2] * (.006 + 4 * slope / S / q[3])) & (here < sample(before, x, y) + q[2] * (.04 + k * slope / S / q[3]))
    return has * free * step(.18, .42, face) * step(.6, 1, sample(cv2.erode(there.astype(np.float32), np.ones((5, 5))), x, y)), sample(pct, x, y), face
pair = pic.endswith("_a.png"); layers, looks = [], []
for side in [*SIDES, *([rest[1]] if o["front"] else [])] if pair else [pic]:
    known = side in SIDES; pct, paper, there = picture(pic[:-5] + side + ".png" if known else side); S = len(pct); goal = {}
    if known: q = above(side); teach(q); q = polish(q, 384, .8, .05, apart).x
    else: q = search()
    print("%.3f unlike, yaw %.0f pitch %.0f far %.2f" % (miss(q, 384, .6), *np.degrees(q[:2]), q[2])); layers.append(lay(q)); looks.append((q, pct, paper))
if pair and o["front"]: t, p2, f = layers[2]; layers[2] = t * step(.6, .3, np.abs(up[..., 1])) * step(o["front"], o["front"] - .05, at[..., 1] / np.ptp(V[:, 1]) + .5), p2, f * 9   # walls below that height
w = np.stack([(t * np.maximum(f, 0) ** 2) ** 3 for t, _, f in layers]); w /= np.maximum(w.sum(0), 1e-9); take = np.max([t for t, _, _ in layers], 0); loose = 1 - w[:2].sum(0) if pair else 1; paint = sum(p * k[..., None] for (_, p, _), k in zip(layers, w))

def lamp_of(c): hi, lo = c.max(-1), c.min(-1); hue = 60 * (c[..., 1] - lo) / np.maximum(hi - lo, 1e-4); return step(o["bright"], o["bright"] + .05, c[..., 0]) * step(o["rich"], o["rich"] + .08, 1 - lo / np.maximum(hi, 1e-4)) * step(26, 31, hue) * step(54, 49, hue) * (c[..., 0] >= c[..., 1])
glow = lamp_of(paint) * (at[..., 1] / np.ptp(V[:, 1]) + .5 < o["dark"]); like_raw = np.dstack([lab(col), orm[..., 1:] * .12, up[..., 1:2] * .03, at[..., 1:2] / size * .15]); aim = np.dstack([lab(paint), glow])
i = np.flatnonzero((take > .95).ravel()); g = np.random.default_rng(1); i = g.choice(i, min(len(i), 60000), False); tree = cKDTree(like_raw.reshape(-1, 7)[i])
raws, aims = like_raw.reshape(-1, 7), aim.reshape(-1, 4)
usual = np.ones(len(raws))   # how usual the paint of a point is among those of the same raw colour: where the picture lies wrong, most still lies right
def learn(j, i, tree):
    if len(j) > 50000: return map(np.concatenate, zip(*(learn(j[k:k + 50000], i, tree) for k in range(0, len(j), 50000))))   # all at once takes 7 GB
    dist, nn = tree.query(raws[j], k=96, workers=-1); nn = i[nn]; wt = np.exp(-(dist / (.02 + dist[:, :1])) ** 2) * usual[nn] ** 3; wt = wt[..., None] / wt.sum(1)[:, None, None]; return (aims[nn] * wt).sum(1), (raws[nn][..., :3] * wt).sum(1)
_, nn = tree.query(raws[i], k=200, workers=-1); usual[i] = np.exp(-(((aims[i][nn] - aims[i][:, None]) / [.12, .06, .06, .5]) ** 2).sum(-1)).mean(1)
j = np.flatnonzero(has.ravel()); got, mean = learn(j, i, tree); learnt = np.zeros((T * T, 4)); learnt[j] = got; off = np.zeros((T * T, 4)); off[j, :3] = (aims[j] - got)[:, :3] * [.5, 1.5, 1.5]; off[j, 3] = 1
off = off.reshape(T, T, 4) * take[..., None]; off[..., 3] = take; off = cv2.GaussianBlur(off, (0, 0), 5); take = take * (1 - loose * step(.15, .24, np.linalg.norm(off[..., :3], axis=-1) / np.maximum(off[..., 3], 1e-3)))   # a patch at a time: a fine lattice may lie a little beside its windows
learnt[j, :3] += np.clip(raws[j, :3] - mean, -.08, .08); learnt = learnt.reshape(T, T, 4)
t = take[..., None]; new = rgb(lab(paint) * t + learnt[..., :3] * (1 - t)); shine = glow * take + step(.3, .5, learnt[..., 3]) * (1 - take)
if o["raw"]: hi, lo = col.max(-1), col.min(-1); hue = 60 * (col[..., 1] - lo) / np.maximum(hi - lo, 1e-4); shine = np.maximum(shine, step(o["raw"], o["raw"] + .06, col[..., 0]) * step(.35, .45, 1 - lo / np.maximum(hi, 1e-4)) * step(24, 29, hue) * step(54, 49, hue) * (1 - take) * (np.linalg.norm(np.cross(V[F[tw, 1]] - V[F[tw, 0]], V[F[tw, 2]] - V[F[tw, 0]]), axis=-1) > 2e-4 * size ** 2))   # panes are big flat faces, a kettle is many small ones
dd, (iy, ix) = distance_transform_edt(~has, return_indices=True); new, shine = new[iy, ix], shine[iy, ix][..., None]; amber = np.array([1, .76, .29])
new = new * (1 - shine) + amber * shine; rough = np.dstack([orm[..., 0], 1 - shine[..., 0], 0 * shine[..., 0]])

def png(a): b = io.BytesIO(); Image.fromarray((np.clip(a, 0, 1) * 255 + .5).astype(np.uint8)).save(b, "PNG"); return b.getvalue()
D = bytearray(); J["bufferViews"] = []
def put(b): D.extend(b"\0" * (-len(D) % 4)); J["bufferViews"].append(dict(buffer=0, byteOffset=len(D), byteLength=len(b))); D.extend(b); return len(J["bufferViews"]) - 1
J["accessors"] = [dict(bufferView=put((V + mid).astype("<f4").tobytes()), componentType=5126, count=len(V), type="VEC3", min=(V + mid).min(0).tolist(), max=(V + mid).max(0).tolist()), dict(bufferView=put(NV.astype("<f4").tobytes()), componentType=5126, count=len(V), type="VEC3"), dict(bufferView=put(UV.astype("<f4").tobytes()), componentType=5126, count=len(V), type="VEC2"), dict(bufferView=put(F.astype("<u4").tobytes()), componentType=5125, count=F.size, type="SCALAR")]
p["attributes"], p["indices"] = dict(POSITION=0, NORMAL=1, TEXCOORD_0=2), 3
for im, x in zip(J["images"], (new, rough)): im.update(bufferView=put(png(x)), mimeType="image/png")
D += b"\0" * (-len(D) % 4); J["buffers"][0]["byteLength"] = len(D); s = json.dumps(J).encode(); s += b" " * (-len(s) % 4); open(out, "wb").write(struct.pack("<4sIIII", b"glTF", 2, 28 + len(s) + len(D), len(s), 0x4E4F534A) + s + struct.pack("<II", len(D), 0x004E4942) + bytes(D))
if look:
    u = 620; rows = []
    for q, pct, paper in looks:
        who, _, before = seen(q, 1024, col); _, _, after = seen(q, 1024, new); a = (who >= 0)[..., None]; rows.append(np.hstack([cv2.resize(np.where(a, i, paper) if i is not pct else i, (u, u), interpolation=cv2.INTER_AREA) for i in (pct, before, after)]))
    Image.fromarray((np.clip(np.vstack(rows), 0, 1) * 255).astype(np.uint8)).save(look)
print("DRAPED", src.split("/")[-1], "taken %.0f%%" % (take[has].mean() * 100), "glows %.1f%%" % (shine[has].mean() * 100))
