"""Judges music and sounds without ears.  olc.py <picture.png or -> <file...>   One line of numbers for each, and a sheet of pictures: spectrum over time, loudness, tones."""
import os, subprocess, sys
import numpy as np
from scipy.signal import stft
from orkestra import SR, hz, loudness

BANDS = [(32, 63), (63, 125), (125, 250), (250, 500), (500, 1000), (1000, 2000), (2000, 4000), (4000, 8000), (8000, 16000)]
def load(p):
    if p.endswith(".wav"):
        from scipy.io import wavfile
        r, x = wavfile.read(p)
        if r == SR and x.dtype == np.int16: return (x if x.ndim == 2 else np.stack([x, x], 1)) / 32768
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", p, "-f", "f32le", "-ac", "2", "-ar", str(SR), "-"], capture_output=True, check=True).stdout
    return np.frombuffer(raw, "<f4").reshape(-1, 2).astype(float)
def judge(x):
    m = x.mean(1); f, t, S = stft(m, SR, nperseg=8192, noverlap=4096); P = np.abs(S) ** 2
    bands = np.array([P[(f >= a) & (f < b)].sum() for a, b in BANDS]); bands = 10 * np.log10(bands / bands.sum() + 1e-9)
    e = 10 * np.log10(P.sum(0) + 1e-12); e -= e.max()
    flux = np.maximum(0, np.diff(np.log1p(1e4 * np.abs(S)), axis=1)).sum(0); on = ((flux[1:-1] > flux[:-2]) & (flux[1:-1] >= flux[2:]) & (flux[1:-1] > np.median(flux) * 1.6)).sum() / (len(x) / SR)
    # How the strongest tones lie against a = 440 Hz, and how much of the sound is in the seven tones of the valley.
    k = np.flatnonzero((f > 180) & (f < 2000)); note = 69 + 12 * np.log2(f[k] / 440); chroma = np.zeros(12)
    np.add.at(chroma, np.round(note).astype(int) % 12, P[k].sum(1)); chroma /= chroma.sum()
    home = chroma[[2, 4, 6, 7, 9, 11, 1]].sum()
    big = 1 << 17; fine = np.zeros(120); w = np.hanning(big); ff = np.fft.rfftfreq(big, 1 / SR); kk = (ff > 250) & (ff < 1200); cents = ((69 + 12 * np.log2(ff[kk] / 440)) % 1 * 100 + 50) % 100 - 50
    h = np.zeros(100)
    for i in range(0, max(1, len(m) - big), big): np.add.at(h, np.clip(cents + 50, 0, 99).astype(int), np.abs(np.fft.rfft(m[i:i + big] * w if len(m) >= big else np.pad(m, (0, big - len(m))) * w))[kk] ** 2)
    phase = np.angle((h * np.exp(2j * np.pi * (np.arange(100) - 50) / 100)).sum()) / (2 * np.pi) * 100
    q = 10 ** (e / 10); r = np.lib.stride_tricks.sliding_window_view(q, 35).mean(1)[::12] if len(q) > 60 else q; short = 10 * np.log10(r / r.max() + 1e-9)
    c = float(np.corrcoef(x[:, 0], x[:, 1])[0, 1])
    return dict(sec=len(x) / SR, lufs=loudness(x), peak=float(np.abs(x).max()), onset=on, home=home, cents=phase, range=float(np.percentile(short, 95) - np.percentile(short, 15)), corr=c, side=float(10 * np.log10((x[:, 0] ** 2).mean() / (x[:, 1] ** 2).mean())), bands=bands), (f, t, P, chroma, e)
if __name__ == "__main__":
    pic, files = sys.argv[1], sys.argv[2:]; rows = []
    print(f"{'':22s}   sec   lufs  peak onset home cents range  corr  l-r | " + " ".join(f"{a:5d}" for a, _ in BANDS))
    for p in files:
        d, view = judge(load(p)); rows.append((p, d, view))
        print(f"{os.path.basename(p):22s} {d['sec']:5.0f} {d['lufs']:6.1f}  {d['peak']:.2f}  {d['onset']:4.1f}  {d['home']:.2f} {d['cents']:5.1f} {d['range']:5.1f}  {d['corr']:.2f} {d['side']:4.1f} | " + " ".join(f"{b:5.1f}" for b in d["bands"]))
    if pic != "-":
        import matplotlib; matplotlib.use("Agg"); import matplotlib.pyplot as plt
        n = len(rows); cols = 2 if n > 1 else 1; fig, ax = plt.subplots((n + cols - 1) // cols, cols, figsize=(11 * cols, 3 * ((n + cols - 1) // cols)), squeeze=False)
        for a, (p, d, (f, t, P, ch, e)) in zip(ax.flat, rows):
            q = np.geomspace(40, 14000, 220); L = 10 * np.log10(np.array([np.interp(q, f, c) for c in P.T[::max(1, len(t) // 900)]]).T + 1e-14)
            a.imshow(L, origin="lower", aspect="auto", extent=(0, t[-1], 0, 220), vmin=L.max() - 75, vmax=L.max(), cmap="magma"); a.plot(t, 220 + 2 * np.maximum(e, -50), color="w", lw=.6)
            a.set_yticks([int(np.searchsorted(q, h)) for h in (110, 440, 1760, 7040)], ["110", "440", "1760", "7040"]); a.set_title(os.path.basename(p), fontsize=9)
        plt.tight_layout(); plt.savefig(pic, dpi=70)
