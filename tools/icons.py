"""python3 tools/icons.py <art/orders/ui_*.txt> ...   Cuts painted sheets (art/raw/<order>.png, on flat magenta) into transparent pictures, assets/ui/<name>.png.
A name that comes again in a later sheet replaces the earlier picture. The order says what is where: "names: <columns> <pixels of one picture>" stands in its text, and every thing begins with its [name], row by row from the left."""
import os, re, sys
import numpy as np
from PIL import Image
from scipy import ndimage

R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
for order in sys.argv[1:]:
    text = open(order).read(); names = re.findall(r"^\[(\w+)\]", text, re.M); columns, size = map(int, re.search(r"names: (\d+) (\d+)", text).groups())
    a = np.asarray(Image.open(f"{R}/art/raw/{os.path.basename(order)[:-4]}.png").convert("RGB"), np.float32) / 255
    back = np.median(np.concatenate([a[:4].reshape(-1, 3), a[-4:].reshape(-1, 3)]), 0)
    # How magenta a point is: red and blue above green. At the rim any of it is ground shining through; deeper inside a lilac crystal may be lilac, and only what is nearly the ground itself (smoke) is thin.
    pure = lambda c: np.minimum(c[..., 0], c[..., 2]) - c[..., 1]
    p = np.clip(pure(a) / pure(back), 0, 1); inside = ndimage.distance_transform_edt(p < .8) > a.shape[0] / columns / 80
    alpha = np.where(inside, 1 - np.clip((p - .4) * 2, 0, 1), np.clip(1.06 - p * 1.12, 0, 1))
    color = np.clip((a - back * (1 - alpha[..., None])) / np.maximum(alpha[..., None], .05), 0, 1)
    spill = np.maximum(pure(color) - .04, 0) * (alpha < .98); color[..., 0] -= spill; color[..., 2] -= spill
    part, n = ndimage.label(ndimage.binary_dilation(alpha > .3, iterations=5)); rows = -(-len(names) // columns); cell = np.array([a.shape[0] / rows, a.shape[1] / columns])
    where = np.array(ndimage.center_of_mass(part > 0, part, range(1, n + 1))) // cell
    for k, name in enumerate(names):
        own = np.isin(part, 1 + np.flatnonzero((where == divmod(k, columns)).all(1))) & (alpha > 0)
        if own.sum() < cell.prod() * .04: print("EMPTY", name); continue
        ys, xs = np.nonzero(own & (alpha > .1)); y0, y1, x0, x1 = ys.min(), ys.max() + 1, xs.min(), xs.max() + 1
        bust = y1 == a.shape[0]   # grows out of the lower edge, and shall do so in the game
        if y0 == 0 or len(names) > 1 and (x0 == 0 or x1 == a.shape[1] or bust): print("CUT OFF", name)
        side = int(max(y1 - y0, x1 - x0) * (1 if bust else 1.06)); out = np.zeros((side, side, 4), np.float32); t, l = (side - (y1 - y0)) // (1 if bust else 2), (side - (x1 - x0)) // 2
        out[t:t + y1 - y0, l:l + x1 - x0] = np.dstack([color, alpha * own])[y0:y1, x0:x1]
        out[..., :3] *= out[..., 3:]   # scaled with the colour weighed by what is there, else the rim takes the colour of nothing
        small = np.dstack([np.asarray(Image.fromarray(out[..., i]).resize((size, size), Image.LANCZOS)) for i in range(4)]); w = np.clip(small[..., 3:], 0, 1)
        rgb = np.where(w > 0, small[..., :3] / np.maximum(w, 1e-3), 0); os.makedirs(f"{R}/assets/ui", exist_ok=True)
        Image.fromarray((np.clip(np.dstack([rgb, w]), 0, 1) * 255 + .5).astype(np.uint8)).save(f"{R}/assets/ui/{name}.png", optimize=True)
    print(os.path.basename(order), len(names), "pictures")
