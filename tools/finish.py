"""blender -b -P finish.py -- <build/ham/name.glb> <art/mesh/name.glb> [w=3 d=3 | high=1.7] [turn=0] [tilt=0] [faces=0] [tex=1024] [stretch=1.1] [tall=1] [low=0] [deep=0] [mid=0] [smooth=0] [soft=0] [like=0] [leaf=0] [hue=0] [grey=0] [pink=0] [stone=0] [face=0] [pic=picture.png] [lamp=.66] [bright=2] [dim=0] [gold=0] [under=0] [floor=0] [ends=0] [rings=from:to] [cap=square|disc:orange|back] [hair=0] [blue=0]
Makes a raw model ready for the game: stands on 0 in the middle, front (-Y in the raw model) to the south of the map, in metres; the shade in its corners painted into the colour; only colour is kept. tools/drape.py before it brings the brush of the picture and its lit windows onto the raw model (then no like=).
w, d: tiles of 2 m it has to fill (a little inside); high: height in metres instead. turn: degrees to the left first. tilt: degrees towards the front before that; 90 stands up a wheel that was made lying, its axle to the front. stretch: how much one side may be pulled to fill the tiles. tall: the same for its height (flames of Kor, reeds of Esin). low: metres it sinks into the ground. deep: metres its foot goes on below, for what stands in water: the game puts its floor .6 to 1.2 m above it. mid=1: its middle lies in the origin instead of its foot, for wheels that turn.
smooth=1: no edges, for leaves and bodies. soft: metres; the corners of a crown look where the whole clump looks that wide around them (light and snow follow that). like: 0 to 1, how far its colours go back to those of its picture (pic, else art/raw/<name>.png): models come out darker and redder than they were painted. lamp: up to what roughness amber is a lamp; less when wood glows, more when a lantern does not. bright: above this red amber is a lamp however rough (.965 beside straw). dim: how much of its light what is nearly white loses, for snow and white cloth that would burn out at noon. gold=1: all that comes near the hue of a lamp goes to its yellow side, for golden leaves and moss where no wall is ochre. under: metres above the ground where a round floor with small holes gets a plate of its own wood below it. floor: metres above the ground to which the floor of a basin comes up that low= has sunk, or grass would show in it. ends: down to which part of the height a scarf hangs on the back. rings: between which parts of the height a coat has bands around its hem. leaf: metres of one dab of leaf painted on what is green; hue, grey, pink: its tint. face: how much of a figure, from the top, gets the front of its picture back, but for the part hat above (tools/repaint.py). faces: to how many triangles it is thinned; stone=1 when nobody ever looks at it from below: its inner walls and floor go."""
import bpy, sys, math, os
import numpy as np
from mathutils import Matrix, Vector
src, out, *rest = sys.argv[sys.argv.index("--") + 1:]; o = dict(turn=0., tilt=0., faces=0., tex=1024., stretch=1.1, tall=1., low=0., deep=0., mid=0., smooth=0., soft=0., like=0., leaf=0., hue=0., grey=0., pink=0., face=0., hat=0., stone=0., pic="", lamp=.66, bright=2., dim=0., gold=0., under=0., floor=0., ends=0., cap="", hair=0., blue=0., rings="") | {k: v if k in ("pic", "rings", "cap") else float(v) for k, v in (r.split("=") for r in rest)}
bpy.ops.wm.read_factory_settings(use_empty=True); s = bpy.context.scene; bpy.ops.import_scene.gltf(filepath=src)
ms = [x for x in s.objects if x.type == "MESH"]
for m in ms: m.data.transform(m.matrix_world); m.parent = None; m.matrix_world = Matrix()
for x in list(s.objects):
    if x.type != "MESH": bpy.data.objects.remove(x)
