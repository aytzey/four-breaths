#!/usr/bin/env python3
"""kim.py   The four panels of the page "Who?": art/raw/kultur/kim_<folk>.png becomes assets/ui/kim_<folk>.png: painted when data/start.json says "ready", a sketch in ink without paper while one cannot choose that people yet."""
import json, os, numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter as soft, zoom
R = os.path.dirname(os.path.dirname(os.path.realpath(__file__))); W, H = 576, 864
READY = {k: v["ready"] for k, v in json.load(open(f"{R}/data/start.json"))["who"].items()}
for folk in "kor", "akar", "kaya", "esin":
    f = f"{R}/art/raw/kultur/kim_{folk}.png"
    if not os.path.exists(f): print("not painted yet:", folk); continue
    big = Image.open(f).convert("RGB").resize((W, H), Image.LANCZOS)
    if READY[folk]: big.save(f"{R}/assets/ui/kim_{folk}.png", optimize=True); continue
    g = np.asarray(big, float) @ [.3, .59, .11] / 255
    # Lines where the picture turns darker than what lies around it, twice: the pen and a broader brush.
    pen = np.clip((soft(g, 2.2) - soft(g, .6)) * 11 - .10, 0, 1); brush = np.clip((soft(g, 9) - soft(g, 2.2)) * 3.2 - .08, 0, .5)
    rng = np.random.default_rng(3); grain = soft(rng.standard_normal((H, W)), .8); grain /= grain.std(); cloud = soft(rng.standard_normal((H, W)), 60); cloud /= cloud.std()
    # The pen did not get everywhere: the sketch runs out toward the edges.
    y, x = np.mgrid[0:H, 0:W]; edge = np.minimum.reduce([x, W - 1 - x, y * .8, (H - 1 - y) * .55]) + cloud * 16
    k = np.clip(pen * (.85 + .1 * grain) + brush * .55, 0, .92) * np.clip(edge / 70, 0, 1) * np.clip((.80 - y / H) / .10, 0, 1)      # the lowest fifth is for the name
    out = np.empty((H, W, 4), "uint8"); out[..., :3] = 66, 48, 42; out[..., 3] = np.round(k * 63) * 4
    Image.fromarray(out).save(f"{R}/assets/ui/kim_{folk}.png", optimize=True)
