#!/usr/bin/env python3
"""frames.py   Cuts the paper, wood and copper of the interface from the painted textures art/raw/ui-*.png into assets/ui/ar_*.png (frames, to be stretched as nine slices) and si_*.png (small icons). Everything is drawn at twice its size on a 1080 screen."""
import os, numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter as blur, distance_transform_edt as edt, label, zoom
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); RAW, OUT = f"{R}/art/raw", f"{R}/assets/ui"
rng = np.random.default_rng(4)
def load(n, w=None, h=None):
    i = Image.open(f"{RAW}/{n}.png").convert("RGB")
    if w: i = i.resize((w, h), Image.LANCZOS)
    return np.asarray(i, np.float32) / 255
def save(n, rgb, a=None):
    x = np.dstack([rgb, np.ones(rgb.shape[:2]) if a is None else a]); x[..., :3] = np.where(x[..., 3:] > 0, x[..., :3], 0)
    Image.fromarray((np.clip(x, 0, 1) * 255 + .5).astype(np.uint8)).save(f"{OUT}/{n}.png", optimize=True)
def calm(t, keep, tint):
    """The painted textures were made too orange for the valley: keep of their colour, then a tint."""
    g = (t * np.float32([.3, .59, .11])).sum(-1, keepdims=True); return np.clip((g + (t - g) * keep) * np.float32(tint), 0, 1)
PAPER, WOOD = (.58, (1.03, 1.04, 1.03)), (.60, (.90, .90, .92))
def even(t, s=90): return t * (t.mean((0, 1)) / np.stack([blur(t[..., k], s, mode="reflect") for k in range(3)], -1)) ** .85     # takes the lamp out of a texture, so that it may be stretched
def noise(h, w, s): n = blur(rng.standard_normal((h, w)), s, mode="wrap"); return n / n.std()
def box(h, w, pad, r, wob=0):
    """Distance to the edge of a rounded box, positive inside; wob: how torn the edge is."""
    y, x = np.mgrid[0:h, 0:w] + .5
    qx, qy = np.abs(x - w / 2) - (w / 2 - pad - r), np.abs(y - h / 2) - (h / 2 - pad - r)
    d = r - np.hypot(np.maximum(qx, 0), np.maximum(qy, 0)) - np.minimum(np.maximum(qx, qy), 0)
    return d + (noise(h, w, 7) * wob + noise(h, w, 2.2) * wob * .45 if wob else 0)
def disc(s, r): y, x = np.mgrid[0:s, 0:s] + .5 - s / 2; return r - np.hypot(x, y)
def over(a, ca, b, cb):
    o = a + b * (1 - a); return np.where(o[..., None] > 0, (ca * a[..., None] + cb * (b * (1 - a))[..., None]) / np.maximum(o, 1e-5)[..., None], 0), o
def lit(d, w, soft=1.2):
    """Light on a bevel of width w that runs along the edge of a distance field; the lamp stands upper left."""
    h = np.sqrt(np.clip(1 - (1 - np.clip(d / w, 0, 1)) ** 2, 0, 1)) * w; gy, gx = np.gradient(blur(h, soft)); return np.clip(gx * .55 + gy * .83, -1, 1)
def drop(d, y, s, k): return np.clip(blur(np.roll(np.clip(d + .5, 0, 1), y, 0), s) * k, 0, 1)
def cut(t, h, w):
    if h <= 400 and t is paper:      # small sheets take a place without petals
        spots = [(y, x) for y in range(0, t.shape[0] - h, 40) for x in range(0, t.shape[1] - w, 40)]; y, x = min(spots, key=lambda p: Fuss[p[0]:p[0] + h, p[1]:p[1] + w].max()); return t[y:y + h, x:x + w]
    return t[:h, :w] if h <= t.shape[0] and w <= t.shape[1] else np.asarray(Image.fromarray((np.clip(t, 0, 1) * 255).astype(np.uint8)).resize((w, h), Image.LANCZOS), np.float32) / 255
SHADE = np.float32([.10, .06, .04]); COPPER = np.float32([.67, .45, .31])
paper, wood = calm(np.clip(even(load("ui-kagit")), 0, 1), *PAPER), calm(np.clip(even(load("ui-ahsap")), 0, 1), *WOOD)
Fuss = blur(np.abs(paper - blur(paper, (12, 12, 0))).sum(-1), 4)
def copper(h, w):
    n = noise(h, w, 9) * .035 + noise(h, w, 2) * .02; return COPPER * (1 + n)[..., None]

