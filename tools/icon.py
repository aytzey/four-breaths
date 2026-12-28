"""blender -b -P icon.py -- icon <out folder> <art/mesh/name.glb>[@x,y,z] ...    the picture of a building for the build menu: <out>/yapi_<name>.png, 256x256, transparent; @: with its wheel <name>_kanat.glb there, as in data/nokta.json
blender -b -P icon.py -- sheet <out folder> <art/mesh/name.glb> ...   <out>/<name>.png: from the south, east, north, west, the player's angle, and what of it glows at night
Drawn by the processor (Cycles); lamps glow by the same rule as NefesLamp in engine/Shaders."""
import bpy, sys, math, os
import numpy as np
from mathutils import Matrix, Vector
what, out, *files = sys.argv[sys.argv.index("--") + 1:]; os.makedirs(out, exist_ok=True)
clip = lambda a: np.clip(a, 0, 1)
for f in files:
    f, _, at = f.partition("@"); name = os.path.basename(f)[:-4]; bpy.ops.wm.read_factory_settings(use_empty=True); s = bpy.context.scene; bpy.ops.import_scene.gltf(filepath=f)
    m = next(o for o in s.objects if o.type == "MESH"); m.data.transform(m.matrix_world); m.matrix_world.identity()
    low = min(v.co.z for v in m.data.vertices)
    if low < -1.5 and not name.endswith("_kanat"):   # the foot that goes down into the water (deep= of finish.py) nobody sees
        for v in m.data.vertices: v.co.z += 2 if v.co.z < low + .1 else 0
    P = np.array([v.co for v in m.data.vertices])
    if at:
        old = set(s.objects); bpy.ops.import_scene.gltf(filepath=f[:-4] + "_kanat.glb"); k = next(o for o in s.objects if o.type == "MESH" and o not in old); x, y, z = map(float, at.split(",")); k.data.transform(Matrix.Translation((x, -y, z)) @ k.matrix_world); k.matrix_world.identity()
        P = np.concatenate([P, [v.co for v in k.data.vertices]]); n = next(n for n in k.data.materials[0].node_tree.nodes if n.type == "BSDF_PRINCIPLED"); n.inputs["Roughness"].default_value = .85; n.inputs["Specular IOR Level"].default_value = .2
    nodes = m.data.materials[0].node_tree.nodes; links = m.data.materials[0].node_tree.links; b = next(n for n in nodes if n.type == "BSDF_PRINCIPLED"); t = next(n for n in nodes if n.type == "TEX_IMAGE")
    w, h = t.image.size; a = np.empty(w * h * 4, np.float32); t.image.pixels.foreach_get(a); a = a.reshape(-1, 4); c = ((a[:, :3] + .055) / 1.055) ** 2.4
    r = np.maximum(c[:, :1], 1e-3); lamp = clip((.105 - np.linalg.norm(c / r - [1, .54, .07], axis=1)) * 20) * clip((r[:, 0] - .22) * 4)
    e = a.copy(); e[:, :3] *= lamp[:, None]; g = bpy.data.images.new("glow", w, h); g.pixels.foreach_set(e.ravel()); n = nodes.new("ShaderNodeTexImage"); n.image = g
    links.new(n.outputs[0], b.inputs["Emission Color"]); b.inputs["Roughness"].default_value = .85; b.inputs["Specular IOR Level"].default_value = .2
    s.world = bpy.data.worlds.new("w"); s.world.use_nodes = True; sky = s.world.node_tree.nodes["Background"]; sky.inputs[0].default_value = (.80, .88, 1, 1)
    sun = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN")); s.collection.objects.link(sun); sun.data.angle = .5; sun.data.color = (1, .95, .86)
    cam = bpy.data.objects.new("c", bpy.data.cameras.new("c")); s.collection.objects.link(cam); s.camera = cam; cam.data.type = "ORTHO"; cam.data.clip_end = 500
    s.render.engine = "CYCLES"; s.cycles.device = "CPU"; s.cycles.use_denoising = False; s.render.film_transparent = True; s.view_settings.view_transform = "Standard"
    def shot(yaw, pitch, size, samples, file, day=1.):
        """yaw 0: from the south; 90: from the east"""
        y, p = math.radians(yaw), math.radians(pitch); d = Vector((-math.cos(y) * math.cos(p), -math.sin(y) * math.cos(p), math.sin(p))); q = (-d).to_track_quat("-Z", "Y"); R = np.array(q.to_matrix())
        V = P @ R; lo, hi = V.min(0), V.max(0); cam.rotation_euler = q.to_euler(); cam.location = Vector(R @ [(lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, hi[2] + 50]); cam.data.ortho_scale = max(hi[0] - lo[0], hi[1] - lo[1]) * 1.05
        k = y + .75; sun.rotation_euler = Vector((math.cos(k), math.sin(k), -1.1)).to_track_quat("-Z", "Y").to_euler(); sun.data.energy = 3.4 * day; sky.inputs[1].default_value = .62 * day; b.inputs["Emission Strength"].default_value = .3 if day == 1 else 1
        s.render.resolution_x = s.render.resolution_y = size; s.cycles.samples = samples; s.render.filepath = file; bpy.ops.render.render(write_still=True)
    if what == "icon": shot(35, 32, 256, 1024, f"{out}/yapi_{name}.png"); continue
    N = 440; views = [(0, 8, 1.), (90, 8, 1.), (180, 8, 1.), (270, 8, 1.), (35, 38, 1.), (35, 38, .03)]; big = np.ones((N * 2, N * 3, 4), np.float32)
    for i, (y, p, day) in enumerate(views):
        shot(y, p, N, 64, f"{out}/{name}.part.png", day); im = bpy.data.images.load(s.render.filepath); a = np.empty(N * N * 4, np.float32); im.pixels.foreach_get(a); a = a.reshape(N, N, 4); bpy.data.images.remove(im)
        r = 1 - i // 3; big[r * N:(r + 1) * N, i % 3 * N:(i % 3 + 1) * N, :3] = a[..., :3] * a[..., 3:] + (.72 if day == 1 else .1) * (1 - a[..., 3:])
    im = bpy.data.images.new("sheet", N * 3, N * 2); im.pixels.foreach_set(big.ravel()); im.filepath_raw = f"{out}/{name}.png"; im.file_format = "PNG"; im.save(); os.remove(f"{out}/{name}.part.png")
    print("SHEET", name, "metres", [round(float(x), 2) for x in P.max(0) - P.min(0)], "faces", len(m.data.polygons), "glows", f"{lamp.mean():.1%}")
