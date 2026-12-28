"""blender -b -P look.py -- <model.glb> <out.png>: one model from the front, its left side, behind and the player's angle; prints its size."""
import bpy, sys, math, os
from mathutils import Vector
import numpy as np
src, out = sys.argv[sys.argv.index("--") + 1:][:2]
bpy.ops.wm.read_factory_settings(use_empty=True); s = bpy.context.scene; bpy.ops.import_scene.gltf(filepath=src)
ms = [o for o in s.objects if o.type == "MESH"]; pts = [o.matrix_world @ v.co for o in ms for v in o.data.vertices]
lo, hi = Vector(map(min, zip(*pts))), Vector(map(max, zip(*pts))); c, r = (lo + hi) / 2, max(hi - lo)
print("SIZE", os.path.basename(src), [round(x, 2) for x in hi - lo], "low", round(lo.z, 2), "faces", sum(len(o.data.polygons) for o in ms), [tuple(i.size) for i in bpy.data.images])
s.render.engine = "BLENDER_WORKBENCH"; s.display.shading.light = "STUDIO"; s.display.shading.color_type = "TEXTURE"; s.display.shading.show_cavity = True; s.view_settings.view_transform = "Standard"
cam = bpy.data.objects.new("c", bpy.data.cameras.new("c")); s.collection.objects.link(cam); s.camera = cam; cam.data.type = "ORTHO"; cam.data.ortho_scale = r * 1.35; cam.data.clip_end = r * 20
s.render.resolution_x = s.render.resolution_y = 480; sheet = np.zeros((480, 1920, 4), np.float32)
for k, (yaw, pitch) in enumerate([(0, 5), (90, 5), (180, 5), (35, 35)]):
    a, b = math.radians(yaw), math.radians(pitch); d = Vector((math.sin(a) * math.cos(b), -math.cos(a) * math.cos(b), math.sin(b)))
    cam.location = c + d * r * 4; cam.rotation_euler = (-d).to_track_quat("-Z", "Y").to_euler(); s.render.filepath = f"{out}.{k}.png"; bpy.ops.render.render(write_still=True)
    i = bpy.data.images.load(s.render.filepath); a4 = np.empty(480 * 480 * 4, np.float32); i.pixels.foreach_get(a4); a4 = a4.reshape(480, 480, 4); a4[..., :3] += .7 * (1 - a4[..., 3:]); a4[..., 3] = 1; sheet[:, k * 480:(k + 1) * 480] = a4; os.remove(s.render.filepath)
i = bpy.data.images.new("sheet", 1920, 480); i.pixels.foreach_set(sheet.ravel()); i.filepath_raw = out; i.file_format = "PNG"; i.save()
