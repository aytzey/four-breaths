"""Makes everything in engine/Content from its sources: materials, models, pictures of the interface, sounds. Run by tools/ue.sh import, in the editor without a window.
Only what is new or changed is made again. Content is never edited by hand."""
import array, glob, hashlib, json, math, os, struct, unreal

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
mel, tools, lib = unreal.MaterialEditingLibrary, unreal.AssetToolsHelpers.get_asset_tools(), unreal.EditorAssetLibrary
Out, P = unreal.CustomMaterialOutputType, unreal.MaterialProperty
SEEN = f"{ROOT}/engine/Saved/imported.json"
seen = json.load(open(SEEN)) if os.path.exists(SEEN) else {}
stamp = lambda *files: hashlib.md5(b"".join(open(f, "rb").read() for f in files)).hexdigest()
def fresh(key, path, mark):
    """True when it has to be made again."""
    if seen.get(key) == mark and lib.does_asset_exist(path): return False
    seen[key] = mark
    return True
def done():
    os.makedirs(os.path.dirname(SEEN), exist_ok=True); json.dump(seen, open(SEEN, "w"))

# ---------------------------------------------------------------- materials
class Paint:
    """A material whose work is done in one or more pieces of HLSL. Inputs: name -> expression."""
    def __init__(s, name, **props):
        path = f"/Game/Paint/{name}"
        s.m = unreal.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(name, "/Game/Paint", unreal.Material, unreal.MaterialFactoryNew())
        s.path, s.y = path, 0
        mel.delete_all_material_expressions(s.m)
        for k, v in props.items(): s.m.set_editor_property(k, v)
    def add(s, cls, **props):
        e = mel.create_material_expression(s.m, cls, -900, s.y); s.y += 120
        for k, v in props.items(): e.set_editor_property(k, v)
        return e
    def number(s, name, value): return s.add(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=value)
    def color(s, name, *rgba): return s.add(unreal.MaterialExpressionVectorParameter, parameter_name=name, default_value=unreal.LinearColor(*rgba))
    def picture(s, name, default="/Engine/EngineResources/WhiteSquareTexture"): return s.add(unreal.MaterialExpressionTextureObjectParameter, parameter_name=name, texture=unreal.load_asset(default))
    def uv(s, i=0): return s.add(unreal.MaterialExpressionTextureCoordinate, coordinate_index=i)
    def own(s, i, default=0): return s.add(unreal.MaterialExpressionPerInstanceCustomData, data_index=i, const_default_value=default)
    def code(s, out, text, vertex=False, **pins):
        c = mel.create_material_expression(s.m, unreal.MaterialExpressionCustom, -400, s.y)
        inputs = []
        for n in pins:
            i = unreal.CustomInput(); i.set_editor_property("input_name", n); inputs.append(i)
        c.set_editor_property("inputs", inputs)
        c.set_editor_property("output_type", {1: Out.CMOT_FLOAT1, 2: Out.CMOT_FLOAT2, 3: Out.CMOT_FLOAT3, 4: Out.CMOT_FLOAT4}[out])
        c.set_editor_property("include_file_paths", ["/Nefes/Nefes.ush"])
        c.set_editor_property("code", text)
        for n, (e, pin) in {k: v if isinstance(v, tuple) else (v, "") for k, v in pins.items()}.items(): assert mel.connect_material_expressions(e, pin, c, n), n
        return c
    def to(s, prop, e, pin=""): assert mel.connect_material_property(e, pin, prop), prop
    def save(s): mel.recompile_material(s.m); lib.save_asset(s.path)

def paint_files():
    """Every paints_*.py beside this file has a function paints()."""
    for f in sorted(glob.glob(f"{ROOT}/engine/Tools/paints_*.py")):
        if fresh("paint/" + os.path.basename(f), "/Game/Paint/Prop", stamp(os.path.abspath(__file__), f, *sorted(glob.glob(f"{ROOT}/engine/Shaders/*") + glob.glob(f"{ROOT}/assets/world/*")))):
            space = dict(Paint=Paint, unreal=unreal, mel=mel, lib=lib, tools=tools, P=P, ROOT=ROOT); exec(compile(open(f).read(), f, "exec"), space); space["paints"]()