def sheet(n, h, w, pad, r, torn, tint=(1, 1, 1), shade=.5, edge=.5):
    d = box(h, w, pad, r, torn); a = np.clip(d + .5, 0, 1); l = lit(d, 5)
    c = cut(paper, h, w) * np.float32(tint); c = c * (1 - .16 * np.exp(-np.maximum(d, 0) / 26) - edge * .35 * np.exp(-np.maximum(d, 0) / 3.5))[..., None] * np.float32([1, .985, .95]) ** np.exp(-np.maximum(d, 0) / 30)[..., None] + (l * .12)[..., None]
    save(n, *over(a, c, drop(d, 8, pad * .30, shade), SHADE))
def plank(n, h, w, pad, r, caps, tint=1.0, rim=0):
    d = box(h, w, pad, r); a = np.clip(d + .5, 0, 1); l = lit(d, 14, 2)
    c = cut(wood, h, w) * tint * (1 + l * .55)[..., None]; c = c * (1 - .35 * np.exp(-np.maximum(d, 0) / 3))[..., None]
    c = c * (1 - .28 * np.exp(-((d - 20) / 2.2) ** 2))[..., None] + (.10 * np.exp(-((d - 24) / 2.) ** 2))[..., None] * np.float32([1, .8, .6])     # a carved line
    if rim:
        k = np.clip(d + .5, 0, 1) * np.clip(rim - d + .5, 0, 1); l2 = lit(np.minimum(d, rim - d), rim / 2, .8); c = c * (1 - k[..., None]) + copper(h, w) * (1 + l2 * .75)[..., None] * k[..., None]
    if caps:
        y, x = np.mgrid[0:h, 0:w] + .5; u, v = np.minimum(x, w - x) - pad, np.minimum(y, h - y) - pad
        q = np.minimum(caps - (u + v) * .78 + 0 * u, d - 3); k = np.clip(q + .5, 0, 1); l2 = lit(q, 6, 1); m = copper(h, w) * (1 + l2 * .8)[..., None]
        nail = np.hypot(u - caps * .42, v - caps * .42); m = m * (1 - .45 * np.exp(-((nail - 7) / 1.6) ** 2) + .35 * np.exp(-((nail - 2) / 3) ** 2))[..., None]
        c = c * (1 - .5 * np.clip(blur(k, 4) - k, 0, 1))[..., None]; c = c * (1 - k[..., None]) + m * k[..., None]
    save(n, *over(a, c, drop(d, 8, pad * .32, .55), SHADE))
def metal(n, h, w, pad, r):
    d = box(h, w, pad, r); a = np.clip(d + .5, 0, 1); y = np.linspace(1.16, .84, h)[:, None]; c = copper(h, w) * (y * (1 + lit(d, 16, 2) * .62))[..., None]; c = c * (1 - .4 * np.exp(-np.maximum(d, 0) / 2.5))[..., None]
    c = c * (1 - .22 * np.exp(-((d - 17) / 1.8) ** 2))[..., None] + (.10 * np.exp(-((d - 20) / 1.6) ** 2))[..., None]; save(n, *over(a, c, drop(d, 7, pad * .32, .5), SHADE))
def ring(n, s, r, w):
    """A hammered copper ring; the light runs round it as on real metal."""
    y, x = np.mgrid[0:s, 0:s] + .5 - s / 2; t = np.arctan2(y, x); d = np.minimum(r - np.hypot(x, y), np.hypot(x, y) - (r - w)); a = np.clip(d + .5, 0, 1)
    c = copper(s, s) * (1 + .22 * np.cos(2 * (t + 2.2)) + .10 * np.cos(5 * t + 1) + lit(d, w / 2, 1) * .7)[..., None]; c = c * (1 - .4 * np.exp(-np.maximum(d, 0) / 2))[..., None]; return c, a
