"""Scores written as words: melodies "A4/1.5 B4/.5 | F#4/2", chords "Bm7 G D/F#", and Parca, which plays and mixes them."""
import itertools, re
import numpy as np
from orkestra import SR, band, hall, loudness, midi, soft, wet
from calgilar import calgi

SCALE = [2, 4, 6, 7, 9, 11, 1]                  # everything in the valley is written with the seven tones of D major: bells and signals fit every piece
KINDS = {"": (0, 4, 7), "m": (0, 3, 7), "m7": (0, 3, 7, 10), "m9": (0, 3, 7, 10, 2), "maj7": (0, 4, 7, 11), "maj9": (0, 4, 7, 11, 2), "6": (0, 4, 7, 9), "69": (0, 4, 7, 9, 2),
         "add9": (0, 4, 7, 2), "sus": (0, 5, 7), "sus2": (0, 2, 7), "7sus": (0, 5, 7, 10), "9sus": (0, 5, 7, 10, 2), "7": (0, 4, 7, 10), "5": (0, 7), "m11": (0, 3, 7, 10, 5), "lyd": (0, 4, 7, 6, 11)}
def tone(n): return {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}[n[0]] + n.count("#") - n[1:].count("b")
def chord(word):
    """Tones and bass of a chord."""
    m = re.fullmatch(r"([A-G][#b]?)([a-z0-9]*)(?:/([A-G]#?))?", word); r = tone(m[1])
    pcs = [(r + k) % 12 for k in KINDS[m[2]]]
    return pcs, tone(m[3]) if m[3] else r
def voicing(word, lo, hi, n, before=None):
    """n tones of the chord between lo and hi, near to where the voices were."""
    pcs, _ = chord(word); pool = [m for m in range(lo, hi + 1) if m % 12 in pcs]
    best, least = None, 1e9
    colour = pcs[1:2] + pcs[3:]                 # third, seventh, ninth: what makes the chord
    for c in itertools.combinations(pool, n):
        gaps = [b - a for a, b in zip(c, c[1:])]
        if any(g < 3 or (a < 52 and g < 7) for a, g in zip(c, gaps)): continue
        cost = 3 * sum(p not in [x % 12 for x in c] for p in colour) + 2 * (n - len({x % 12 for x in c})) + .15 * sum(max(0, g - 9) for g in gaps) + 5 * sum(b - a in (1, 13) for a, b in itertools.combinations(c, 2))
        cost += sum(abs(a - b) for a, b in zip(c, before)) * .5 if before else abs(np.mean(c) - (lo + hi) / 2) * .3
        if cost < least: best, least = c, cost
    return list(best or pool[:n])
def melody(text):
    """[(note or notes or None, beats, ornament)]"""
    out = []
    for w in text.replace("|", " ").split():
        n, _, d = w.partition("/"); orn = n[0] if n[0] in "~^" else ""
        n = n.lstrip("~^"); out.append((None if n == "-" else [midi(x) for x in n.split("+")], float(d or 1), orn))
    return out
def beats(text): return sum(d for _, d, _ in melody(text))
def step(m, k):
    """k steps of the scale up or down."""
    tones = [t for t in range(140) if t % 12 in SCALE]
    return tones[tones.index(m) + k]
LEVEL = dict(ezgi=0, es=-5, arp=-6.5, yay=-12, bas=-7.5, vur=-9, renk=-8)     # each part against the melody, in dB of its own loudness