# ---------------------------------------------------------------- models
def simpler(mesh, name, far):
    """What is far away is drawn with a third and a tenth of the faces. Each copy chooses for itself. far: the coarser bodies a model brings along (people, tools/bind.py; from which size on, stands in Life/NefesFolk.cpp; the fern, tools/blades.py), or nothing."""
    unreal.load_module("StaticMeshEditor"); editor = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    for m in [mesh] * bool(far) + far: b = editor.get_lod_build_settings(m, 0); b.set_editor_property("generate_lightmap_u_vs", False); b.set_editor_property("remove_degenerates", False); editor.set_lod_build_settings(m, 0, b)      # UV 1 and 2 are no light maps
    # Nanite comes along with every import and with it a thinned body for cards without, which is all the game would ever draw: buildings lose their edges and people mix up their bones.
    o = editor.get_nanite_settings(mesh); was = mesh.get_num_triangles(0); o.set_editor_property("enabled", False); editor.set_nanite_settings(mesh, o, True); n = mesh.get_num_triangles(0); unreal.log_warning(f"Nefes: {name} {n} triangles, {was} with Nanite")
    for i, m in enumerate(far): assert editor.set_lod_from_static_mesh(mesh, i + 1, m, 0, True) == i + 1, name
    if far: unreal.log_warning(f"Nefes: {name} has {[mesh.get_num_triangles(i) for i in range(len(far) + 1)]} triangles, {[editor.get_num_uv_channels(mesh, i) for i in range(len(far) + 1)]} maps")
    if far and name.startswith("doga_"): assert editor.set_lod_screen_sizes(mesh, [1, .07]), name      # a fern from 80 m on: 60 dots
    heap = name.startswith(("esya_", "elde_"))      # small, but they lie and are carried by the hundred
    if far or n < 900 and not heap: return
    o = unreal.StaticMeshReductionOptions(auto_compute_lod_screen_size=False, reduction_settings=[unreal.StaticMeshReductionSettings(percent_triangles=a, screen_size=b) for a, b in ([(1, 1), (.35, .06), (.06, .02)] if heap else [(1, 1), (.35, .3), (.12, .11)])])
    editor.set_lods_with_notification(mesh, o, heap)      # at once, or the line below counts only the first level; the others are built when they are loaded
    if heap: unreal.log_warning(f"Nefes: {name} from far {[mesh.get_num_triangles(i) for i in range(mesh.get_num_lods())]} triangles")
