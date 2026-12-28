"""An orchestra of recorded instruments (VCSL and VSCO 2 CE, both CC0) for the scores in ezgiler.py and the sounds in sesler.py.
Every recording is measured once, so that all of them are in tune with each other at a = 440 Hz. Needs numpy and scipy; the recordings lie in $ORNEK (default ~/sehir/ses/ornek)."""
import glob, json, os, re, sys
import numpy as np
from scipy.io import wavfile
from scipy.signal import butter, fftconvolve, lfilter, resample_poly, sosfilt, sosfiltfilt

SR = 48000
ORNEK = os.path.expanduser(os.environ.get("ORNEK", "~/sehir/ses/ornek"))
V, W = f"{ORNEK}/VCSL", f"{ORNEK}/VSCO-2-CE"
rng = np.random.default_rng(4)

def midi(name):
    m = re.fullmatch(r"([A-G])([#b]?)(-?\d)", name)
    return 12 * (int(m[3]) + 1) + dict(C=0, D=2, E=4, F=5, G=7, A=9, B=11)[m[1]] + {"#": 1, "b": -1, "": 0}[m[2]]
def hz(m): return 440 * 2 ** ((m - 69) / 12)

def read(path):
    """48 kHz, two channels, silence before the sound cut off."""
    import warnings
    with warnings.catch_warnings():
        warnings.simplefilter("ignore"); rate, x = wavfile.read(path)
    x = x.astype(np.float64) / (np.iinfo(x.dtype).max if x.dtype.kind == "i" else 1)
    if x.ndim == 1: x = np.stack([x, x], 1)
    x = x[:, :2]
    if rate != SR: x = resample_poly(x, SR // 100, rate // 100, axis=0)
    loud = np.abs(x).max(1)
    first = np.flatnonzero(loud > loud.max() * .02)[0]
    return x[max(0, first - 96):]

def pitch(x, near):
    """The fundamental near one of the octaves of the note `near`, as a fractional note number."""
    m = x.mean(1); m = m[int(.08 * SR):int(.08 * SR) + int(1.2 * SR)]
    if len(m) < 4096: m = x.mean(1)
    n = 1 << 19; s = np.abs(np.fft.rfft(m * np.hanning(len(m)), n)); f = np.fft.rfftfreq(n, 1 / SR)
    best = None
    for o in range(-3, 4):
        c = near + 12 * o
        if not 20 < c < 112: continue
        def at(h, width=.6):
            a, b = np.searchsorted(f, hz(c - width) * h), np.searchsorted(f, hz(c + width) * h)
            if b >= len(s) or b <= a: return 0, 0
            i = a + int(np.argmax(s[a:b])); return s[i], f[i] / h
        parts = [at(h) for h in range(1, 7)]
        odd = [at(h) for h in (1, 3, 5)]
        score = sum(p for p, _ in parts) / 1 - 1.0 * sum(at(h + .5)[0] for h in range(0, 4)) + .8 * sum(p for p, _ in odd)
        if best is None or score > best[0]: best = (score, c, o)
    # Tuned by all of its partials together, the first weighing most.
    grid = best[1] + np.arange(-.75, .755, .01)
    m = x.mean(1); m = m[int(.05 * SR):int(.75 * SR)]; s = np.abs(np.fft.rfft(m * np.hanning(len(m)), n)); s /= s.max()
    fit = sum(np.sqrt(np.interp(hz(grid) * h, f, s)) / h ** .5 for h in range(1, 9))
    c = float(grid[int(np.argmax(fit))])
    # A second opinion, by its period: who does not agree is not played.
    y = m[:24000] - m[:24000].mean(); r = np.fft.irfft(np.abs(np.fft.rfft(y, 1 << 16)) ** 2); k = 1 if c < 76 else 4 if c < 88 else 8
    lo, hi = int(k * SR / hz(c + .8)), int(k * SR / hz(c - .8)) + 2
    return c, best[2], bool(abs(69 + 12 * np.log2(k * SR / (lo + int(np.argmax(r[lo:hi]))) / 440) - c) < .4)

def band(x, kind, f, order=2): return sosfilt(butter(order, f, kind, fs=SR, output="sos"), x, axis=0)

class Instrument:
    """files: glob patterns. `hold`: the sound can be drawn out as long as wanted. Notes are played by the nearest recording."""
    def __init__(s, name, *files, hold=False, rise=.004, fall=.25, gain=0, low=None, high=None, layers=None, unpitched=False, octave=None):
        s.name, s.hold, s.rise, s.fall, s.gain, s.low, s.high, s.unpitched = name, hold, rise, fall, gain, low, high, unpitched
        s.files, s.made = [], {}
        paths = sorted(p for f in files for p in glob.glob(f)); assert paths, (name, files)
        if unpitched: s.files = [(p, 0, 0) for p in paths]; return
        store = f"{ORNEK}/{name}.json"; known = json.load(open(store)) if os.path.exists(store) else {}
        new = False
        for p in paths:
            b = os.path.basename(p)
            n = re.findall(r"(?:^|_)([A-G][#b]?-?\d)(?=[_.]|$|_)", b) or re.findall(r"([A-G][#b]?\d)", b)
            if not n: continue
            if p not in known: known[p] = pitch(read(p), midi(n[0])); new = True
        if new:
            # The same octave for the whole instrument: what most of its recordings say.
            o = octave if octave is not None else int(np.median([v[1] for v in known.values()]))
            for p in known:
                n = midi((re.findall(r"(?:^|_)([A-G][#b]?-?\d)(?=[_.]|$|_)", os.path.basename(p)) or re.findall(r"([A-G][#b]?\d)", os.path.basename(p)))[0])
                m = n + 12 * o
                got = known[p][0]
                known[p] = (m + (got - m if abs(got - m) < .8 else (got - m + 6) % 12 - 6 if abs((got - m + 6) % 12 - 6) < .8 else 0), o, known[p][2])
            json.dump(known, open(store, "w"))
        sure = {p: v for p, v in known.items() if v[2]}
        if len({round(v[0]) for v in sure.values()}) > .6 * len({round(v[0]) for v in known.values()}): known = sure
        loud = {}
        for p, (m, *_) in known.items():
            if p not in paths: continue
            b = os.path.basename(p).lower()
            l = 0
            for i, marks in enumerate((("pp", "soft", "quiet", "_p", "v1", "vl1", "slow"), ("mp", "med", "v2", "vl2"), ("mf", "v3", "vl3"), ("_f", "loud", "v4", "fast"), ("ff",))):
                if any(re.search(rf"(?:^|_){t.strip('_')}\d?(?=[_.])", b) for t in marks): l = i
            if layers is not None and l not in layers: continue
            s.files.append((p, m, l))
        assert s.files, name
    def raw(s, m, vel, take):
        """The recording for a note, at its pitch; loudness 1 (mean of the loudest 100 ms)."""
        if s.unpitched: near = s.files
        else:
            d = min(abs(f[1] - m) for f in s.files); near = [f for f in s.files if abs(f[1] - m) < d + .4]
            ls = sorted({f[2] for f in near}); want = ls[min(len(ls) - 1, int(vel * len(ls)))]; near = [f for f in near if f[2] == want]
        p, at, _ = near[take % len(near)]
        key = (p, round(m, 2))
        if key not in s.made:
            x = read(p)
            r = 1.0 if s.unpitched else 2 ** ((m - at) / 12)
            if s.unpitched and m: r = 2 ** (m / 12)
            if abs(r - 1) > 1e-4:
                n = int(len(x) / r); pos = np.arange(n) * r; i = pos.astype(int); t = (pos - i)[:, None]
                y = np.pad(band(x, "low", min(20000, 21000 / r)) if r > 1.02 else x, ((1, 3), (0, 0)))
                a, b, c, d = y[i], y[i + 1], y[i + 2], y[i + 3]
                x = b + .5 * t * (c - a + t * (2 * a - 5 * b + 4 * c - d + t * (3 * (b - c) + d - a)))
            if s.low: x = band(x, "high", s.low)
            if s.high: x = band(x, "low", s.high)
            e = np.sqrt(np.convolve((x ** 2).mean(1), np.ones(4800) / 4800, "same").max())
            s.made[key] = x / max(e, 1e-9)
        return s.made[key]
    def note(s, m, dur, vel=.5, take=0, rise=None, fall=None):
        x = s.raw(m, vel, take)
        rise, fall = s.rise if rise is None else rise, s.fall if fall is None else fall
        n = int((dur + fall) * SR)
        if s.hold and n > len(x) * .8:
            # Drawn out: its steady middle again and again, each time blended into itself.
            a, b = int(len(x) * .3), int(len(x) * .78); cross = min(int(.35 * SR), (b - a) // 3)
            parts, mid = [x[:b].copy()], x[a:b]
            ramp = np.sqrt(np.linspace(0, 1, cross))[:, None]
            total = b
            while total < n:
                parts[-1][-cross:] = parts[-1][-cross:] * ramp[::-1] + mid[:cross] * ramp
                parts.append(mid[cross:].copy()); total += len(mid) - cross
            x = np.concatenate(parts)
        x = x[:n].copy()
        r, f = min(int(rise * SR), len(x)), min(int(fall * SR), len(x))
        x[:r] *= np.sin(np.linspace(0, np.pi / 2, r))[:, None] ** 2
        x[len(x) - f:] *= np.cos(np.linspace(0, np.pi / 2, f))[:, None] ** 2
        if s.hold: x *= (.82 + .3 * np.sin(np.pi * np.linspace(.1, .95, len(x))) ** 1.5)[:, None]      # a held tone grows a little and lets go
        return x * 10 ** ((s.gain + 24 * (vel - .7)) / 20)

# ---------------------------------------------------------------- rooms and levels
def hall(seconds, seed=5, dark=1.0, early=.02):
    """A wide soft room: noise that dies away, the high tones first."""
    r = np.random.default_rng(seed); n = int(seconds * 1.25 * SR); t = np.arange(n) / SR
    out = np.zeros((n, 2))
    for lo, hi, k in ((90, 260, .9), (260, 700, 1.0), (700, 1800, .92), (1800, 4200, .62 / dark), (4200, 9000, .36 / dark)):
        w = r.standard_normal((n, 2)); w[:, 1] = .42 * w[:, 0] + .91 * w[:, 1]; w = sosfilt(butter(2, (lo, hi), "band", fs=SR, output="sos"), w, axis=0)
        w /= np.sqrt((w ** 2).mean())
        out += w * (10 ** (-3 * t / (seconds * k)))[:, None] * {90: .5, 260: .72, 700: .85, 1800: .55, 4200: .24}[lo]
    out *= np.minimum(1, t / .045)[:, None] ** .7          # grows for a moment before it falls
    for _ in range(14):
        i = int(r.uniform(.4, 1.6) * early * 4 * SR / 4 + r.uniform(0, .05) * SR); out[i, r.integers(2)] += r.uniform(-1, 1) * 9
    return out / np.sqrt((out ** 2).sum(0)).mean()
def wet(x, ir):
    return np.stack([fftconvolve(x[:, c], ir[:, c]) for c in (0, 1)], 1)

def loudness(x):
    """Integrated loudness in LUFS (ITU-R BS.1770)."""
    b, a = [1.53512485958697, -2.69169618940638, 1.19839281085285], [1, -1.69065929318241, .73248077421585]
    y = lfilter([1, -2, 1], [1, -1.99004745483398, .99007225036621], lfilter(b, a, x, axis=0), axis=0)
    p = (y ** 2).sum(1); c = np.concatenate([[0], np.cumsum(p)]); n, h = int(.4 * SR), int(.1 * SR)
    z = (c[n::h] - c[:-n:h][:len(c[n::h])]) / n
    z = z[z > 10 ** ((-70 + .691) / 10)]
    if not len(z): return -99.
    z = z[z > z.mean() * .1]
    return float(-.691 + 10 * np.log10(z.mean()))
def soft(x, ceiling=.8):
    """Bends what goes over the ceiling instead of cutting it."""
    k = ceiling * .7; a = np.abs(x); over = a > k
    return np.where(over, np.sign(x) * (k + (ceiling - k) * np.tanh((a - k) / (ceiling - k))), x)
def write(path, x):
    x = np.clip(x + rng.uniform(-.5, .5, x.shape) / 32768, -1, 1)
    wavfile.write(path, SR, (x * 32767).astype("<i2"))