def round_(n, s, r, w, dark=1.0, face=wood):
    c, a = ring(n, s, r, w); d = disc(s, r - w + 1); k = np.clip(d + .5, 0, 1); y = np.mgrid[0:s, 0:s][0] / s
    f = cut(face, s, s) * dark * (1.18 - .36 * y)[..., None] * (1 - .55 * np.exp(-np.maximum(d, 0) / 9))[..., None]
    rgb, al = over(a, c, k, f); save(n, *over(al, rgb, drop(disc(s, r), 7, 9, .55), SHADE))

os.makedirs(OUT, exist_ok=True)
sheet("ar_kagit", 768, 768, 40, 10, 1.7)
sheet("ar_fis", 256, 384, 28, 8, 1.2, shade=.45)
sheet("ar_kart", 384, 384, 26, 16, .5, tint=(1, .985, .95), shade=.4, edge=.3)
plank("ar_tahta", 640, 960, 40, 34, 74)
plank("ar_levha", 256, 512, 28, 40, 0, rim=6)
plank("ar_dugme", 200, 420, 24, 46, 0, 1.25)
metal("ar_bakir", 200, 420, 24, 46)
# the frame of the bench: wood round an open middle, a thin line of copper at its inner edge
d = box(480, 480, 0, 40); a = np.clip(d + .5, 0, 1) * np.clip(30 - d + .5, 0, 1); k = np.clip(d - 24 + .5, 0, 1); c = cut(wood, 480, 480) * 1.15 * (1 + lit(np.minimum(d, 26 - d), 10, 1.5) * .6)[..., None]; c = c * (1 - k[..., None]) + copper(480, 480) * (1 + lit(np.minimum(d - 23, 31 - d), 4, .8) * .8)[..., None] * k[..., None]
inner = np.clip(d - 30, 0, 200); save("ar_cerceve", *over(a, c, np.clip(d - 28, 0, 1) * .5 * np.exp(-inner / 16), SHADE))
round_("ar_yuvarlak", 288, 126, 13)
c, a = ring("", 288, 128, 15); save("ar_halka", *over(a, c, np.clip(drop(np.minimum(disc(288, 128), 15 - disc(288, 128)), 5, 6, .8), 0, 1), SHADE))
# a carved hollow: dark at the upper edge, a light lip below
for n, h, w, r in (("ar_yuva", 256, 256, 120), ("ar_oyuk", 200, 320, 34)):
    d = disc(h, r) if n == "ar_yuva" else box(h, w, 8, r); a = np.clip(d + .5, 0, 1); inner = np.clip(blur(np.roll(1 - a, 9, 0), 10), 0, 1)
    k = .30 + .62 * inner; lip = np.clip(np.roll(a, 3, 0) - a, 0, 1); rgb, al = over(a * k, np.broadcast_to(SHADE, (h, w, 3)), lip * .35, np.ones((h, w, 3), np.float32) * np.float32([1, .86, .66])); save(n, rgb, al)
d = disc(256, 100); save("ar_golge", np.broadcast_to(SHADE, (256, 256, 3)), np.clip(blur(np.clip(d + .5, 0, 1), 18), 0, 1) ** 1.2)
y, x = np.mgrid[0:512, 0:512] + .5 - 256; t, q = np.arctan2(y, x), np.hypot(x, y) / 256; rays = sum(k * np.clip(np.cos(t * f + p), 0, 1) ** 3 for f, p, k in ((7, 0, .7), (11, 1.3, .5), (5, 2.6, .5)))
save("ar_isin", np.ones((512, 512, 3), np.float32) * np.float32([1, .86, .58]), np.clip(rays * np.clip(1 - q, 0, 1) ** 1.5 * .8 + np.exp(-(q / .28) ** 2) * .8, 0, 1))

# one petal of the flower of qualities, white, root at the bottom: a full one to be dyed and only its line
h, w = 400, 200; y, x = (np.mgrid[0:h, 0:w] + .5); v = 1 - y / h; u = (x - w / 2) / (w / 2); wide = .80 * np.clip(np.sin(np.pi * np.clip(v, 0, 1) ** 1.35), 0, 1) ** .8 + .001
d = (wide - np.abs(u)) * w / 2 / np.sqrt(1 + np.gradient(wide[:, 0])[:, None] ** 2 * (w / 2) ** 2); a = np.clip(d - 3, 0, 1)
c = .80 + .20 * v - .30 * np.exp(-np.abs(u) * 26) * (v < .82) + .05 * noise(h, w, (26, 3)) + .16 * np.clip(1 - d / 26, 0, 1) - .25 * np.clip(1 - v / .22, 0, 1); save("ar_yaprak", np.repeat(np.clip(c, 0, 1)[..., None], 3, 2), a)
save("ar_iz", np.ones((h, w, 3), np.float32), np.clip(d - 2, 0, 1) * np.clip(8.5 - d, 0, 1))