def under_sky(f, out):
    """A copy of a model that knows of every corner how open it is to the sky (its vertex colour): no snow on the shelves and floors under a roof."""
    b = open(f, "rb").read(); n = struct.unpack("<I", b[12:16])[0]; j = json.loads(b[20:20 + n]); data = bytearray(b[28 + n:]); S = .12; top = {}; todo = []
    def read(i, kind, wide):
        a = j["accessors"][i]; v = j["bufferViews"][a["bufferView"]]; assert "byteStride" not in v or v["byteStride"] == struct.calcsize(kind) * wide
        o = v.get("byteOffset", 0) + a.get("byteOffset", 0); return array.array(kind, bytes(data[o:o + a["count"] * wide * struct.calcsize(kind)]))
    for m in j["meshes"]:
        for p in m["primitives"]:
            v = read(p["attributes"]["POSITION"], "f", 3); i = read(p["indices"], {5123: "H", 5125: "I"}[j["accessors"][p["indices"]]["componentType"]], 1); todo.append((p, v))
            for t in range(0, len(i), 3):      # the highest face over each cell of 12 cm
                q = [v[3 * k:3 * k + 3] for k in i[t:t + 3]]; far = max(math.dist(q[a], q[a - 1]) for a in range(3)); s = max(1, math.ceil(far / S * 1.5))
                for a in range(s + 1):
                    for c in range(s + 1 - a):
                        w = (a / s, c / s, 1 - (a + c) / s); x, y, z = (sum(w[k] * q[k][e] for k in range(3)) for e in range(3)); k = (x // S, z // S); top[k] = max(top.get(k, -9), y)
    for p, v in todo:
        o = bytearray()
        for k in range(0, len(v), 3):
            x, y, z = v[k:k + 3]; x //= S; z //= S; free = sum(top.get((x + a, z + c), -9) < y + .4 for a in (-1, 0, 1) for c in (-1, 0, 1)) * 255 // 9; o += bytes((free, free, free, 255))
        j["bufferViews"].append(dict(buffer=0, byteOffset=len(data), byteLength=len(o))); data += o
        j["accessors"].append(dict(bufferView=len(j["bufferViews"]) - 1, componentType=5121, normalized=True, count=len(v) // 3, type="VEC4")); p["attributes"]["COLOR_0"] = len(j["accessors"]) - 1
    j["buffers"][0]["byteLength"] = len(data); t = json.dumps(j).encode(); t += b" " * (-len(t) % 4)
    open(out, "wb").write(struct.pack("<4sIII4s", b"glTF", 2, 28 + len(t) + len(data), len(t), b"JSON") + t + struct.pack("<I4s", len(data), b"BIN\0") + data)
def model(f):
    name = os.path.basename(f).rsplit(".", 1)[0]
    if not fresh("mesh/" + name, f"/Game/Mesh/{name}", stamp(f) + ("5" if name.startswith("insan_") else "4" if name.startswith(("hayvan_", "doga_")) else "7" if name.startswith(("esya_", "elde_")) else "6")): return False
    box = f"/Game/Import/{name}"
    lib.delete_directory(box)
    t = unreal.AssetImportTask(); file = f
    if not name.startswith(("insan_", "hayvan_", "doga_")): file = f"{ROOT}/build/sky/{name}.glb"; os.makedirs(os.path.dirname(file), exist_ok=True); under_sky(f, file)
    for k, v in dict(filename=file, destination_path=box, automated=True, replace_existing=True, save=False).items(): t.set_editor_property(k, v)
    tools.import_asset_tasks([t])
    if file != f: os.remove(file)
    all = [unreal.load_asset(a.split(".")[0]) for a in lib.list_assets(box, True)]
    mesh, *far = sorted((a for a in all if isinstance(a, unreal.StaticMesh)), key=lambda a: a.get_name()) or [None]; tex = [a for a in all if isinstance(a, unreal.Texture2D)]
    if not mesh: unreal.log_error(f"Nefes: no mesh in {name}"); seen.pop("mesh/" + name); return False
    for kind in ("", "M_", "T_"):
        if lib.does_asset_exist(f"/Game/Mesh/{kind}{name}"): lib.delete_asset(f"/Game/Mesh/{kind}{name}")
    inst = tools.create_asset(f"M_{name}", "/Game/Mesh", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(inst, unreal.load_asset("/Game/Paint/" + ("Folk" if name.startswith("insan_") else "Beast" if name.startswith("hayvan_") else "Plant" if name.startswith("doga_") else "Prop")))
    if tex:
        lib.rename_loaded_asset(tex[0], f"/Game/Mesh/T_{name}")
        mel.set_material_instance_texture_parameter_value(inst, "Color", tex[0])
    for i in range(len(mesh.get_editor_property("static_materials"))): mesh.set_material(i, inst)
    simpler(mesh, name, far)
    lib.rename_loaded_asset(mesh, f"/Game/Mesh/{name}")
    lib.save_directory("/Game/Mesh"); lib.delete_directory(box)
    return True

# ---------------------------------------------------------------- pictures and sounds
def plain(kind, files, folder, dress=None):
    jobs = []
    for f in files:
        name = os.path.basename(f).rsplit(".", 1)[0]
        if not fresh(f"{kind}/{name}", f"{folder}/{name}", stamp(f)): continue
        t = unreal.AssetImportTask()
        for k, v in dict(filename=f, destination_path=folder, automated=True, replace_existing=True, save=True).items(): t.set_editor_property(k, v)
        jobs.append((t, name))
    tools.import_asset_tasks([t for t, _ in jobs])
    for _, name in jobs:
        a = unreal.load_asset(f"{folder}/{name}")
        if a and dress: dress(a); lib.save_loaded_asset(a)
        if not a: unreal.log_error(f"Nefes: {name} did not come in"); seen.pop(f"{kind}/{name}")
    return len(jobs)
def ui(t):
    for k, v in dict(compression_settings=unreal.TextureCompressionSettings.TC_EDITOR_ICON, lod_group=unreal.TextureGroup.TEXTUREGROUP_UI, mip_gen_settings=unreal.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE).items(): t.set_editor_property(k, v)

paint_files()
models = sum(model(f) for f in sorted(glob.glob(f"{ROOT}/art/mesh/*.glb")))
pictures = plain("ui", sorted(glob.glob(f"{ROOT}/assets/ui/*.png")), "/Game/UI", ui)
sounds = plain("audio", sorted(glob.glob(f"{ROOT}/assets/audio/*.ogg") + glob.glob(f"{ROOT}/assets/audio/*.wav")), "/Game/Audio")
done()
unreal.log_warning(f"Nefes: {models} models, {pictures} pictures, {sounds} sounds are new")
# What no source makes any more stays in Content and goes into the next pack (15 models of another branch did). It is said, not deleted: the folder may belong to a tree with other sources tomorrow.
for folder, kinds, heads in (("/Game/Mesh", ("art/mesh/*.glb",), ("", "M_", "T_")), ("/Game/UI", ("assets/ui/*.png",), ("",)), ("/Game/Audio", ("assets/audio/*.ogg", "assets/audio/*.wav"), ("",))):
    made = {h + os.path.basename(f).rsplit(".", 1)[0] for k in kinds for f in glob.glob(f"{ROOT}/{k}") for h in heads}
    left = sorted({a.split("/")[-1].split(".")[0] for a in lib.list_assets(folder, False)} - made)
    if left: unreal.log_warning(f"Nefes: WITHOUT A SOURCE, and packed all the same, {len(left)} in {folder}: {' '.join(left)}")
