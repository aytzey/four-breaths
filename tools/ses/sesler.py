"""Everything that is not music: the interface, the 22 techniques, what happens in the valley, its places and its workplaces.
  sesler.py <folder> [name...]     makes <name>.wav, further takes as <name>-2.wav ... (one channel, only the places have two)
  sesler.py kaynak                 prints the table of the recordings for docs/CREDITS.md
Recordings lie in $KAYIT (default ~/sehir/ses): fs/<number of Freesound>.ogg and the packs of Kenney; all of them CC0, who made them is in kaynak.json."""
import glob, json, os, subprocess, sys
from orkestra import *
from calgilar import calgi

KAYIT = os.path.expanduser(os.environ.get("KAYIT", "~/sehir/ses"))
used = set()

def load(src, a, b, rate, ch):
    used.add(str(src))
    p = f"{KAYIT}/fs/{src}.ogg" if isinstance(src, int) else glob.glob(f"{KAYIT}/kenney/*/Audio/{src}.ogg")[0]
    cut = ["-ss", str(a)] + (["-t", str(b - a)] if b else [])
    x = np.frombuffer(subprocess.run(["ffmpeg", "-nostdin", "-v", "error", *cut, "-i", p, "-f", "f32le", "-ac", str(ch), "-ar", str(rate), "-"], capture_output=True, check=True).stdout, "<f4").astype(float)
    return x if ch == 1 else x.reshape(-1, ch)
def curve(n, up, down):
    e = np.ones(n); u, d = min(int(up * SR), n), min(int(down * SR), n)
    if u: e[:u] *= np.sin(np.linspace(0, np.pi / 2, u)) ** 2
    if d: e[n - d:] *= np.cos(np.linspace(0, np.pi / 2, d)) ** 2
    return e
def K(src, a=0, b=None, sp=1., lo=60, hi=None, up=.003, down=.06, cut=None, trim=True):
    """A piece of a recording, from its first real sound on, peak 1. sp: played faster and higher."""
    x = band(load(src, a, b, int(SR / sp), 1), "high", lo)
    if hi: x = band(x, "low", hi)
    if trim:
        e = np.abs(x); x = x[max(0, np.flatnonzero(e > e.max() * .04)[0] - 144):np.flatnonzero(e > e.max() * .006)[-1] + 960]
    if cut: x = x[:int(cut * SR)]
    return x * curve(len(x), up, down) / np.abs(x).max()
def N(who, m, dur=.6, vel=.45, take=0, hi=None, fall=None):
    """A note of the orchestra, peak 1."""
    x = calgi(who).note(midi(m) if isinstance(m, str) else m, dur, vel, take, fall=fall).mean(1)
    if hi: x = band(x, "low", hi)
    return x / np.abs(x).max()
