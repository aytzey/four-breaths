"""solid.py <name> [faces] [texture] [seed]   Runs on ev3070 (tools/solid.sh sends it): ~/sehir/resim/<name>.png becomes ~/sehir/ham/<name>.glb.
TRELLIS.2 (MIT) in the ComfyUI that already listens on port 8199. It stands every object upright and square to the axes, whatever the angle of the picture."""
import glob, json, os, shutil, sys, time, urllib.error, urllib.request
C, U, H = os.path.expanduser("~/ucboyut/ComfyUI"), "http://127.0.0.1:8199/api", os.path.expanduser("~/sehir")
name = sys.argv[1]; faces, tex, seed = [int(float(v)) for v in (sys.argv[2:] + ["12000", "1024", "42"][len(sys.argv) - 2:])]
size, fill = (os.environ.get("BOY", "1024") + " 20").split()[:2]   # the queue hands on the rest of the .arg file
tag = "sehir_" + name; g = {}; L = lambda n, i=0: [n, i]
def add(k, t, **kw): g[k] = {"class_type": t, "inputs": kw}
def ks(k, model, p, n, lat, sd, steps, cfg, sched): add(k, "KSampler", model=model, positive=p, negative=n, latent_image=lat, seed=sd, steps=steps, cfg=cfg, sampler_name="euler", scheduler=sched, denoise=1.)
shutil.copy(f"{H}/resim/{name}.png", f"{C}/input/{tag}.png")
add("clip", "CLIPVisionLoader", clip_name="dino_v3_L_naf_fp32.safetensors"); add("bg", "LoadBackgroundRemovalModel", bg_removal_name="birefnet.safetensors")
add("svae", "VAELoader", vae_name="trellis_2_shape_vae_bf16.safetensors"); add("tvae", "VAELoader", vae_name="trellis_2_texture_vae_bf16.safetensors")
add("img", "LoadImage", image=f"{tag}.png"); add("mask", "RemoveBackground", bg_removal_model=L("bg"), image=L("img"))
add("crop", "ImageCropToMask", images=L("img"), masks=L("mask"), width=1024, height=1024, pad_factor=1.1, grow_mask=0, background="#000000")
add("unet", "UNETLoader", unet_name="trellis_2_int8_convrot.safetensors", weight_dtype="default"); add("cond", "Trellis2Conditioning", clip_vision_model=L("clip"), image=L("crop"))
add("co1", "CFGOverride", model=L("unet"), cfg=1., start_percent=0.667, end_percent=1.); add("rs1", "RescaleCFG", model=L("co1"), multiplier=0.7); add("ms1", "ModelSamplingSD3", model=L("rs1"), shift=5.)
add("co2", "CFGOverride", model=L("unet"), cfg=1., start_percent=0.769, end_percent=1.); add("rs2", "RescaleCFG", model=L("co2"), multiplier=0.5)
add("e", "EmptyTrellis2LatentStructure", batch_size=1); ks("k1", L("ms1"), L("cond"), L("cond", 1), L("e"), seed + 14, 12, 7.5, "normal")
add("vox", "VaeDecodeStructureTrellis2", samples=L("k1"), vae=L("svae"), resolution="32"); add("ss", "Trellis2ShapeStage", positive=L("cond"), negative=L("cond", 1), voxel=L("vox"))
ks("k2", L("rs2"), L("ss"), L("ss", 1), L("ss", 2), seed, 20, 7.5, "normal")
add("up", "Trellis2UpsampleStage", positive=L("ss"), negative=L("ss", 1), shape_latent=L("k2"), vae=L("svae"), target_resolution=int(size))
ks("k3", L("rs2"), L("up"), L("up", 1), L("up", 2), seed, 12, 7.5, "simple")
top, lat = ("ss", "k2") if size == "512" else ("up", "k3")   # small things do without the finer second round
if top == "ss": del g["up"], g["k3"]
add("sh", "VaeDecodeShapeTrellis", samples=L(lat), vae=L("svae")); add("ts", "Trellis2TextureStage", positive=L(top), negative=L(top, 1), shape_latent=L(lat))
ks("k4", L("unet"), L("ts"), L("ts", 1), L("ts", 2), seed + 1, 12, 1., "normal"); add("col", "VaeDecodeTextureTrellis", samples=L("k4"), vae=L("tvae"), shape_subdivides=L("sh", 1))
add("re", "RemeshMesh", mesh=L("sh"), resolution=640, sign_mode="solid", **{"sign_mode.fill": float(fill), "sign_mode.qef": False}, band=1., project_back=0., fix_poles=False, smooth_iters=10, drop_small_components=0.01, precluster_max_verts=20000000)
add("de", "DecimateMesh", mesh=L("re"), target_face_count=faces, placement_mode="qem", **{"placement_mode.line_quadric_weight": 0., "placement_mode.feature_edge_quadric_weight": 0., "placement_mode.feature_edge_min_dihedral_deg": 30., "placement_mode.clamp_v_to_edge": True})
add("sn", "MeshSmoothNormals", mesh=L("de"), crease_angle=180.); add("uv", "UnwrapMesh", mesh=L("sn"), segmenter="pec", resolution=tex, padding=2, weld_distance=0.0002)
add("bt", "BakeTextureFromVoxel", mesh=L("uv"), voxel_colors=L("col"), reference_mesh=L("sh"), texture_size=tex)
add("ao", "BakeAmbientOcclusion", low_poly=L("uv"), high_poly=L("re"), resolution=1024, samples=64, max_distance=0.5, strength=1., bias=0.01)
add("ap", "ApplyTextureToMesh", mesh=L("uv"), base_color=L("bt"), metallic=L("bt", 1), roughness=L("bt", 2), occlusion=L("ao"))
add("fs", "MeshSmoothNormals", mesh=L("ap"), crease_angle=50.); add("out", "SaveGLB", mesh=L("fs"), filename_prefix=f"{tag}/{name}")
def call(p, b=None):
    try: return json.load(urllib.request.urlopen(urllib.request.Request(U + p, json.dumps(b).encode() if b else None, {"Content-Type": "application/json"})))
    except urllib.error.HTTPError as e: sys.exit(e.read().decode()[:1500])
t = time.time(); i = call("/prompt", {"prompt": g})["prompt_id"]
while not (h := call("/history/" + i)): time.sleep(2)
s = h[i]["status"]
if s["status_str"] != "success": sys.exit(f"HATA {name} " + str([m[1].get("exception_message", "")[:300] for m in s["messages"] if "error" in m[0]]))
f = sorted(glob.glob(f"{C}/output/{tag}/{name}*.glb"), key=os.path.getmtime)[-1]; os.makedirs(f"{H}/ham", exist_ok=True); shutil.move(f, f"{H}/ham/{name}.glb")
shutil.rmtree(f"{C}/output/{tag}", ignore_errors=True); os.remove(f"{C}/input/{tag}.png")
print(name, round(time.time() - t), "s", os.path.getsize(f"{H}/ham/{name}.glb") >> 10, "KB", flush=True)
