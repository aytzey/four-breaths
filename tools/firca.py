#!/usr/bin/env python3
"""firca.py   Paints assets/world/firca.png, the brush of the plants and the meadow, 512 x 512, without a seam.
Red: small dabs laid over each other, each a leaf in one tone, lighter at its tip; its mean is .5, so that it goes away softly with the distance. Green: small blossoms strewn in the grass, blue: which of them are yellow."""
import os
import numpy as np
from PIL import Image
N = 512; rng = np.random.default_rng(12); y, x = np.mgrid[0:N, 0:N]
def dab(canvas, cx, cy, long, wide, turn, tone, tip):
    r = int(long + 2); yy, xx = np.mgrid[-r:r + 1, -r:r + 1]; u, v = xx * np.cos(turn) + yy * np.sin(turn), -xx * np.sin(turn) + yy * np.cos(turn)
    w = wide * np.sqrt(np.clip(1 - (u / long) ** 2, 0, 1)) * (1 - .35 * u / long); a = np.clip(w - np.abs(v) + .5, 0, 1); Y, X = (yy + int(cy)) % N, (xx + int(cx)) % N
    canvas[Y, X] = canvas[Y, X] * (1 - a) + a * (tone + tip * u / long - .10 * np.clip(1 - (w - np.abs(v)) / 1.6, 0, 1))
clump = np.zeros((N, N))      # where the light falls: wide soft heaps
for f in (2, 3, 5): p = rng.random((2, 2)) * 6.28; clump += (np.sin(6.283 * f * x / N + p[0, 0]) * np.sin(6.283 * f * y / N + p[0, 1]) + np.sin(6.283 * f * (x + y) / N + p[1, 0]) * .6) / f
clump /= np.abs(clump).max()
red = np.full((N, N), .22)
for i in range(5200):
    cx, cy = rng.random(2) * N; k = i / 5200      # the later, the lighter: they lie on top
    dab(red, cx, cy, rng.uniform(9, 17), rng.uniform(4, 7), rng.uniform(0, 6.283), .26 + .42 * k * rng.uniform(.6, 1.2) + .16 * clump[int(cy), int(cx)], .09)
red = np.clip(red - red.mean() + .5, 0, 1)
green, blue = np.zeros((N, N)), np.zeros((N, N))
for _ in range(46):
    c = rng.random(2) * N; kind = rng.random() < .3
    for _ in range(rng.integers(3, 12)):
        q = c + rng.normal(0, 17, 2); dab(green, q[0], q[1], s := rng.uniform(2.6, 4.2), s * .9, 0, 1, 0); dab(blue, q[0], q[1], 5, 5, 0, float(kind), 0)
Image.fromarray((np.dstack([red, green.clip(0, 1), blue.clip(0, 1)]) * 255 + .5).astype(np.uint8)).save(os.path.join(os.path.dirname(__file__), "..", "assets/world/firca.png"), optimize=True)