def nefes(dur, lo, hi, up, down, to=None, seed=1):
    """Moving air: noise between lo and hi, which wander to `to` meanwhile."""
    r = np.random.default_rng(seed); n = int(dur * SR); w = r.standard_normal(n); x = band(w, "band", (lo, hi))
    if to: k = np.linspace(0, 1, n); y = band(w, "band", to); x = x / x.std() * np.cos(k * np.pi / 2) + y / y.std() * np.sin(k * np.pi / 2)
    g = r.uniform(-1, 1, n // 4800 + 2); x *= 1 + .35 * np.interp(np.arange(n), np.arange(len(g)) * 4800, g)
    return x * curve(n, up, down) / np.abs(x).max()
def damla(f, dur=.09, up=1.35):
    """A drop, a bubble: a round tone that rises while it dies."""
    t = np.arange(int(dur * SR)) / SR; g = f * (1 + (up - 1) * t / dur)
    return np.sin(2 * np.pi * np.cumsum(g) / SR) * np.exp(-t / dur * 4.5) * np.minimum(1, t / .002)
def baloncuk(dur, rate, lo, hi, seed, length=.09):
    r = np.random.default_rng(seed); x = np.zeros(int((dur + .3) * SR)); t = 0
    while (t := t + r.exponential(1 / rate)) < dur:
        d = damla(np.exp(r.uniform(np.log(lo), np.log(hi))), length * r.uniform(.6, 1.5), r.uniform(1.1, 1.6)) * r.uniform(.25, 1); i = int(t * SR); x[i:i + len(d)] += d[:len(x) - i]
    return x / np.abs(x).max()
def loud(x):
    """The loudest 50 ms, weighed roughly like an ear does."""
    y = band(x, "high", 120, 1); y = y + .6 * band(y, "high", 1800, 1); c = np.concatenate([[0], np.cumsum(y ** 2)]); w = 2400
    return 10 * np.log10(max((c[w:] - c[:-w]).max() / w if len(c) > w else c[-1] / w, 1e-12))
_ir = None
def ses(target, *layers, oda=.07, down=.12, cut=None):
    """Layers (second, dB, sound) on top of each other, in a small warm room, as loud as asked for."""
    global _ir
    if _ir is None: _ir = hall(.9, seed=11, dark=1.3)
    x = np.zeros(max(int(t * SR) + len(y) for t, _, y in layers))
    for t, g, y in layers: i = int(t * SR); x[i:i + len(y)] += y * 10 ** (g / 20)
    if oda: x = np.concatenate([x, np.zeros(len(_ir) - 1)]) + oda * fftconvolve(x, _ir.mean(1)) * 1.6
    if cut: x = x[:int(cut * SR)]
    x = x[:np.flatnonzero(np.abs(x) > np.abs(x).max() * .003)[-1] + 1]; x = x * curve(len(x), 0, min(down, len(x) / SR / 3))
    return soft(x * 10 ** ((target - loud(x)) / 20), .84)
def yer(level, *layers, sec=56, x=4.):
    """A place: (from, dB, recording, highpass, lowpass, speed), two channels, its end melting into its beginning."""
    n, k = int(sec * SR), int(x * SR); out = np.zeros((n, 2)); ramp = np.sqrt(np.linspace(0, 1, k))[:, None]
    for a, g, src, lo, hi, sp in layers:
        y = load(src, a, None, int(SR / abs(sp)), 2); y = band(y if sp > 0 else y[::-1], "high", lo, 3)
        if hi: y = band(y, "low", hi)
        while len(y) < n + k: y = np.concatenate([y[:-k], y[-k:] * ramp[::-1] + y[:k] * ramp, y[k:]])
        y = y[:n + k]; e = np.sqrt(np.maximum(fftconvolve((y ** 2).mean(1), np.ones(SR) / SR, "same"), 0)); y = y * ((e.mean() + .25 * e.max()) / (e + .25 * e.max()))[:, None]      # what jumps out steps back a little
        y[:k] = y[:k] * ramp + y[n:] * ramp[::-1]; y = y[:n]; out += y / np.sqrt((y ** 2).mean()) * 10 ** (g / 20)
    return soft(out * 10 ** ((level - loudness(out)) / 20), .7)

S = {}
def ad(name, *takes): S[name] = takes

# ---------------------------------------------------------------- the interface: paper, wood, soft copper
UI = -29
ad("kagit", lambda: ses(UI, (0, 0, K(749880, hi=6500, cut=.55, down=.2))), lambda: ses(UI, (0, 0, K(630019, hi=6500, cut=.55, down=.2))), lambda: ses(UI, (0, 0, K("bookFlip2", hi=6500, cut=.6, down=.2))))
ad("kapat", lambda: ses(UI, (0, 0, K("bookFlip1", sp=.86, hi=5000, cut=.45, down=.2)), (.16, -7, K("impactWood_light_002", sp=.8, hi=2200))), lambda: ses(UI, (0, 0, K("bookFlip3", sp=.86, hi=5000, cut=.45, down=.2)), (.15, -7, K("impactWood_light_003", sp=.78, hi=2200))))
ad("tik", *[lambda i=i: ses(UI - 2, (0, 0, K(f"impactWood_light_00{i}", sp=1.05, hi=3400, cut=.16)), (0, -9, N("kalimba", "D5", .25, .3, i, fall=.2))) for i in (0, 1, 4)])
ad("sec", *[lambda i=i, m=m: ses(UI - 4, (0, 0, N("marimba", m, .2, .3, i, 2600, .2)), (0, -10, K(f"impactWood_light_00{i}", sp=1.4, hi=4000, cut=.08))) for i, m in ((0, "A4"), (1, "D5"), (2, "B4"))])
ad("bakir", lambda: ses(UI + 1, (0, 0, N("yumusak", "D5", .9, .4, fall=.9)), (.09, -2, N("yumusak", "A5", 1.1, .35, fall=1.)), (0, -12, K("impactTin_medium_001", hi=3500, cut=.12)), oda=.3), lambda: ses(UI + 1, (0, 0, N("yumusak", "E5", .9, .4, fall=.9)), (.09, -2, N("yumusak", "A5", 1.1, .35, fall=1.)), (0, -12, K("impactTin_medium_003", hi=3500, cut=.12)), oda=.3))
ad("yok", *[lambda i=i: ses(UI - 1, (0, 0, N("boguktef", 3, .18, .4, i, 900)), (.13, -2, N("boguktef", 1, .22, .4, i + 1, 800))) for i in (0, 2)])
ad("al", lambda: ses(UI - 1, (0, 0, K("cloth1", sp=1.15, hi=5000, cut=.3, down=.15)), (.05, -7, N("kalimba", "A4", .2, .3, fall=.2))), lambda: ses(UI - 1, (0, 0, K("cloth3", sp=1.15, hi=5000, cut=.3, down=.15)), (.05, -7, N("kalimba", "B4", .2, .3, fall=.2))), lambda: ses(UI - 1, (0, 0, K("handleSmallLeather", sp=1.2, hi=5000, cut=.3, down=.15)), (.05, -7, N("kalimba", "D5", .2, .3, fall=.2))))
ad("koy", *[lambda i=i: ses(UI + 1, (0, 0, K(f"impactWood_medium_00{i}", sp=.95, hi=2600, cut=.25)), (.01, -8, K("cloth2", hi=3500, cut=.2))) for i in (0, 1, 3)])
ad("geri", lambda: ses(UI - 1, (0, 0, K("bookFlip2", sp=1.12, hi=5000, cut=.35, down=.15)[::-1]), (.26, -6, K("impactWood_light_000", sp=.9, hi=2600))), lambda: ses(UI - 1, (0, 0, K("bookFlip1", sp=1.1, hi=5000, cut=.35, down=.15)[::-1]), (.26, -6, K("impactWood_light_004", sp=.9, hi=2600))))
ad("zaman", lambda: ses(UI, (0, 0, N("takoz", -5, .1, .4, 0, 3000)), (.14, -3, N("takoz", -9, .1, .4, 1, 2600))), lambda: ses(UI, (0, 0, N("takoz", -4, .1, .4, 2, 3000)), (.14, -3, N("takoz", -8, .1, .4, 3, 2600))))
ad("muhur", lambda: ses(UI + 4, (0, 0, K(749880, hi=5000, cut=.5, down=.2)), (.42, 0, K("impactWood_heavy_001", sp=.75, hi=900)), (.43, -8, K("impactSoft_medium_001", hi=1800)), (.75, -10, N("yumusak", "D5", 1.2, .35, fall=1.1)), oda=.22))
ad("yaz", lambda: ses(UI, (0, 0, K(540567, 6.5, 7.5, lo=900, hi=7500, up=.02, down=.15))), lambda: ses(UI, (0, 0, K(540567, 7.6, 8.7, lo=900, hi=7500, up=.02, down=.15))))
ad("yol", *[lambda i=i: ses(UI - 1, (0, 0, K(f"footstep_grass_00{i}", sp=.9, hi=3200, cut=.3)), (.02, -5, K(f"impactSoft_medium_00{i}", hi=900))) for i in (0, 2, 3)])
ad("temel", *[lambda i=i: ses(UI + 5, (0, 0, K(f"impactWood_heavy_00{i}", sp=.8, hi=1500)), (.02, -4, K(353907, 0, 1.2, lo=150, hi=4500, cut=.7, down=.3)), (.19, -5, K(f"impactPlank_medium_00{i}", sp=.9, hi=2500))) for i in (0, 2)])

# ---------------------------------------------------------------- the 22 techniques; what one does with ones hands, a second or so
T = -24
ates = lambda a, b, **k: K(453784, a, b, lo=k.pop("lo", 120), up=.2, down=.4, trim=False, **k)
ors = lambda i, sp=.8, hi=5200: K(667712, [.15, 1.15, 2.05, 3.1, 4.2][i], [1.1, 2.0, 3.0, 4.1, 5.4][i], sp=sp, hi=hi, lo=90, down=.4)
ad("teknik_tavla", lambda: ses(T, (0, 0, nefes(1.3, 120, 700, .35, .6, (200, 1500), 3)), (.1, -2, ates(4, 5.6, hi=5000)), (.55, -13, ors(1, .55, 2500))), lambda: ses(T, (0, 0, nefes(1.3, 110, 650, .3, .6, (220, 1500), 4)), (.1, -2, ates(20, 21.6, hi=5000)), (.6, -13, ors(2, .5, 2500))))
ad("teknik_erit", lambda: ses(T, (0, -2, nefes(1.7, 60, 320, .4, .7, (90, 500), 5)), (.1, -4, baloncuk(1.3, 6, 110, 260, 7, .16)), (0, -9, ates(8, 9.8, hi=3000))), lambda: ses(T, (0, -2, nefes(1.7, 60, 320, .4, .7, (90, 500), 6)), (.1, -4, baloncuk(1.3, 6, 100, 240, 9, .17)), (0, -9, ates(30, 31.8, hi=3000))))
ad("teknik_firinla", lambda: ses(T, (0, 0, K(578491, 0, 2, lo=70, hi=1400, cut=.5, down=.2)), (.4, 1, K("impactPlate_heavy_001", sp=.6, hi=900)), (.45, -4, ates(12, 13.6, hi=1100, lo=60))), lambda: ses(T, (0, 1, K("impactPlate_heavy_003", sp=.55, hi=900)), (.05, -4, ates(40, 41.7, hi=1100, lo=60)), (.05, -9, K("impactWood_heavy_002", sp=.6, hi=1200))))
ad("teknik_tutsule", lambda: ses(T - 2, (0, 0, nefes(1.8, 900, 5200, .5, .9, (500, 2600), 8)), (.1, -4, ates(16, 17.8, hi=6500, lo=700))), lambda: ses(T - 2, (0, 0, nefes(1.8, 800, 4800, .5, .9, (450, 2400), 9)), (.1, -4, ates(44, 45.8, hi=6500, lo=700))))
ad("teknik_suver", lambda: ses(T, (0, -2, K("impactSoft_heavy_000", sp=.8, hi=900)), (.02, 0, K(872946, 14.2, 16.4, lo=700, hi=9000, up=.03, down=1.3, trim=False)), (.05, -7, baloncuk(1.1, 22, 300, 900, 3, .06))), lambda: ses(T, (0, -2, K("impactSoft_heavy_002", sp=.8, hi=900)), (.02, 0, K(872946, 16.4, 18.4, lo=700, hi=9000, up=.03, down=1.3, trim=False)), (.05, -7, baloncuk(1.1, 22, 300, 900, 5, .06))))
ad("teknik_demle", lambda: ses(T - 1, (0, 0, K(235779, 0, 1.6, lo=250, hi=5000, down=.5)), (1.1, -8, baloncuk(.7, 9, 420, 1100, 4, .07))), lambda: ses(T - 1, (0, 0, K(235779, .5, 2.2, sp=.94, lo=250, hi=5000, down=.5)), (1.2, -8, baloncuk(.7, 9, 420, 1100, 6, .07))))
ad("teknik_boya", lambda: ses(T - 2, (0, 0, K(487815, .8, 1.7, lo=350, hi=6000, up=.08, down=.3, trim=False)), (.75, -3, K(487815, 2.9, 3.8, lo=350, hi=6000, up=.08, down=.3, trim=False)), (.35, -9, baloncuk(.9, 7, 500, 1300, 11, .06))), lambda: ses(T - 2, (0, 0, K(518475, 2.0, 3.4, lo=300, hi=5200, up=.1, down=.4, trim=False)), (.8, -8, baloncuk(.6, 8, 500, 1300, 12, .06))))
ad("teknik_dondur", lambda: ses(T - 1, (0, 0, K(342546, lo=300, hi=8000, cut=1.2, down=.4)), (.1, -7, N("cancubuk", "A5", 1.2, .3)), (.35, -9, N("cancubuk", "E6", 1.2, .3)), oda=.3), lambda: ses(T - 1, (0, 0, K(262635, lo=300, hi=8000, cut=1.2, down=.4)), (.1, -7, N("cancubuk", "B5", 1.2, .3)), (.35, -9, N("cancubuk", "F#6", 1.2, .3)), oda=.3))
ad("teknik_dov", lambda: ses(T, (0, 0, ors(0)), (.42, -2, ors(1)), (.84, 1, ors(2))), lambda: ses(T, (0, 0, ors(3)), (.44, -5, ors(1, .84)), (.66, -7, ors(0, .84)), (.9, 0, ors(4))), lambda: ses(T, (0, 0, ors(4, .76)), (.46, 0, ors(3, .78))))
ad("teknik_ogut", *[lambda a=a: ses(T - 1, (0, 0, K(316688, a, a + 1.7, lo=120, hi=4200, up=.15, down=.4, trim=False)), (0, -8, K(337619, 2.0, 3.4, lo=300, hi=3500, trim=False))) for a in (2.2, 8.4, 20.6)])
ad("teknik_yogur", *[lambda a=a: ses(T - 1, (0, 0, K(612769, a, a + 1.4, sp=.85, lo=70, hi=2400, up=.05, down=.3)), (.15, -5, K(442772, sp=.7, hi=2200, cut=.5, down=.2)), (.8, -7, K(442772, sp=.62, hi=2000, cut=.5, down=.2))) for a in (11.2, 17.4)])
ad("teknik_oy", lambda: ses(T - 1, (0, 0, K(847375, 5.6, 6.6, sp=.95, lo=250, hi=5500, up=.04, down=.2, trim=False)), (1.05, 0, K(204946, hi=3500, cut=.3)), (1.1, -7, K("impactWood_light_001", hi=3500))), lambda: ses(T - 1, (0, 0, K(847375, 10.1, 11.4, sp=.95, lo=250, hi=5500, up=.04, down=.2, trim=False)), (1.3, -3, K("impactWood_medium_002", hi=3000))))
ad("teknik_kurut", lambda: ses(T - 2, (0, 0, nefes(1.8, 250, 1400, .6, .9, (350, 2600), 13)), (.3, -5, K("cloth4", sp=.8, hi=4000)), (.95, -7, K("cloth1", sp=.75, hi=4000))), lambda: ses(T - 2, (0, 0, nefes(1.8, 230, 1300, .6, .9, (330, 2500), 14)), (.35, -5, K("cloth2", sp=.8, hi=4000)), (1., -7, K("cloth3", sp=.75, hi=4000))))
ad("teknik_ufle", lambda: ses(T - 1, (0, 0, nefes(1.4, 350, 2200, .25, .6, (500, 4200), 15)), (.35, -6, ates(24, 25.4, hi=5000, lo=200)), (.7, -12, N("cam", "A5", .8, .3))), lambda: ses(T - 1, (0, 0, nefes(1.5, 330, 2000, .25, .6, (480, 4000), 16)), (.35, -6, ates(50, 51.4, hi=5000, lo=200)), (.7, -12, N("cam", "B5", .8, .3))))
def cark(n, seed):         # the wheel and its pedal
    r = np.random.default_rng(seed); out = [(0, -6, nefes(n * .21 + .3, 240, 900, .2, .4, seed=seed))]
    for i in range(n): out.append((i * .21 + r.uniform(0, .016), -(i % 2) * 4 - r.uniform(0, 2), K(f"impactWood_light_00{(i * 3) % 5}", sp=.8 + .15 * (i % 2), hi=2400, cut=.12)))
    return out
ad("teknik_egir", lambda: ses(T - 2, *cark(7, 21)), lambda: ses(T - 2, *cark(6, 22)))
ad("teknik_doku", *[lambda a=a, i=i: ses(T - 1, (0, 0, K(510266, a, a + 1.35, lo=150, hi=6000, up=.02, down=.2)), (.55, -5, K(f"impactPlank_medium_00{i}", sp=.9, hi=2200)), (.8, -8, K(f"impactPlank_medium_00{i + 1}", sp=1., hi=2200))) for a, i in ((10.2, 0), (13.4, 2), (21.5, 1))])
ad("teknik_damit", lambda: ses(T - 2, (0, -6, baloncuk(1.5, 14, 160, 420, 23, .1)), (.5, 0, damla(1175, .22, 1.02)), (.95, -2, damla(1319, .22, 1.02)), (1.45, 0, damla(1760, .3, 1.02)), oda=.4), lambda: ses(T - 2, (0, -6, baloncuk(1.5, 14, 160, 420, 24, .1)), (.55, 0, damla(1480, .22, 1.02)), (1.05, -2, damla(1175, .22, 1.02)), (1.5, 0, damla(1760, .3, 1.02)), oda=.4))
ad("teknik_sirla", lambda: ses(T - 1, (0, -2, K(487815, 1.6, 2.6, lo=400, hi=5500, up=.1, down=.3, trim=False)), (.7, 0, N("cancubuk", "D5", 1.4, .4)), (.78, -5, N("cancubuk", "A5", 1.4, .35)), oda=.3), lambda: ses(T - 1, (0, -2, K(487815, 4.2, 5.2, lo=400, hi=5500, up=.1, down=.3, trim=False)), (.7, 0, N("cancubuk", "E5", 1.4, .4)), (.78, -5, N("cancubuk", "B5", 1.4, .35)), oda=.3))
ad("teknik_cak", *[lambda i=i, m=m: ses(T, (0, 0, K(f"impactMining_00{i}", sp=1.25, hi=7000, cut=.3)), (.02, -5, K(398448, lo=700, hi=9000, cut=.7, down=.4)), (.05, -9, N("metal", m, .9, .4)), oda=.2) for i, m in ((0, "A6"), (2, "D6"))])
ad("teknik_mayala", lambda: ses(T - 3, (0, -3, K("cloth4", sp=.75, hi=2500)), (.5, 0, baloncuk(1.3, 5, 130, 380, 31, .15))), lambda: ses(T - 3, (0, -3, K("cloth2", sp=.72, hi=2500)), (.5, 0, baloncuk(1.3, 5, 120, 350, 33, .15))))
ad("teknik_ciyle", *[lambda ns=ns: ses(T - 4, *[(i * .23 + .05 * (i % 2), -2 * (i % 3), N("cancubuk", m, .9, .28, i)) for i, m in enumerate(ns)], (0, -14, nefes(1.6, 1500, 6000, .5, .8, seed=35)), oda=.5) for ns in (("E6", "A5", "F#6", "B5", "D6"), ("D6", "F#6", "B5", "E6", "A5"))])
def gergin(m, frm):        # a string is turned up to its note
    x = N("tel", m, 1.1, .5); n = len(x); r = np.where(np.arange(n) < .55 * SR, 2 ** ((frm + (-frm) * np.minimum(1, np.arange(n) / (.45 * SR)) ** 1.5) / 12), 1)
    return np.interp(np.cumsum(r), np.arange(n), x, right=0)
ad("teknik_akort", lambda: ses(T - 1, (0, 0, gergin("A4", -1.2)), (.95, -1, N("tel", "A4", 1.2, .5, 1)), (.95, -5, N("tel", "E5", 1.2, .45)), oda=.25), lambda: ses(T - 1, (0, 0, gergin("D4", -1)), (.95, -1, N("tel", "D4", 1.2, .5, 1)), (.95, -5, N("tel", "A4", 1.2, .45)), oda=.25))

# ---------------------------------------------------------------- what happens; the words of the valley (a b f# e) in small
O = -25
def soz(who, base, beat=.42, vel=.45, last=1.6, fall=None, second=None, gap=0):
    ns = [(0, base), (1.5, base + 2), (2, base - 3), (3.4, base - 5), (4.9, base + 5 if gap else base - 7)]
    out = [(t * beat, 0, N(who, m, beat * 1.3 if i < 4 else last, vel, i, fall=fall)) for i, (t, m) in enumerate(ns)]
    return out + ([(3.4 * beat, -7, N(second, "E4", 1.4, .3)), (4.9 * beat, -7, N(second, "D4", 2, .3)), (4.9 * beat, -8, N(second, "A4", 2, .3))] if second else [])
A4 = 69
ad("bitti", lambda: ses(O, (0, 0, N("yumusak", "D4", 1.6, .4)), (.16, 0, N("yumusak", "A4", 1.6, .4)), (.34, 1, N("yumusak", "D5", 1.9, .45)), (.34, -9, N("arp", "F#5", 1.8, .4)), oda=.4, down=.6), lambda: ses(O, (0, 0, N("yumusak", "D4", 1.6, .4)), (.16, 0, N("yumusak", "G4", 1.6, .4)), (.34, 1, N("yumusak", "B4", 1.9, .45)), (.5, -5, N("arp", "D5", 1.8, .4)), oda=.4, down=.6))
ad("kesif_kor", lambda: ses(O + 1, *soz("titrek", A4, .4, .5, second="cello"), oda=.45, down=1.))
ad("kesif_akar", lambda: ses(O + 1, *soz("cancubuk", A4, .4, .45, second="cam"), oda=.5, down=1.))
ad("kesif_kaya", lambda: ses(O + 1, *soz("marimba", A4 - 12, .4, .5, second="yumusak"), (1.96, -6, N("davul", 0, .6, .4, hi=600)), oda=.4, down=1.))
ad("kesif_esin", lambda: ses(O + 1, *soz("okarina", A4 + 12, .4, .4, fall=.25), (1.36, -9, N("metal", "E6", 1.4, .3)), (1.96, -9, N("metal", "A5", 1.6, .3)), oda=.5, down=1.))
ad("ozellik", lambda: ses(O - 2, (0, 0, N("kalimba", "A4", .8, .4)), (.2, 0, N("kalimba", "B4", .8, .4)), (.4, 1, N("kalimba", "F#5", 1.4, .4)), oda=.35, down=.6))
ad("kuruldu", lambda: ses(O + 1, (0, 0, K(204946, hi=3200, cut=.3)), (.2, 1, K(154465, hi=3200, cut=.3)), (.42, 0, K("impactPlank_medium_002", sp=.85, hi=2600)), (.62, -7, N("marimba", "D4", 1.2, .4)), (.74, -7, N("marimba", "A4", 1.4, .4)), oda=.25), lambda: ses(O + 1, (0, 0, K(154465, hi=3200, cut=.3)), (.2, 1, K(204946, hi=3200, cut=.3)), (.42, 0, K("impactPlank_medium_004", sp=.85, hi=2600)), (.62, -7, N("marimba", "E4", 1.2, .4)), (.74, -7, N("marimba", "B4", 1.4, .4)), oda=.25))
ad("kaldirildi", lambda: ses(O - 1, (0, 0, K(567250, lo=90, hi=2600, cut=1.1, down=.6)), (.05, -4, K("impactPlank_medium_000", sp=.75, hi=1800)), (.3, -7, K("impactPlank_medium_003", sp=.7, hi=1800))), lambda: ses(O - 1, (0, 0, K(521956, lo=90, hi=2600, cut=1.1, down=.6)), (.05, -4, K("impactPlank_medium_001", sp=.75, hi=1800)), (.3, -7, K("impactPlank_medium_004", sp=.7, hi=1800))))
ad("geldi", lambda: ses(O - 1, (0, 0, N("kaval", "D4", .32, .4)), (.34, 0, N("kaval", "E4", .3, .4)), (.66, 1, N("kaval", "A4", 1.1, .42)), (.66, -8, N("arp", "D4", 1.4, .4)), oda=.4, down=.6), lambda: ses(O - 1, (0, 0, N("kaval", "E4", .32, .4)), (.34, 0, N("kaval", "F#4", .3, .4)), (.66, 1, N("kaval", "B4", 1.1, .42)), (.66, -8, N("arp", "G4", 1.4, .4)), oda=.4, down=.6))
ad("dost", lambda: ses(O - 2, (0, 0, N("kalimba", "D5", .5, .4)), (.13, -1, N("kalimba", "F#5", .5, .4)), (.3, 0, N("kalimba", "A5", 1.2, .4)), oda=.35, down=.5), lambda: ses(O - 2, (0, 0, N("kalimba", "D5", .5, .4)), (.13, -1, N("kalimba", "G5", .5, .4)), (.3, 0, N("kalimba", "B5", 1.2, .4)), oda=.35, down=.5))
ad("istek", lambda: ses(O - 2, (0, 0, K("bookFlip2", sp=1.1, hi=5000, cut=.3)), (.2, -1, N("ince", "A4", .9, .4)), (.38, 0, N("ince", "D5", 1.2, .4)), oda=.3, down=.5), lambda: ses(O - 2, (0, 0, K("bookFlip1", sp=1.1, hi=5000, cut=.3)), (.2, -1, N("ince", "B4", .9, .4)), (.38, 0, N("ince", "E5", 1.2, .4)), oda=.3, down=.5))
ad("istek_tamam", lambda: ses(O + 1, *[(i * .13, -abs(3 - i) * .7, N("arp", m, 1.8, .45, i)) for i, m in enumerate(("D4", "F#4", "A4", "D5", "F#5"))], (.6, -7, N("titresim", "A4", 1.4, .35)), oda=.45, down=.9), lambda: ses(O + 1, *[(i * .13, -abs(3 - i) * .7, N("arp", m, 1.8, .45, i)) for i, m in enumerate(("G3", "B3", "D4", "A4", "D5"))], (.6, -7, N("titresim", "D5", 1.4, .35)), oda=.45, down=.9))
ad("mektup", lambda: ses(O - 1, (0, 0, K(630019, hi=6000, cut=.6, down=.2)), (.4, -3, N("cancubuk", "A5", 1.3, .35)), (.62, -4, N("cancubuk", "F#5", 1.5, .35)), oda=.35, down=.6))
ad("kap", lambda: ses(O - 1, (0, 0, K("impactPlate_medium_001", sp=.8, hi=2600, cut=.3)), (.42, -1, damla(320, .11, 2.2)), (.44, -6, N("takoz", -7, .1, .4, 0, 2200)), (.75, -5, K(630019, hi=5000, cut=.7, down=.25)), (1.25, -5, N("kalimba", "A4", 1., .35)), (1.45, -5, N("kalimba", "F#5", 1.3, .35)), oda=.35, down=.6))      # a jar of the old Keeper: the stopper, the note
ad("acildi", lambda: ses(O - 1, (0, -6, K("bookFlip3", hi=5000, cut=.5)), *[(.15 + i * .1, -4 + i, N("arp", m, 1.4, .4, i)) for i, m in enumerate(("E4", "A4", "B4", "E5"))], oda=.4, down=.7))
ad("mevsim", lambda: ses(O, (0, -2, N("caki", 0, 2.4, .3, 1, 6000)), (.5, 0, N("titresim", "D4", 2.2, .4)), (.8, -2, N("titresim", "A4", 2.2, .4)), (1.2, -4, N("cancubuk", "F#5", 2., .35)), oda=.55, down=1.2))
ad("konuk", lambda: ses(O, (0, 0, N("boru", "D4", .7, .4)), (.75, 0, N("boru", "A4", 1.6, .42)), (1.2, -9, N("deniz", 0, 1.6, .4, hi=2500)), oda=.6, down=1.))
ad("senlik", lambda: ses(O + 1, (0, 0, N("davul", 0, .5, .5, 0, 900)), (.3, -3, N("davul", 0, .4, .4, 1, 900)), (.45, -3, N("davul", 0, .4, .4, 2, 900)), (.6, 1, N("davul", 0, .8, .55, 3, 900)), (.6, -6, N("cingirak", 0, .7, .4)), (.62, -4, N("arp", "D4", 1.5, .45)), (.68, -4, N("arp", "A4", 1.5, .45)), (.74, -4, N("arp", "D5", 1.6, .45)), oda=.4, down=.8))

# ---------------------------------------------------------------- things that sound, by the voice of their blueprint, on d'' (the game moves them to a note of their own; fourths, fifths and octaves only, so that every one of the five notes stays in the key of the music)
C, D5 = -24, 74
def can(strike, g=0):      # a clapper in the wind: one tone, then its neighbours
    for swing in (((0, 0, 0), (.21, -3, 7), (.5, -2, 12), (.93, -5, 5), (1.1, -4, 0)), ((0, -2, 12), (.3, 0, 7), (.47, -4, 0), (1.02, -3, 5))):
        yield lambda swing=swing: ses(C + g, *[(t + dt, q + dq, y) for i, (t, q, d) in enumerate(swing) for dt, dq, y in strike(D5 + d, i)], oda=.45, down=1.2)
ad("cal_can_maden", *can(lambda m, i: [(0, 0, N("cancubuk", m, 2.4, .34, i)), (0, -9, N("metal", m + 12, 1.6, .3, i))]))
ad("cal_can_cam", *can(lambda m, i: [(0, 0, N("metal", m, 1.2, .3, i, 5000)), (0, -10, K(f"impactGlass_light_00{i % 5}", lo=900, hi=7000, cut=.1))], -2))
ad("cal_can_tas", *can(lambda m, i: [(0, 0, N("balafon", m - 12, .7, .35, i)), (0, -6, N("takoz", m - 78, .1, .3, i, 3500))], -2))
ad("cal_can_ahsap", *can(lambda m, i: [(0, 0, N("marimba", m - 12, .5, .35, i)), (0, -5, N("kutuk", (m - 78) / 2, .15, .3, i, 2500))], -2))
ad("cal_davul", lambda: ses(C, (0, 0, N("tef", 0, .8, .5, 0, 2200)), (.3, -4, N("tef", 0, .5, .4, 1, 2200)), (.45, -2, N("tef", 0, .9, .45, 2, 2200)), oda=.3, down=.4), lambda: ses(C, (0, 0, N("tef", 0, .8, .5, 1, 2200)), (.45, -4, N("tef", 0, .5, .4, 2, 2200)), oda=.3, down=.4))
ad("cal_kaval", lambda: ses(C - 2, (0, 0, N("incekaval", D5, .5, .4)), (.52, -1, N("incekaval", D5 + 5, .3, .4)), (.84, 0, N("incekaval", D5, 1.2, .4)), oda=.5, down=.7), lambda: ses(C - 2, (0, 0, N("incekaval", D5 + 7, .7, .4)), (.74, -1, N("incekaval", D5, 1.3, .4)), oda=.5, down=.7))
ad("cal_tel", *[lambda ds=ds: ses(C - 1, *[(i * .07, -i, N("ince", D5 - 12 + d, 1.8, .45, i)) for i, d in enumerate(ds)], oda=.35, down=.8) for ds in ((0, 7, 12), (12, 7, 0, 5))])
ad("cal_kutu", *[lambda ds=ds: ses(C - 2, *[(i * .27, -i * .5, N("dilli", D5 + d, .8, .4, i, 7000)) for i, d in enumerate(ds)], oda=.35, down=.8) for ds in ((7, 12, 5, 0, 7, 0), (0, 5, 7, 12, 7))])
ad("cal_cingirak", *[lambda i=i: ses(C - 3, (0, 0, N("cingirak", 0, .5, .35, i)), (.28, -4, N("cingirak", 0, .6, .3, i + 1)), (0, -8, N("metal", D5 + 12, .8, .3, i)), oda=.3, down=.5) for i in (0, 2)])
ad("cal_su", *[lambda k=k: ses(C - 3, (0, -7, baloncuk(1.4, 5, 380, 900, 70 + k, .09)), (.2, 0, N("cam", D5, 1.6, .35)), (.9, -4, N("cam", D5 + 7 - 12 * (k % 2), 1.6, .3)), oda=.5, down=1.) for k in (0, 1)])

# ---------------------------------------------------------------- work, heard when the camera is near
I = -25
ad("is_ors", lambda: ses(I, (0, 0, ors(0)), (.62, -4, ors(1)), (1.24, 0, ors(2)), (1.86, -5, ors(3)), oda=.2), lambda: ses(I, (0, 0, ors(3, .78)), (.31, -9, ors(1, .84)), (.62, 0, ors(4, .78)), (.93, -9, ors(0, .84)), (1.24, -1, ors(2, .78)), oda=.2), lambda: ses(I, (0, 0, ors(4)), (.7, -2, ors(2)), oda=.2))
ad("is_ates", *[lambda a=a: ses(I - 1, (0, 0, K(761354, a, a + 4, lo=250, hi=7500, up=.6, down=1.4, trim=False)), (0, -5, nefes(4, 60, 420, .9, 1.8, seed=int(a)))) for a in (12, 19)])
ad("is_cam", lambda: ses(I - 1, (0, -2, nefes(1.7, 300, 1900, .3, .8, (450, 3600), 41)), (1.5, 0, N("cancubuk", "B5", 1.2, .3)), (1.9, -4, N("cancubuk", "E6", 1.2, .3)), (1.48, -9, K("impactGlass_light_002", lo=900, hi=7000, cut=.12)), oda=.3), lambda: ses(I - 1, (0, -2, nefes(1.5, 300, 1900, .3, .8, (450, 3600), 42)), (1.4, 0, N("cancubuk", "A5", 1.2, .3)), (1.38, -9, K("impactGlass_light_004", lo=900, hi=7000, cut=.12)), oda=.3))
ad("is_firca", lambda: ses(I - 2, (0, 0, K(487815, .3, 2.6, lo=400, hi=5500, up=.15, down=.4, trim=False))), lambda: ses(I - 2, (0, 0, K(487815, 2.6, 5.4, lo=400, hi=5500, up=.15, down=.4, trim=False))))
ad("is_kagit", *[lambda a=a, b=b: ses(I - 2, (0, 0, K(a, hi=5500, cut=.8, down=.3)), (1.1, -3, K(b, hi=5500, cut=.6, down=.2))) for a, b in ((749880, "bookFlip1"), (856497, "bookFlip3"))])
ad("is_yaprak", *[lambda i=i: ses(I - 2, *[(j * .55, -1.5 * (j % 2), K(f"footstep_grass_00{(i + j) % 5}", sp=1.25, lo=500, hi=6500, up=.05, down=.15)) for j in range(4)]) for i in (0, 2)])
ad("is_su", lambda: ses(I - 2, (0, 0, K(518475, 1.4, 4.4, lo=250, hi=4800, up=.2, down=.8, trim=False)), (1.2, -6, baloncuk(1.6, 6, 450, 1300, 51, .06))), lambda: ses(I - 2, (0, 0, K(518475, 4.6, 8., lo=250, hi=4800, up=.2, down=.8, trim=False)), (1.2, -6, baloncuk(1.9, 6, 450, 1300, 52, .06))))
ad("is_testere", *[lambda a=a: ses(I - 2, (0, 0, K(760611, a, a + 2.9, lo=200, hi=4800, up=.1, down=.4, trim=False)), oda=.2) for a in (3, 9, 16)], lambda: ses(I - 1, *[(t, g, K(s, hi=3000, cut=.3)) for t, g, s in ((0, 0, 204946), (.5, -1, 154465), (1., 0, 204946), (1.5, -2, 154465))], oda=.2))
ad("is_tezgah", *[lambda a=a: ses(I - 1, (0, 0, K(582994, a, a + 3.4, lo=150, hi=4500, up=.1, down=.4, trim=False)), oda=.16) for a in (3.1, 8.3, 13.6)])
ad("is_havan", *[lambda a=a: ses(I - 2, (0, 0, K(316688, a, a + 3., lo=150, hi=4500, up=.2, down=.5, trim=False)), oda=.16) for a in (24, 31)])
ad("is_tas", *[lambda a=a, b=b: ses(I - 1, (0, 0, K(841053, a, b, sp=.9, lo=120, hi=5000, down=.3)), oda=.25) for a, b in ((.1, 2.45), (3.05, 5.4), (24.9, 27.6))])
ad("is_camur", *[lambda a=a: ses(I - 2, (0, 0, K(612769, a, a + 2.6, sp=.9, lo=80, hi=2600, up=.1, down=.4)), (.5, -6, K(442772, sp=.66, hi=2000, cut=.5, down=.2)), (1.5, -7, K(442772, sp=.6, hi=1900, cut=.5, down=.2))) for a in (20.5, 26)])
ad("is_kazma", *[lambda i=i: ses(I, (0, 0, K(f"impactMining_00{i}", sp=.85, hi=4200)), (.85, -2, K(f"impactMining_00{(i + 2) % 5}", sp=.88, hi=4200)), (1.7, -1, K(f"impactMining_00{(i + 3) % 5}", sp=.84, hi=4200)), (1.85, -9, K(567249, lo=200, hi=3500, cut=.8, down=.4)), oda=.35) for i in (0, 1)])
ad("is_balta", *[lambda s=s: ses(I, (0, 0, K(s, sp=.78, hi=2800, cut=.4)), (.95, -1, K(s, sp=.74, hi=2800, cut=.4)), (1.9, 0, K(s, sp=.77, hi=2800, cut=.4)), (2., -9, K(452570, lo=300, hi=5000, cut=.6, down=.3)), oda=.35) for s in (204946, 154465)])
ad("is_davul", lambda: ses(I + 1, *[(i * .24, g, N("davul" if i % 4 == 0 else "tef", 0, .5, .45, i, 1800)) for i, g in enumerate((0, -60, -7, -5, -1, -60, -5, -7, 0)) if g > -50], oda=.35), lambda: ses(I + 1, *[(i * .3, g, N("davul" if i % 3 == 0 else "tef", 0, .5, .45, i, 1800)) for i, g in enumerate((0, -6, -6, -1, -6, -5, 0))], oda=.35))
ad("is_can", *[lambda ns=ns: ses(I - 1, *[(t, g, N("cancubuk", m, 2.4, .32, i)) for i, (t, g, m) in enumerate(ns)], oda=.5, down=1.2) for ns in (((0, 0, "D5"), (.7, -3, "A5"), (1.6, -2, "F#5")), ((0, 0, "E5"), (.9, -2, "B5")), ((0, -1, "A5"), (.4, 0, "D6"), (1.5, -3, "E5"), (2.1, -4, "A5")))])
ad("is_degirmen", *[lambda a=a: ses(I - 2, (0, 0, K(148292, a, a + 6, sp=.85, lo=90, hi=3200, up=1.4, down=2., trim=False)), oda=.1) for a in (4, 13, 21)])
ad("is_keci", lambda: ses(I - 2, (0, 0, K(140039, 30, 35, lo=450, hi=6000, up=.5, down=1.2, trim=False)), oda=.2), lambda: ses(I - 2, (0, 0, K(140039, 62, 66.5, lo=450, hi=6000, up=.5, down=1.2, trim=False)), oda=.2))
ad("is_org", lambda: ses(I - 1, (0, 0, N("org", "D4", 3.4, .4)), (.5, -2, N("org", "A4", 3., .4)), (1.2, -4, N("org", "E5", 2.4, .35)), (0, -14, nefes(4., 500, 2500, 1., 2., seed=61)), oda=.6, down=1.6), lambda: ses(I - 1, (0, 0, N("org", "G4", 3.4, .4)), (.6, -2, N("org", "D5", 3., .4)), (1.4, -4, N("org", "B4", 2.4, .35)), (0, -14, nefes(4., 500, 2500, 1., 2., seed=62)), oda=.6, down=1.6))
ad("is_kap", *[lambda i=i: ses(I - 2, (0, 0, K(f"impactPlate_light_00{i}", lo=300, hi=5500)), (.35, -3, K(f"impactPlate_light_00{(i + 2) % 5}", lo=300, hi=5500)), (.9, -5, K(f"impactGlass_light_00{i}", lo=500, hi=6000, cut=.3)), oda=.25) for i in (0, 1, 3)])
ad("hayvan_karga", lambda: ses(I - 4, (0, 0, K(536732, lo=400, hi=4500, cut=1.4, down=.3)), oda=.5), lambda: ses(I - 4, (0, 0, K(536732, sp=.93, lo=400, hi=4500, cut=1.4, down=.3)), oda=.5))
ad("hayvan_marti", lambda: ses(I - 5, (0, 0, K(73497, lo=600, hi=6000, down=.3)), oda=.6), lambda: ses(I - 5, (0, 0, K(263786, sp=.95, lo=600, hi=6000)), (.62, -3, K(263786, sp=.9, lo=600, hi=6000)), oda=.6))
ad("hayvan_baykus", lambda: ses(I - 6, (0, 0, K(745208, 0, 5, lo=300, hi=2600, cut=2.1, down=.7)), oda=.6))

# ---------------------------------------------------------------- calling (docs/CALLING.md): four crafts, no gusts of a film. Every breath has its note of the theme: fire a, water b, stone f sharp, wind e
G = -25
bez = lambda i, sp=.8, hi=3600, **k: K(f"cloth{i}", sp=sp, hi=hi, **k)
surt = lambda a, d=.5, hi=1700, sp=.75: K(316688, a, a + d * sp, sp=sp, lo=90, hi=hi, up=.1, down=.18, trim=False)                       # stone on ground, one edge at a time
otur = lambda i, sp=.8: ses(0, (0, 0, K(f"impactSoft_heavy_00{i % 5}", sp=sp, hi=900, lo=75)), (.01, -5, K(f"impactMining_00{i % 5}", sp=.55, lo=160, hi=1300, cut=.3)), oda=0)      # and sits down
islak = lambda a, d, hi=4200, lo=280, up=.15: K(518475, a, a + d, lo=lo, hi=hi, up=up, down=d * .5, trim=False)                                       # wet cloth, a net hauled in
tislama = lambda d, a=14.4: K(872946, a, a + d, lo=600, hi=5200, up=.12, down=d * .7, trim=False)                                                   # a damp rag on hot glass
def tut(level, sec, *layers, oda=.05, melt=1.2):
    """What can be held: goes round without a seam."""
    global _ir
    if _ir is None: _ir = hall(.9, seed=11, dark=1.3)
    n, k = int(sec * SR), int(melt * SR); x = np.zeros(n + k)
    for t, g, y in layers: i = int(t * SR); y = y[:n + k - i]; x[i:i + len(y)] += y * 10 ** (g / 20)
    x = x + oda * fftconvolve(x, _ir.mean(1))[:n + k] * 1.6; r = np.sqrt(np.linspace(0, 1, k)); x[:k] = x[:k] * r + x[n:] * r[::-1]; x = x[:n]
    return soft(x * 10 ** ((level - loud(x)) / 20), .84)
ad("cagri_kor_bas", *[lambda k=k: ses(G, (0, -2, nefes(1.3, 180, 800, .5, .6, (300, 1500), 101 + k)), (.35, -7, ates(26 + 9 * k, 27.4 + 9 * k, hi=4200, lo=300)), (.5, 0, N("titrek", "A3", 1.5, .4, k)), (.55, -7, N("cam", "A4", 1.6, .3)), oda=.3, down=.6) for k in (0, 1)])
ad("cagri_kor_tut", lambda: tut(G - 5, 9, (0, -9, nefes(10.2, 110, 420, 0, 0, (140, 520), 103)), (0, 0, K(761354, 30, 40.2, lo=260, hi=4200, up=0, down=0, trim=False)), (.2, -5, baloncuk(9.4, 1.7, 110, 240, 104, .24)), (1.4, -10, N("cam", "A4", 5.4, .3))))
ad("cagri_kor_son", *[lambda k=k: ses(G, (0, -5, tislama(.9, 14.4 + 2 * k)), (.12, 0, N("kalimba", "A4", 1.1, .35, k)), (.3, -9, N("metal", "A5", 1.3, .25, k)), (.05, -8, baloncuk(.5, 5, 110, 220, 105 + k, .16)), oda=.35, down=.6) for k in (0, 1)])
ad("cagri_akar_bas", *[lambda k=k: ses(G, (0, 0, islak(1.6 + 3.2 * k, 1.3)), (.25, -5, baloncuk(1.1, 13, 340, 950, 111 + k, .08)), (.5, -1, N("cancubuk", "B4", 1.6, .32, k)), oda=.3, down=.6) for k in (0, 1)])
ad("cagri_akar_tut", lambda: tut(G - 5, 9, (0, 0, K(639128, 20, 30.2, lo=260, hi=4200, up=0, down=0, trim=False)), (0, -4, baloncuk(9.8, 9, 330, 1050, 113, .08)), *[(.3 + 2.25 * i, -4, islak(1.4 + 1.5 * i, 1.4, up=.4)) for i in range(4)], (1.6, -11, N("cam", "B4", 5., .3))))
ad("cagri_akar_son", *[lambda k=k: ses(G, (0, 0, baloncuk(.55, 30, 520, 1700, 114 + k, .05)), (.3, -5, baloncuk(.7, 11, 420, 1300, 116 + k, .06)), (.04, -7, K("impactSoft_medium_002", sp=.8, hi=900)), (.18, -1, N("cancubuk", "B4", 1.5, .3, k)), (.62, -9, N("cancubuk", "B5", 1.3, .25, k)), oda=.35, down=.6) for k in (0, 1)])
ad("cagri_kaya_bas", *[lambda k=k: ses(G, (0, -2, N("kutuk", -6, .2, .4, k, 1500)), (.3, -3, N("kutuk", -6, .2, .4, k + 1, 1500)), (1., 0, surt(8.6 + 6 * k, .8)), (1.02, -3, N("marimba", "F#3", 1.2, .4, k)), (1.02, -8, N("balafon", "F#4", .8, .3, k)), oda=.3, down=.5) for k in (0, 1)])
def yuru(n, beat, seed):   # knock, wait, listen: it comes on two edges
    r = np.random.default_rng(seed)
    for i in range(n):
        t = i * beat + r.uniform(0, .05); yield t, -1 - 2 * (i % 2) - r.uniform(0, 1.5), surt([8.4, 13.1, 20.8, 24.6, 31.][i % 5], beat * .75); yield t + beat * .62, -1 - 2.5 * (i % 2) - r.uniform(0, 1.5), otur(i, .74 + .1 * (i % 2))
ad("cagri_kaya_tut", lambda: tut(G - 4, 9, *yuru(10, .9, 121), oda=.09, melt=.6))
ad("cagri_kaya_son", *[lambda k=k: ses(G + 1, (0, -4, surt(20.6 + 4 * k, .5)), (.36, 0, otur(k + 1, .7)), (.42, -11, K(567249, lo=250, hi=2600, cut=.8, down=.5)), (.38, -4, N("marimba", "F#3", 1.3, .35, k)), (.9, -12, otur(k + 2, .95)), oda=.3, down=.5) for k in (0, 1)])
ad("cagri_esin_bas", *[lambda k=k: ses(G - 1, (0, 0, bez(4 - k, .72)), (.05, -6, nefes(1.4, 320, 1400, .5, .7, (420, 2000), 131 + k)), (.45, -4, bez(1 + k, .9)), (.3, -4, N("okarina", "E5", 1., .3, k, 5000)), oda=.35, down=.6) for k in (0, 1)])
def carsaf(sec, seed):     # washing on the line
    r = np.random.default_rng(seed); t = .1
    while t < sec: yield t, -r.uniform(0, 8), bez(r.integers(1, 5), r.uniform(.62, 1.), r.uniform(2200, 4200)); t += r.uniform(.28, 1.1)
ad("cagri_esin_tut", lambda: tut(G - 6, 9, (0, -13, nefes(10.2, 260, 1100, 0, 0, (330, 1500), 133)), (0, -14, K(160469, 30, 40.2, lo=200, hi=2200, up=0, down=0, trim=False)), *carsaf(8.6, 134), (1.8, -10, N("okarina", "E5", 1.8, .25, 0, 4000)), (5.2, -13, N("okarina", "B4", 1.8, .25, 1, 4000))))
ad("cagri_esin_son", *[lambda k=k: ses(G - 1, (0, 0, bez(2 + k, .66, 3000)), (.35, -6, bez(1 + 2 * k, .6, 2400)), (0, -8, nefes(1.2, 380, 1600, .1, 1., (240, 900), 135 + k)), (.2, -5, N("okarina", "E5", .5, .28, k, 5000)), (.72, -7, N("metal", "E6", 1.5, .25, k)), oda=.4, down=.7) for k in (0, 1)])

# Two that met: both notes, and what comes of it.
U = -24
ad("birlik_buhar", lambda: ses(U, (0, -3, tislama(1.9)), (.3, -5, baloncuk(2.2, 8, 160, 420, 141, .13)), (.1, -1, N("titrek", "A3", 2.2, .4)), (.55, 0, N("cancubuk", "B4", 2.4, .35)), (1.1, -6, N("cam", "A4", 2., .3)), (.7, -9, nefes(2.6, 500, 2200, .9, 1.5, (350, 1300), 142)), oda=.5, down=1.2))
ad("birlik_kortasi", lambda: ses(U, (0, -3, otur(1, .7)), (.25, -7, ates(31, 33.6, hi=2600, lo=120)), (.02, -1, N("marimba", "F#3", 1.8, .42)), (.6, 0, N("titrek", "A3", 2.4, .42)), (.6, -7, N("titresim", "F#4", 2.2, .35)), (1.2, -10, K("impactPlate_heavy_002", sp=.6, hi=1100)), (0, -9, nefes(3., 60, 300, 1., 1.6, (80, 420), 143)), oda=.45, down=1.2))
ad("birlik_kivilcim", lambda: ses(U, (0, -6, ates(44, 45.8, hi=6500, lo=600)), *[(.12 * i + .05 * (i % 2), -abs(3 - i) * .8, N("kalimba", m, 1.3, .36, i)) for i, m in enumerate(("A4", "E5", "A5", "B5", "E6"))], (.62, -8, N("metal", "E6", 1.8, .25)), (.9, -11, N("metal", "A6", 1.6, .22)), (.2, -9, bez(3, .9)), oda=.5, down=1.1))
ad("birlik_bereket", lambda: ses(U, (0, -4, islak(4.7, 1.2)), (.15, -7, baloncuk(1.2, 10, 420, 1100, 145, .07)), *[(.35 + .24 * i, -i * .4, N("marimba" if i % 2 else "cancubuk", m, 1.6, .36, i)) for i, m in enumerate(("B3", "F#4", "B4", "D5", "F#5"))], *[(.5 + .5 * i, -9, K(f"footstep_grass_00{i}", sp=1.2, lo=400, hi=5000, up=.05, down=.15)) for i in range(4)], oda=.45, down=1.2))
ad("birlik_sis", lambda: ses(U - 2, (0, -5, nefes(4.2, 420, 1700, 1.6, 2., (300, 1100), 147)), (.2, 0, N("cam", "B4", 3., .3)), (1., -3, N("okarina", "E5", 2.2, .25, 0, 4000)), (1.3, -8, N("cam", "F#5", 2.2, .28)), (.6, -13, baloncuk(2.8, 3, 700, 1500, 148, .07)), oda=.7, down=1.6))
ad("birlik_yanki", lambda: ses(U, *[(t + d, g, y) for i, (t, g) in enumerate(((0, 0), (1.05, -8), (2., -15), (2.85, -21))) for d, y in ((0, N("marimba", "F#4", .9, .42 - .06 * i, i, 5000 - 1100 * i)), (.24, N("incekaval", "E5", .34, .36, i, 5000 - 1100 * i)))], (.0, -6, N("kutuk", -4, .2, .4, 0, 1800)), oda=.75, down=1.6))
ad("birlik_dort", lambda: ses(U + 1, (0, 0, N("titrek", "A3", 5., .45)), (.8, 0, N("cancubuk", "B4", 4., .4)), (1.6, 0, N("marimba", "F#3", 2.6, .45)), (1.62, -7, N("titresim", "F#4", 3.6, .35)), (2.4, -2, N("okarina", "E5", 1.7, .35)), (3.3, -5, N("arp", "D3", 3., .4)), (3.36, -6, N("arp", "A3", 3., .4)), (3.42, -6, N("arp", "F#4", 3., .4)), (0, -11, ates(12, 17.5, hi=2600, lo=200)), (1.4, -10, baloncuk(4.6, 6, 150, 380, 149, .14)), oda=.6, down=2.))      # and the kettle begins to sing

# The old neighbors: one feels them more than one hears them. Breathing, standing up, one step.
E_ = -26
def kay(who, m, frm, to, dur, vel=.4, hi=900, fall=.3):      # a tone that begins and ends beside itself
    x = N(who, m, dur, vel, hi=hi, fall=fall); n = len(x); t = np.linspace(0, 1, n); r = 2 ** (np.interp(t, (0, .25, .6, 1), (frm, 0, 0, to)) / 12)
    return np.interp(np.cumsum(r), np.arange(n), x, right=0)
gurul = lambda t, g, i=0, hi=300: (t, g, N("gurdavul", -5, .9, .35, i, hi * 1.6))
ad("eski_kor_nefes", *[lambda k=k: ses(E_ - 4, (0, -2, nefes(2.8, 70, 260, 1.2, 1., (100, 420), 151 + k)), (3.1, 0, nefes(3.6, 100, 460, .8, 2.4, (60, 220), 153 + k)), (0, -9, ates(70 + 8 * k, 76.4 + 8 * k, hi=900, lo=70)), *[(t, -13 - 2 * i, K("impactTin_medium_001", sp=.9 + .12 * i, lo=500, hi=2600, cut=.08)) for i, t in enumerate((2.9, 3.35, 4.6))], oda=.12, down=.6) for k in (0, 1)])
ad("eski_kor_kalk", lambda: ses(E_, *[(.35 * i, -5 + i % 3, K(567249, .1 * i, sp=.55, lo=70, hi=1500, cut=1.1, up=.15, down=.6)) for i in range(6)], gurul(1.1, -1), gurul(2., 0, 1), *[(t, g, kay("fagot", m, -2, d, l, .4, fall=f)) for t, g, m, d, l, f in ((3.1, 1, "A2", -2, .16, .07), (3.46, 1, "A2", -2, .16, .07), (3.86, 3, "D3", -5, .6, .25))], (2.2, -8, nefes(2.6, 90, 400, 1., 1.4, (60, 240), 155)), oda=.4, down=1.))      # she says what a hen says, only from further down
ad("eski_kor_adim", *[lambda k=k: ses(E_ - 1, gurul(0, 0, k, 260), (.02, -4, K(f"impactPlate_heavy_00{k}", sp=.5, hi=700)), (.1, -9, K(567249, lo=120, hi=1700, sp=.7, cut=.7, down=.4)), oda=.25, down=.5) for k in (0, 1)])
ad("eski_akar_nefes", *[lambda k=k: ses(E_ - 5, (0, -5, nefes(3., 230, 700, 1.4, 1., (300, 900), 161 + k)), (3.3, -4, nefes(3.6, 280, 850, .9, 2.4, (180, 520), 163 + k)), (1.8 + k, -8, K(342546, sp=.42, lo=120, hi=1400, cut=1.6, up=.2, down=.9)), (3.2, -8, N("cam", "B3" if k else "F#4", 2.4, .25)), *[(5. + .7 * i, -11, damla(900 - 160 * i, .12)) for i in range(2)], oda=.45, down=.8) for k in (0, 1)])
ad("eski_akar_kalk", lambda: ses(E_, (0, -2, K(262635, sp=.45, lo=80, hi=2200, cut=3.2, down=1.2)), (.9, 0, K(342546, sp=.5, lo=80, hi=2200, cut=4., down=1.4)), (1.5, -5, K(639128, 6, 10.5, lo=300, hi=3600, up=.7, down=3., trim=False)), (1.7, -4, baloncuk(3.2, 12, 330, 1100, 165, .1)), (2.2, -8, bez(4, .42, 1500)), (3.1, -9, bez(2, .4, 1400)), (1.4, -4, N("titresim", "B3", 2.8, .35)), (2.6, -4, N("titresim", "F#4", 2.6, .35)), gurul(.8, -7), oda=.6, down=1.6))
ad("eski_akar_adim", *[lambda k=k: ses(E_ - 1, (0, -2, damla(150 + 20 * k, .55, 1.6)), (.05, -4, K(235779, .2, 1.4, sp=.5, lo=120, hi=1500, up=.1, down=1.4)), *[(.45 + .95 * i, -3 - 6 * i, N("cancubuk", "B4", 1.8, .3, i + k, 6000 - 1500 * i)) for i in range(3)], gurul(0, -9, k), oda=.7, down=1.6) for k in (0, 1)])      # and the water rings all the way to the quay
ad("eski_kaya_nefes", *[lambda k=k: ses(E_ - 4, (0, -2, nefes(3., 60, 230, 1.4, 1., (80, 340), 171 + k)), (3.3, 0, nefes(3.9, 130, 620, .35, 3., (60, 200), 173 + k)), (1. + k, -15, K(611453, 30 + 9 * k, 34 + 9 * k, lo=2200, hi=8000, up=.8, down=1.5, trim=False)), (4.2, -12, K(567249, .5, lo=300, hi=2200, cut=.5, down=.3)), oda=.15, down=.8) for k in (0, 1)])                      # swallows in the upper terraces
ad("eski_kaya_kalk", lambda: ses(E_, (0, -2, K(521956, sp=.55, lo=60, hi=1500, up=.5, down=1.)), (1.6, -4, K(567250, sp=.5, lo=60, hi=1300, up=.2, down=1.)), gurul(1.2, 0), gurul(2.3, -2, 1), (3.1, 0, kay("boru", "F#2", -3, -4, 2.6, .35, 700, .8)), (3.1, -9, kay("cello", "F#2", -3, -4, 2.6, .35, 900, .8)), (1.5, -9, K("cloth3", sp=.4, hi=1200)), oda=.5, down=1.4))
ad("eski_kaya_adim", *[lambda k=k: ses(E_, gurul(0, 0, k, 240), (.01, -3, otur(k, .5)), (.12, -11, K(567249, .3 * k, lo=160, hi=1500, sp=.75, cut=.6, down=.4)), oda=.22, down=.5) for k in (0, 1)])
ad("eski_esin_nefes", *[lambda k=k: ses(E_ - 6, (0, 0, nefes(7., 150, 560, 3., 3.6, (210, 800), 181 + k)), (1.6, -9, N("yaysaz", "E4" if k else "B4", 3., .2, k, 2200)), oda=.6, down=1.6) for k in (0, 1)])
ad("eski_esin_kalk", lambda: ses(E_ - 1, (0, -1, nefes(5.6, 110, 420, 2.4, 2.8, (200, 900), 183)), (.8, -9, bez(4, .38, 1300)), (2.6, -10, bez(2, .36, 1200)), (1.2, -3, N("yaysaz", "E4", 3.2, .28, 0, 2600)), (2., -4, N("yaysaz", "B4", 2.8, .28, 1, 2600)), (2.9, -6, N("okarina", "E5", 1.9, .22, 0, 3200)), (.4, -13, N("hisir", 0, .8, .3)), oda=.7, down=2.))
ad("eski_esin_adim", *[lambda k=k: ses(E_ - 5, (0, 0, nefes(2.2, 90, 380, .9, 1.2, (60, 240), 185 + k)), (.25, -8, bez(3 + k, .38, 1100)), oda=.35, down=.7) for k in (0, 1)])      # one beat of its wings

# ---------------------------------------------------------------- places, going round without a seam; as loud as they are when one stands in them
ad("yer_deniz", lambda: yer(-27, (8, 0, 578524, 70, 7000, .92), sec=80))
ad("yer_ruzgar", lambda: yer(-27, (8, 0, 160469, 130, 2500, 1), (0, -4, 165526, 170, 3000, 1), sec=64))
ad("yer_kuslar", lambda: yer(-30, (4, 0, 611453, 1100, 9000, .94), (0, -3, 815552, 1400, 7500, .97), sec=64))
ad("yer_cayir", lambda: yer(-33, (2, 0, 529573, 2500, 11000, .9), (2, -4, 639459, 180, 2500, 1), sec=56))
ad("yer_gece", lambda: yer(-34, (3, 0, 746366, 2400, 7000, .85), (12, -6, 704381, 1500, 6000, .9), sec=48))
ad("yer_kaynarca", lambda: yer(-29, (1, 0, 828971, 90, 900, .55), (1, -5, 574869, 120, 2200, .8), sec=44))
ad("yer_dere", lambda: yer(-29, (3, 0, 639128, 220, 6000, .95), sec=56))
ad("yer_yagmur", lambda: yer(-28, (45, 0, 874301, 220, 9000, .96), sec=64))
ad("yer_kar", lambda: yer(-34, (36, 0, 473815, 140, 1500, .9), sec=48))
ad("yer_carsi", lambda: yer(-30, (2, 0, 704777, 160, 2200, .94), (10, -1, 704777, 160, 2200, -.97), sec=56))      # one half runs backwards: a murmur nobody can listen in to
ad("yer_ocak", lambda: yer(-29, (2, 0, 453784, 110, 8000, .95), sec=48))

if __name__ == "__main__":
    who = json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "kaynak.json")))
    out, table = sys.argv[1], sys.argv[1] == "kaynak"
    if not table: os.makedirs(out, exist_ok=True)
    for name in sys.argv[2:] or S:
        for i, make in enumerate(S[name]):
            x = make(); assert np.isfinite(x).all() and .005 < np.abs(x).max() < .9, name
            if not table: write(f"{out}/{name}{f'-{i + 1}' if i else ''}.wav", x); print(f"{name:16s}{i + 1}  {len(x) / SR:5.1f} s  peak {np.abs(x).max():.2f}", flush=True)
    if table:
        print("| Recording | By | Address |\n|---|---|---|")
        for s in sorted((int(s) for s in used if s.isdigit())): print(f"| {who[str(s)][1]} | {who[str(s)][0]} | https://freesound.org/s/{s}/ |")
        print("\nKenney:", ", ".join(sorted({os.path.basename(os.path.dirname(os.path.dirname(glob.glob(f'{KAYIT}/kenney/*/Audio/{s}.ogg')[0]))) for s in used if not s.isdigit()})))