def key(t):
    """Takes the flat green away and what of it shines into the edges."""
    g = t[..., 1] - np.maximum(t[..., 0], t[..., 2]); a = np.clip(1 - (g - .12) / .55, 0, 1); c = t.copy(); c[..., 1] = np.minimum(c[..., 1], np.maximum(c[..., 0], c[..., 2]) + np.where(a < 1, 0, np.clip(g, 0, .12))); return c, a
t = load("ui-kadran"); c, a = key(t); ys, xs = np.where(a > .5); m = (ys.min(), ys.max() + 1, xs.min(), xs.max() + 1)
c = np.asarray(Image.fromarray((c[m[0]:m[1], m[2]:m[3]] * 255).astype(np.uint8)).resize((400, 400), Image.LANCZOS), np.float32) / 255; save("ar_kadran", calm(c, .72, (.94, .93, .95)), np.clip(disc(400, 194) + .5, 0, 1))
t = load("ui-defter"); c, a = key(t); ys, xs = np.where(a > .5); c, a = c[ys.min():ys.max() + 1, xs.min():xs.max() + 1], a[ys.min():ys.max() + 1, xs.min():xs.max() + 1]; save("ar_defter", calm(c, *PAPER), a)
save("ar_tezgah", calm(load("ui-tezgah-bos"), .58, (.74, .74, .78)))
s, r = 800, 384; k = s / (2 * r); i = Image.open(f"{RAW}/ui-tezgah.png").convert("RGB").resize((s, s), Image.LANCZOS, box=(750.5 - 402 * k, 499.5 - 409.5 * k, 750.5 + 402 * k, 499.5 + 409.5 * k))     # the slab, made quite round
save("ar_tas", *over(np.clip(disc(s, r) + .5, 0, 1), calm(np.asarray(i, np.float32) / 255, .62, (.95, .95, .97)), drop(disc(s, r), 7, 6, .6), SHADE))
NAMES = {"ui-simge-a": "insa zanaat defter istek ambar seyir ayar mektup yol2 yol1 yol3 kaldir takas hediye huzur insan".split(), "ui-simge-b": "ates su toprak hava zaman can odul kilit ozen iplik levha ara ilkbahar sonbahar kis yaz".split()}
for sheet_, names in NAMES.items():
    if not os.path.exists(f"{RAW}/{sheet_}.png"): continue
    c, a = key(load(sheet_)); spots, n = label(blur(a, 5) > .12); h, w = a.shape; own = {}
    for k in range(1, n + 1):      # every blot belongs to the cell its middle lies in
        yy, xx = np.where(spots == k)
        if len(yy) > 300: own.setdefault(min(3, int(yy.mean() / h * 4)) * 4 + min(3, int(xx.mean() / w * 4)), []).append(k)
    for cell, name in enumerate(names):
        keep = np.isin(spots, own[cell]); yy, xx = np.where(keep & (a > .3)); y0, y1, x0, x1 = yy.min(), yy.max() + 1, xx.min(), xx.max() + 1; s = max(y1 - y0, x1 - x0); al = np.where(keep, a, 0)
        big = np.zeros((s, s, 4), np.float32); oy, ox = (s - (y1 - y0)) // 2, (s - (x1 - x0)) // 2; big[oy:oy + y1 - y0, ox:ox + x1 - x0] = np.dstack([c, al])[y0:y1, x0:x1]
        i = Image.fromarray((np.clip(np.dstack([big[..., :3] * big[..., 3:], big[..., 3]]), 0, 1) * 255).astype(np.uint8), "RGBa").resize((148, 148), Image.LANCZOS).convert("RGBA"); o = Image.new("RGBA", (160, 160)); o.paste(i, (6, 6)); o.save(f"{OUT}/si_{name}.png", optimize=True)
