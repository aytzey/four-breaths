"""blender -b -P tools/marks.py [-- <name> ...]   What marks a fishing shore or a gathering place, and the net in the water: art/sculta/<name>.sculta -> art/mesh/<name>.glb.
The forms come from sculta (thin posts, bars and cords, which the 3D machine closes to lumps), the paint from one sheet of twelve painted samples, art/raw/isaret.png: the material of a part says which of them lies on it. All share that sheet, so charred wood is the same everywhere."""
import bpy, glob, os, subprocess, sys
import numpy as np
from mathutils import Matrix

R = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); names = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else [os.path.basename(f)[:-7] for f in sorted(glob.glob(R + "/art/sculta/*.sculta"))]
SHEET = ["wood cloth rope end".split(), "weave net stone split".split(), "herb berry shroom fish".split()]; CELL = {n: (c, r) for r, row in enumerate(SHEET) for c, n in enumerate(row)}
FRONT, TOP, EDGE = {"net", "net_over", "cloth_end"}, {"herb", "berry", "shroom", "fish"}, .05      # laid on flat from the front, from above; everything else is wound round its own axis

def lay(cell, u, v):
    """Places in the picture for u, v from 0 to 1 within one sample, a little inside of its edge."""
    c, r = CELL[cell]; k = EDGE + (1 - 2 * EDGE) * np.clip(np.stack([u, v], -1), 0, 1); return np.stack([(c + k[..., 0]) / 4, 1 - (r + 1 - k[..., 1]) / 3], -1)
def one(p): lo = p.min(0); return (p - lo) / np.maximum(np.ptp(p, 0), 1e-6)
def pieces(me):
    """Which loose piece each corner belongs to; corners in the same place count as one."""
    _, same = np.unique(np.round([v.co[:] for v in me.vertices], 4), axis=0, return_inverse=True); same = same.ravel(); up = np.arange(same.max() + 1)
    def top(i):
        while up[i] != i: up[i] = up[up[i]]; i = up[i]
        return i
    for p in me.polygons:
        for v in p.vertices[1:]: up[top(same[v])] = top(same[p.vertices[0]])
    return np.array([top(s) for s in same])
def paint(o, cell, net):
    """net: it lies on the water, ahead is -X, so its folds run that way."""
    me = o.data; V = np.array([v.co[:] for v in me.vertices]); mine = pieces(me); uv = me.uv_layers.active or me.uv_layers.new(name="UVMap"); name = o.name.split(".")[0]
    for k in np.unique(mine):
        at = np.where(mine == k)[0]; mid = (V[at].max(0) + V[at].min(0)) / 2; _, axes = np.linalg.eigh(np.cov((V[at] - V[at].mean(0)).T)); long = np.ptp((V[at] - mid) @ axes, 0)      # shortest first
        i = 2 if cell in ("wood", "net") or abs(long[2] - long[1]) > abs(long[1] - long[0]) else 0; a = axes[:, i] * np.sign(axes[np.abs(axes[:, i]).argmax(), i]); s = np.cross(a, [0, 0, 1] if abs(a[2]) < .7 else [0, 1, 0]); s /= np.linalg.norm(s); t = np.cross(s, a); inside = set(at.tolist())
        flat = cell in TOP or cell == "split" or name in FRONT
        for p in me.polygons:
            if p.vertices[0] not in inside: continue
            q = V[list(p.vertices)]
            if cell == "rope" and long[2] > 5 * long[1]: z = (V[at] - mid) @ axes[:, 2]; x = (V[at] - mid) @ axes[:, 1]; w = lay(cell, ((q - mid) @ axes[:, 2] - z.min()) / np.ptp(z), .42 + .12 * ((q - mid) @ axes[:, 1] - x.min()) / np.ptp(x))      # a cord: along one of the painted ropes
            elif flat: d = [0, 1] if cell in TOP else [1, 0] if net else [0, 2]; b = V[at][:, d]; w = lay(cell, *((q[:, d] - b.min(0)) / np.ptp(b, 0)).T)
            elif abs(np.dot(p.normal, a)) > .85: x = (V[at] - mid) @ np.stack([s, t], 1); w = lay("end" if cell == "wood" else cell, *(((q - mid) @ np.stack([s, t], 1) - x.min(0)) / np.ptp(x, 0)).T)
            else: z = (V[at] - mid) @ a; w = lay(cell, np.abs(np.arctan2((q - mid) @ s, (q - mid) @ t)) / np.pi, ((q - mid) @ a - z.min()) / np.ptp(z))
            for l, x in zip(p.loop_indices, w): uv.data[l].uv = x

def calm(img):
    """Hemp and straw have the hue by which the game knows a lit lamp (NefesLamp in engine/Shaders/NefesLife.ush): a little more blue, and they don't glow at night."""
    c = np.empty(1024 * 512 * 4, np.float32); img.pixels.foreach_get(c); c = c.reshape(-1, 4); e = c[:, :3] ** 2.2; r = np.maximum(e[:, 0], 1e-4)
    e[:, 2] = np.where(e[:, 1] / r > .34, np.maximum(e[:, 2], .20 * r), e[:, 2]); c[:, :3] = e ** (1 / 2.2); img.pixels.foreach_set(c.ravel())
    e /= r[:, None]; left = (np.hypot(e[:, 1] - .54, e[:, 2] - .07) < .105).mean(); assert left < .001, left
os.makedirs(R + "/build/sculta", exist_ok=True)
for n in names:
    raw, out = f"{R}/build/sculta/{n}.glb", f"{R}/art/mesh/{n}.glb"
    said = subprocess.run(["sculta", "eval", "--no-fs", "--strict", "--scene", "--out", raw, f"{R}/art/sculta/{n}.sculta"], capture_output=True, text=True, cwd=R + "/build/sculta"); assert said.returncode == 0, said.stdout + said.stderr
    bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.gltf(filepath=raw); all_ = [o for o in bpy.context.scene.objects if o.type == "MESH"]
    img = bpy.data.images.load(R + "/art/raw/isaret.png"); img.scale(1024, 512); calm(img); img.filepath_raw = f"{R}/build/sculta/isaret.jpg"; img.file_format = "JPEG"; img.save(); img = bpy.data.images.load(f"{R}/build/sculta/isaret.jpg")
    mat = bpy.data.materials.new("m"); mat.use_nodes = True; b = mat.node_tree.nodes["Principled BSDF"]; b.inputs["Roughness"].default_value = .9; i = mat.node_tree.nodes.new("ShaderNodeTexImage"); i.image = img; mat.node_tree.links.new(i.outputs[0], b.inputs["Base Color"])
    for o in all_: o.data = o.data.copy()      # equal parts share one mesh
    for o in all_:
        cell = o.data.materials[0].name.split(".")[0]; o.data.transform(o.matrix_world); o.parent = None; o.matrix_world = Matrix(); paint(o, cell, n == "elde_agsu"); o.data.materials.clear(); o.data.materials.append(mat); o.select_set(True)
    bpy.context.view_layer.objects.active = all_[0]; bpy.ops.object.join(); m = bpy.context.view_layer.objects.active; m.name = m.data.name = n
    bpy.ops.object.select_all(action="DESELECT"); m.select_set(True); bpy.ops.export_scene.gltf(filepath=out, export_format="GLB", export_image_format="AUTO", export_animations=False, use_selection=True)
    print("DONE", n, "metres", np.round(m.dimensions, 2).tolist(), "triangles", sum(len(p.vertices) - 2 for p in m.data.polygons), os.path.getsize(out) >> 10, "KB")