class Parca:
    def __init__(s, bpm, meter=4, room=3.6, dark=1.0, sway=.035, phrase=8, seed=1):
        s.bpm, s.meter, s.room, s.dark, s.sway, s.phrase = bpm, meter, room, dark, sway, phrase * meter
        s.parts, s.rng, s.end, s.slow = {}, np.random.default_rng(seed), 0, []
        s.takes, s.harmony, s.second = {}, [], []
    # ---- time: the beat breathes, a little slower at the end of every phrase
    def clock(s, upto):
        b = np.arange(0, upto + 16, .05); p = (b % s.phrase) / s.phrase
        v = s.bpm * (1 + s.sway * np.sin(np.pi * p) - 1.6 * s.sway * np.clip((p - .86) / .14, 0, 1))
        for a, z, k in s.slow: v *= 1 - (1 - k) * np.clip((b - a) / (z - a), 0, 1)
        return b, np.concatenate([[0], np.cumsum(.05 * 60 / v)[:-1]])
    def put(s, who, at, dur, m, vel, role, pan=0., space=.35, db=0., loose=.012, rise=None, fall=None):
        s.parts.setdefault((who, role, pan, space, db), []).append((at, dur, m, float(np.clip(vel, .05, 1)), loose, rise, fall)); s.end = max(s.end, at + dur)
    # ---- how things are played
    def ez(s, who, bar, text, vel=.55, role="ezgi", up=0, third=None, legato=1.0, **k):
        """A melody from a bar on. Its phrases swell and fall by themselves. third: played so many steps of the scale beside it."""
        t, notes = bar * s.meter, melody(text); total = 0; cuts = []; run = []
        for i, (n, d, o) in enumerate(notes):
            if n is None: 
                if run: cuts.append(run); run = []
            else:
                run.append(i)
                if d >= 3: cuts.append(run); run = []
        if run: cuts.append(run)
        shape = {}
        for c in cuts:
            for j, i in enumerate(c): shape[i] = .82 + .3 * np.sin(np.pi * (j + .6) / (len(c) + .4))
        for i, (n, d, o) in enumerate(notes):
            for x in n or []:
                v = vel * shape[i] * (1.06 if t % s.meter == 0 else .97) * s.rng.uniform(.95, 1.05)
                if o == "~": s.put(who, t - .16, .2, step(x + up, 1), v * .7, role, **k)                 # a quick tone from above
                if o == "^": s.put(who, t - .16, .2, step(x + up, -1), v * .7, role, **k)
                if third: s.second.append((who, t, d, x + up, third, v * .95, role, k)); s.end = max(s.end, t + d)
                else: s.put(who, t, d * legato, x + up, v, role, **k)
            t += d
        return s
    def settle(s):
        """The second voice and the held chords listen to the tune: long tones go where the harmony is, and nobody leans on his neighbour."""
        def under(t): return next((p for a, z, p in reversed(s.harmony) if a - .01 <= t < z), SCALE)
        for who, t, d, x, third, v, role, k in s.second:
            way = 1 if third > 0 else -1; pick = [third] + [third + way * j for j in (1, -1, 2)]
            y = next((step(x, j) for j in pick if step(x, j) % 12 in under(t) and abs(step(x, j) - x) > 2), step(x, third)) if d >= .75 else step(x, third)
            s.put(who, t, d, y, v, role, **k)
        s.second = []
        held = [(a, a + d, m) for (w, r, *_), q in s.parts.items() if r in ("ezgi", "es") and not calgi(w).unpitched for a, d, m, *_ in q if d >= .9]
        pads = [(q, i) for (w, r, *_), q in s.parts.items() if r == "yay" for i in range(len(q))]
        for q, i in pads:
            a, d, m, *rest = q[i]
            near = [y for b, z, y in held if min(z, a + d) - max(a, b) >= .9]; mates = [o[j][2] for o, j in pads if (o is not q or j != i) and o[j] and abs(o[j][0] - a) < .1]
            bad = lambda n: any(abs(n - y) in (1, 13) for y in near)
            if not bad(m): continue
            new = [n for n in range(m - 7, m + 8) if n % 12 in under(a) and not bad(n) and all(abs(n - o) > 2 for o in mates)]
            q[i] = (a, d, min(new, key=lambda n: abs(n - m)), *rest) if new else None
        for key in s.parts: s.parts[key] = [n for n in s.parts[key] if n]

    def yay(s, who, bar, chords, each=1, lo=50, hi=72, n=3, vel=.5, role="yay", swell=0., **k):
        """Held chords; `who` one or several instruments, that share the voices from below. each: bars for one chord."""
        who = [who] if isinstance(who, str) else who; before = None; t = bar * s.meter; names = chords.split()
        for i, c in enumerate(names):
            before = voicing(c, lo, hi, n, before); s.harmony.append((t, t + each * s.meter, chord(c)[0]))
            for j, m in enumerate(before): s.put(who[min(len(who) - 1, j * len(who) // n)], t, each * s.meter + .25, m, vel + swell * i / max(1, len(names) - 1), role, loose=.03, **({"rise": 2.6} | k if not i else k))
            t += each * s.meter
        return s
    def bas(s, who, bar, chords, rhythm="1", each=1, lo=33, vel=.5, role="bas", **k):
        """Bass tones. rhythm: per chord, "1 - 5" with beats as in "1/2 5/1.5"."""
        t = bar * s.meter
        for c in chords.split():
            pcs, b = chord(c); root = lo + (b - lo) % 12; u = t; s.harmony.append((t, t + each * s.meter, pcs))
            for w in rhythm.split():
                f, _, d = w.partition("/"); d = float(d or each * s.meter)
                if f != "-":
                    s.put(who, u, d, {"1": root, "8": root + 12, "5": root + min(((x - b) % 12 for x in pcs if x != b), key=lambda g: abs(g - 7))}[f], vel * (1.05 if u == t else .9) * s.rng.uniform(.94, 1.06), role, **k)
                u += d
            t += each * s.meter
        return s
    def arp(s, who, bar, chords, pattern="0 1 2 3 2 1", beat=.5, each=1, lo=50, hi=76, n=4, vel=.42, role="arp", skip=0., ring=1.6, **k):
        """Broken chords. pattern: which voice from below, - is a rest."""
        t, before, pat = bar * s.meter, None, pattern.split()
        for c in chords.split():
            before = voicing(c, lo, hi, n, before); i, u = 0, 0.; s.harmony.append((t, t + each * s.meter, chord(c)[0]))
            while u < each * s.meter - 1e-6:
                p = pat[i % len(pat)]
                if p != "-" and s.rng.random() >= skip:
                    for q in p.split("+"): s.put(who, t + u, beat * ring, before[int(q) % len(before)] + 12 * (int(q) // len(before)), vel * (1.1 if i % len(pat) == 0 else .92) * s.rng.uniform(.88, 1.1), role, **k)
                i += 1; u += beat
            t += each * s.meter
        return s
    def vur(s, who, bar, pattern, beat=.5, times=1, vel=.5, role="vur", tune=0, **k):
        """A rhythm: X strong, x plain, o soft, . nothing."""
        t = bar * s.meter
        for _ in range(times):
            for c in pattern.replace(" ", ""):
                if c != ".": s.put(who, t, 2, tune, vel * {"X": 1.15, "x": .9, "o": .6}[c] * s.rng.uniform(.9, 1.08), role, **k)
                t += beat
        return s
    def clash(s):
        """Held tones of different players that rub against each other: half a tone apart for a beat or more."""
        s.settle(); n = sorted((a, a + d, m, w) for (w, r, *_), q in s.parts.items() if not calgi(w).unpitched for a, d, m, *_ in q if d >= .75)
        return [(round(a / s.meter, 2), w, m, v, k) for i, (a, z, m, w) in enumerate(n) for b, y, k, v in n[i + 1:i + 60] if b < z and min(z, y) - b >= .9 and abs(m - k) in (1, 13)]
    # ---- the sound of it
    def play(s, loud=-19., tail=7.):
        s.settle(); grid, secs = s.clock(s.end); sec = lambda b: np.interp(b, grid, secs)
        n = int((sec(s.end) + tail) * SR); dry, send = np.zeros((n, 2)), np.zeros((n, 2)); ref = []
        for (who, role, pan, space, db), notes in s.parts.items():
            c = calgi(who); x = np.zeros((n, 2))
            for at, dur, m, vel, loose, rise, fall in sorted(notes, key=lambda z: z[0]):
                t = max(0, sec(at) + s.rng.normal(0, loose)); take = s.takes[who] = s.takes.get(who, -1) + 1
                y = c.note(m, sec(at + dur) - sec(at), vel, take, rise, fall); i = int(t * SR); y = y[:n - i]; x[i:i + len(y)] += y
            x *= 10 ** ((LEVEL[role] + db - 24 - loudness(x)) / 20)
            a = (pan + 1) * np.pi / 4; x = x * np.array([np.cos(a), np.sin(a)]) * np.sqrt(2)
            dry += x * (1 - space) ** .5; send += x * space ** .5
        ir = hall(s.room, dark=s.dark)
        w = wet(band(send, "high", 140, 1), ir)[:n]
        y = band(dry + .85 * w, "high", 32)
        out = int(min(tail * .85, 6) * SR); y[n - out:] *= np.cos(np.linspace(0, np.pi / 2, out))[:, None] ** 2; y[:480] *= np.linspace(0, 1, 480)[:, None]
        return soft(y * 10 ** ((loud - loudness(y)) / 20), .82)
