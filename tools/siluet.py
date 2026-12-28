"""python3 siluet.py <out.png> <picture.png ...>   All pictures as black shapes at 90 pixels beside their colours: does one still see who built it? (docs/MIMARI.md)"""
import sys, os
import numpy as np
from PIL import Image, ImageDraw
out, *pics = sys.argv[1:]; N = 10; C = 190; sheet = Image.new("RGB", (N * C, -(-len(pics) // N) * 120), "white"); d = ImageDraw.Draw(sheet)
for i, p in enumerate(pics):
    im = Image.open(p).convert("RGB").resize((90, 90)); a = np.asarray(im).astype(int); plain = np.abs(a - a[2, 2]).max(-1) < 22
    x, y = i % N * C, i // N * 120; sheet.paste(Image.fromarray(np.where(plain, 255, 0).astype("uint8")), (x, y + 14)); sheet.paste(im, (x + 92, y + 14)); d.text((x + 3, y + 1), os.path.basename(p)[:-4], fill="black")
sheet.save(out)