bpy.context.view_layer.objects.active = ms[0]
for m in ms: m.select_set(True)
if len(ms) > 1: bpy.ops.object.join()
m = bpy.context.view_layer.objects.active; m.data.transform(Matrix.Rotation(math.radians(o["turn"]), 4, "Z") @ Matrix.Rotation(math.radians(o["tilt"]), 4, "X"))
T = int(o["tex"]); sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import repaint; moved = repaint.thin(m, o["faces"], T, o["stone"], o["cap"]) if o["faces"] and len(m.data.polygons) > o["faces"] else None
V = np.empty(len(m.data.vertices) * 3, np.float32); m.data.vertices.foreach_get("co", V); V = V.reshape(-1, 3); bare = V[repaint.capped(m.data)[:, 2] < .5]; lo, hi = bare.min(0), bare.max(0); size = hi - lo   # a hat does not count
if "high" in o: k = np.full(3, o["high"] / size[2])
else:
    want = np.array([o["w"] * 2 - .25, o["d"] * 2 - .25]); f = want / size[:2]; b = f.min(); k = np.array([min(f[0], b * o["stretch"]), min(f[1], b * o["stretch"]), b * o["tall"]])
V = (V - [(lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, lo[2] + size[2] * o["mid"] / 2]) * k - [0, 0, o["low"]]
if o["floor"]: V[(V[:, 2] > .1 - o["low"]) & (V[:, 2] < -.4 * o["low"]), 2] = o["floor"]
V[V[:, 2] < .02 - o["low"], 2] -= o["deep"]; V = np.c_[V[:, 1], -V[:, 0], V[:, 2]]   # only the underside goes down: the slab above it and the water of a basin stay. The front goes from -Y to -X: that is the south of the map once Unreal has read it
m.data.vertices.foreach_set("co", V.astype(np.float32).ravel()); m.data.update()
if o["under"]:
    import bmesh; b = bmesh.new(); b.from_mesh(m.data); uv = b.loops.layers.uv.active; near = Vector((np.ptp(V[:, 0]) * .27, 0, o["under"])); b.faces.ensure_lookup_table()
    wood = min((f for f in b.faces if f.normal.z > .9), key=lambda f: (f.calc_center_median() - near).length).loops; wood = sum((l[uv].uv for l in wood), Vector((0, 0))) / len(wood)   # the middle of the face: at its corner the picture is black
    ring = bmesh.ops.create_circle(b, cap_ends=True, segments=32, radius=np.ptp(V[:, 0]) * .48, matrix=Matrix.Translation((0, 0, o["under"])))["verts"]
    plate = ring[0].link_faces[0]; plate.normal_update(); plate.normal_flip() if plate.normal.z < 0 else None
    for l in plate.loops: l[uv].uv = wood
    b.to_mesh(m.data); b.free(); m.data.update()
if o["smooth"]:   # the seams of the picture are welded first, or they would show
    bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT"); bpy.ops.mesh.remove_doubles(threshold=1e-4); bpy.ops.mesh.customdata_custom_splitnormals_clear(); bpy.ops.object.mode_set(mode="OBJECT"); bpy.ops.object.shade_smooth()
elif moved: q = m.modifiers.new("e", "EDGE_SPLIT"); q.split_angle = math.radians(40); bpy.ops.object.modifier_apply(modifier="e")
mat = m.data.materials[0]; nodes = mat.node_tree.nodes; bsdf = next(n for n in nodes if n.type == "BSDF_PRINCIPLED")
def image(sock):
    todo = [sock]
    while todo:
        for l in todo.pop().links:
            if l.from_node.type == "TEX_IMAGE": return l.from_node.image
            todo += list(l.from_node.inputs)
col = image(bsdf.inputs["Base Color"]); orm = next((i for i in bpy.data.images if i != col and i.size[0]), None)
def px(i): i.scale(T, T); a = np.empty(T * T * 4, np.float32); i.pixels.foreach_get(a); a = a.reshape(T, T, 4); return a if moved is None else a[moved]
c = px(col); raw = c[..., :3].copy(); amber = np.array([1, .76, .29]); lamp = np.zeros_like(raw[..., :1])
if orm:
    o3 = px(orm); lamp = raw[..., 0] * (raw[..., 0] > raw[..., 1] * 1.12) * (raw[..., 1] > raw[..., 2] * 1.25)   # windows and lanterns come out as smooth, unmetallic amber: they get their pure colour back, so that the game finds them at night
    lamp = (np.clip((lamp - .56) * 9, 0, 1) * np.clip(np.maximum((o["lamp"] - o3[..., 1]) * 10, (raw[..., 0] - o["bright"]) * 50), 0, 1) * np.clip((.3 - o3[..., 2]) * 8, 0, 1))[..., None]
A = np.array([[.4122, .5363, .0515], [.2119, .6807, .1074], [.0883, .2817, .6300]]); B = np.array([[.2105, .7936, -.0041], [1.9780, -2.4286, .4506], [.0259, .7828, -.8087]])
oklab = lambda x: np.cbrt(np.clip(x, 0, 1) ** 2.2 @ A.T) @ B.T
rgb = lambda x: np.clip((x @ np.linalg.inv(B).T) ** 3 @ np.linalg.inv(A).T, 0, 1) ** (1 / 2.2)
def like(picture):
    """Both seen from about the same side show the same colours in about the same amounts (never exactly: more roof here, more wall there), so every colour goes to its likeliest partners by unbalanced optimal transport; what moves how far is then read from a table."""
    lit = bpy.data.images.new("lit", T, T); c4 = c.copy(); c4[..., :3] = raw * (1 - lamp) + amber * lamp; lit.pixels.foreach_set(c4.astype(np.float32).ravel()); t = nodes.new("ShaderNodeTexImage"); t.image = lit
    e = nodes.new("ShaderNodeEmission"); mat.node_tree.links.new(t.outputs[0], e.inputs[0]); top = next(n for n in nodes if n.type == "OUTPUT_MATERIAL"); mat.node_tree.links.new(e.outputs[0], top.inputs[0])
    cam = bpy.data.objects.new("c", bpy.data.cameras.new("c")); s.collection.objects.link(cam); s.camera = cam; cam.data.type = "ORTHO"; cam.data.ortho_scale = float(np.linalg.norm(V.max(0) - V.min(0))); d = Vector((-.74, -.52, .42)); cam.location = d * 90 + Vector((0, 0, float(V[:, 2].max()) / 2)); cam.rotation_euler = (-d).to_track_quat("-Z", "Y").to_euler()
    s.render.engine = "CYCLES"; s.cycles.device = "CPU"; s.cycles.samples = 1; s.cycles.use_denoising = False; s.render.film_transparent = True; s.view_settings.view_transform = "Standard"; s.render.resolution_x = s.render.resolution_y = 256; s.render.filepath = out + ".png"; bpy.ops.render.render(write_still=True)
    def load(f): i = bpy.data.images.load(f); i.scale(256, 256); a = np.empty(256 * 256 * 4, np.float32); i.pixels.foreach_get(a); return a.reshape(256, 256, 4)
    here = load(out + ".png"); os.remove(out + ".png"); X = here[here[..., 3] > .9][:, :3]; there = load(picture)[..., :3]; plain = np.abs(there - there[2, 2]).max(-1) < .05; ground = np.zeros_like(plain); ground[[0, -1]] = plain[[0, -1]]; ground[:, [0, -1]] = plain[:, [0, -1]]; n = 0
    while n != (n := ground.sum()):
        for ax in (0, 1):
            for st in (1, -1): ground |= np.roll(ground, st, ax) & plain
    r = np.random.default_rng(1); X = oklab(X[r.integers(0, len(X), 2000)]); Y = oklab(there[~ground][r.integers(0, (~ground).sum(), 2000)])
    K = np.exp(-(((X[:, None] + [np.median(Y[:, 0]) / 2 - np.median(X[:, 0]) / 2, 0, 0] - Y[None]) * [.35, 1, 1]) ** 2).sum(-1) / .0005) + 1e-30; v = np.ones(len(Y))   # lighter or darker weighs least: that is what differs most
    for _ in range(200): u = 1 / (K @ v); v = (1 / (K.T @ u)) ** .8
    P = u[:, None] * K * v; Z = P @ Y / P.sum(1, keepdims=True)
    N = 25; g = np.linspace(0, 1, N); T3 = np.stack(np.meshgrid(g, g, g, indexing="ij"), -1).reshape(-1, 3); G = oklab(T3); D = np.empty_like(G)
    for i in range(0, len(G), 2000): d2 = ((G[i:i + 2000, None] - X[None]) ** 2).sum(-1); w = np.exp(-(d2 - d2.min(1, keepdims=True)) / (2 * .035 ** 2)); D[i:i + 2000] = w @ (Z - X) / w.sum(1, keepdims=True)
    D = D.reshape(N, N, N, 3); f = raw * (N - 1); i = np.minimum(f.astype(int), N - 2); f = f - i; move = 0
    for a in (0, 1):
        for b in (0, 1):
            for e in (0, 1): move = move + D[i[..., 0] + a, i[..., 1] + b, i[..., 2] + e] * np.prod(np.where([a, b, e], f, 1 - f), -1)[..., None]
    return rgb(oklab(raw) + move * o["like"])
picture = o["pic"] or os.path.join(os.path.dirname(os.path.abspath(__file__)), "../art/raw", os.path.basename(out)[:-4] + ".png")
if o["like"]: c[..., :3] = like(picture)
if o["leaf"] or o["face"]: i = bpy.data.images.load(picture); a = np.empty(i.size[0] * i.size[1] * 4, np.float32); i.pixels.foreach_get(a); a = a.reshape(i.size[1], i.size[0], 4)[..., :3]
if o["leaf"]: repaint.leaves(m.data, c, o["leaf"], a, o["hue"], o["grey"], o["pink"])
if o["face"]: repaint.face(m.data, c, o["face"], a, o["hat"])
if o["ends"]: repaint.ends(m.data, c, o["ends"])
if o["rings"]: repaint.rings(m.data, c, o["rings"])
if o["hair"]: repaint.hair(m.data, c, o["hair"])
if o["cap"]:
    on = repaint.straw(m.data, c, o["cap"]); lamp[on] = 0
    if orm: o3[on, :3] = 1, 1, 0   # the raw model knows neither its shadow nor its shine
if o["blue"]: repaint.blue(c, o["blue"])
if orm:
    c[..., :3] *= (.45 + .55 * o3[..., :1]) * (1 - o["dim"] * np.clip((c[..., :3].min(-1, keepdims=True) - .55) * 3, 0, 1))
    e = np.clip(c[..., :3], 0, 1) ** 2.2; q = e / np.maximum(e[..., :1], 1e-4) - [0, .54, .07]; near = (np.hypot(q[..., 1], q[..., 2]) < .13) & (lamp[..., 0] < .5)   # nothing else may have a lamp's hue (NefesLamp in engine/Shaders): straw and saffron would glow
    side = np.where(near, q[..., 1] - .05 + o["gold"], 0.)   # leaves of gold go to the yellow side of it, straw, saffron and ochre walls to the orange one, and what lies together goes together: between the two is the lamp again
    for ax in (0, 1, 0, 1): side = sum(np.roll(side, i, ax) for i in range(-T // 40, T // 40 + 1))
    g, b = q[near][:, 1:].T; b = np.maximum(b * .13 / np.maximum(np.hypot(g, b), 1e-3), -.07); g = np.where(side[near] < 0, -1, 1) * np.sqrt(.13 ** 2 - b ** 2)
    e[near, 1:] = e[near][:, :1] * np.c_[g + .54, b + .07]; c[..., :3][near] = e[near] ** (1 / 2.2)
    c[..., :3] = c[..., :3] * (1 - lamp) + amber * lamp
new = bpy.data.images.new("color", T, T); new.pixels.foreach_set(c.ravel()); new.filepath_raw = out + ".jpg"; new.file_format = "JPEG"; s.render.image_settings.quality = 93; new.save(); new = bpy.data.images.load(out + ".jpg")
nodes.clear(); t = nodes.new("ShaderNodeTexImage"); t.image = new; b = nodes.new("ShaderNodeBsdfPrincipled"); z = nodes.new("ShaderNodeOutputMaterial"); l = mat.node_tree.links
b.inputs["Roughness"].default_value = 1; l.new(t.outputs["Color"], b.inputs["Base Color"]); l.new(b.outputs[0], z.inputs[0]); m.name = m.data.name = os.path.basename(out)[:-4]
if o["soft"]: repaint.soft(m, o["soft"])
bpy.ops.export_scene.gltf(filepath=out, export_format="GLB", export_image_format="AUTO", use_selection=False, export_animations=False, export_attributes=True); os.remove(out + ".jpg")
print("DONE", m.name, "metres", [round(float(x), 2) for x in V.max(0) - V.min(0)], "faces", len(m.data.polygons), os.path.getsize(out) >> 10, "KB")
