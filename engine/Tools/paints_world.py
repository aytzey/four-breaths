"""Materials of the valley; read by import.py, which gives Paint, unreal, mel, lib, tools, P and ROOT. Pictures come from assets/world. Their work is done in engine/Shaders/Valley.ush."""
import glob, os

Out = unreal.CustomMaterialOutputType
KINDS = "yer_cimen yer_yosun yer_bazalt yer_asi yer_solgun yer_buz yer_kum yer_tas yer_yol yer_orman".split()      # the order is that of NefesGround and World/NefesGround.cpp
WALLS = "duvar_kaya duvar_bazalt duvar_buz duvar_asi duvar_solgun".split()

def world_numbers():
    """What the hour, the year and the weather say to every material: /Game/Paint/World, set by World/NefesSky.cpp.
    Its names stay as they are when they are the same, so that materials of others that read it stay whole."""
    want = {"Sun": (.5, .3, .8, 1), "SunColor": (1, .9, .75, 0), "Top": (.2, .45, .8, 0), "Low": (.75, .85, .95, .6), "Year": (0, 0, 0, 0), "Air": (.4, 0, 0, 0), "Awake": (0, 0, 0, 0), "Breath": (0, 0, 0, 0), "Eye": (0, 0, 1, 0), "Gust": (0, 0, 0, 0), "Gust2": (0, 0, 0, 0), "Warm": (0, 0, 0, 0)}
    path = "/Game/Paint/World"
    c = unreal.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset("World", "/Game/Paint", unreal.MaterialParameterCollection, unreal.MaterialParameterCollectionFactoryNew())
    if [str(v.get_editor_property("parameter_name")) for v in c.get_editor_property("vector_parameters")] != list(want):
        all = []
        for name, v in want.items():
            q = unreal.CollectionVectorParameter(); q.set_editor_property("parameter_name", name); q.set_editor_property("default_value", unreal.LinearColor(*v)); all.append(q)
        c.set_editor_property("vector_parameters", all); lib.save_loaded_asset(c)
    return c

def pictures():
    jobs = []
    for f in sorted(glob.glob(f"{ROOT}/assets/world/*.*")):
        t = unreal.AssetImportTask()
        for k, v in dict(filename=f, destination_path="/Game/Paint", automated=True, replace_existing=True, save=False).items(): t.set_editor_property(k, v)
        jobs.append(t)
    tools.import_asset_tasks(jobs)
    for f in jobs:
        a = unreal.load_asset("/Game/Paint/" + os.path.basename(f.get_editor_property("filename")).rsplit(".", 1)[0]); name = a.get_name()
        a.set_editor_property("never_stream", True); a.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD)
        # A bluish picture of ice is taken for a map of slopes.
        a.set_editor_property("srgb", True); a.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT)
        if name in ("dalga", "firca"): a.set_editor_property("srgb", False)
        if name == "dalga": a.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP)
        lib.save_loaded_asset(a)
    path = "/Game/Paint/Yerler"
    a = unreal.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset("Yerler", "/Game/Paint", unreal.Texture2DArray, unreal.Texture2DArrayFactory())
    a.set_editor_property("source_textures", [])      # the same list again would change nothing
    a.set_editor_property("source_textures", [unreal.load_asset(f"/Game/Paint/{k}") for k in KINDS])
    a.set_editor_property("address_x", unreal.TextureAddress.TA_WRAP); a.set_editor_property("address_y", unreal.TextureAddress.TA_WRAP)
    a.set_editor_property("never_stream", True); a.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD)
    lib.save_loaded_asset(a)

def paints():
    numbers = world_numbers(); pictures()
    add = lambda cls, **k: lambda p: p.add(cls, **k)
    at = lambda p, **k: p.add(unreal.MaterialExpressionWorldPosition, **k)
    up, eye, time = add(unreal.MaterialExpressionVertexNormalWS), add(unreal.MaterialExpressionCameraPositionWS), add(unreal.MaterialExpressionTime)
    pic = lambda p, name, file, **k: p.add(unreal.MaterialExpressionTextureObjectParameter, parameter_name=name, texture=unreal.load_asset(f"/Game/Paint/{file}"), **k)
    raw = lambda p, name: pic(p, name, "dalga", sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)      # a texture made while playing, or the noise itself
    whole = lambda p, name, *v: (p.color(name, *v), "RGBA")
    def of(p, *names):
        r = {}
        for name in names:
            e = p.add(unreal.MaterialExpressionCollectionParameter); e.set_editor_property("collection", numbers); e.set_editor_property("parameter_name", name); r[name] = e
        return r
    def join(p, *pins):
        """Several numbers as one."""
        last = pins[0]
        for q in pins[1:]:
            a = p.add(unreal.MaterialExpressionAppendVector); q = q if isinstance(q, tuple) else (q, ""); last = last if isinstance(last, tuple) else (last, "")
            assert mel.connect_material_expressions(*last, a, "A") and mel.connect_material_expressions(*q, a, "B"); last = a
        return last
    def dye(p): v = p.add(unreal.MaterialExpressionVertexColor); return join(p, v, (v, "A"))
    leafdye = lambda p: p.code(4, "return float4(pow(abs(C.rgb), 2.2), C.a);", C=dye(p))      # the engine keeps the corners of static meshes as sRGB
    def part(p, e, mask):
        m = p.add(unreal.MaterialExpressionComponentMask, r="r" in mask, g="g" in mask, b="b" in mask, a="a" in mask)
        assert mel.connect_material_expressions(e, "", m, ""); return m
    def also(c, name):
        """A second colour out of the same piece of code."""
        o = unreal.CustomOutput(); o.set_editor_property("output_name", name); o.set_editor_property("output_type", Out.CMOT_FLOAT3); c.set_editor_property("additional_outputs", [o])
    flat = dict(shading_model=unreal.MaterialShadingModel.MSM_UNLIT)
    veil = dict(flat, blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT)
    light = ("Sun", "SunColor", "Top", "Low")

    # The town's lamps (Life/NefesGlow) lie on whatever is near them.
    lamps = lambda p: dict(Isik=pic(p, "Isik", "Isik", sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR), SunColor=of(p, "SunColor")["SunColor"])
    end = "Glow = ICE; [branch] if (SunColor.w > .02) Glow += C * NefesLamps(Isik, IsikSampler, At);\nreturn C;"
    for name, walls, held in (("Ground", 0, 0), ("GroundHand", 0, 1), ("Wall", 1, 0)):
        p = Paint(name, fully_rough=True, used_with_instanced_static_meshes=bool(walls))
        pins = dict(Kinds=pic(p, "Kinds", "Yerler"), A=raw(p, "A"), B=raw(p, "B"), Wave=raw(p, "Wave"), Tone=raw(p, "Tone"), Signs=raw(p, "Signs"), Brush=pic(p, "Brush", "firca", sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR), At=at(p), Up=up(p), Dye=dye(p), Window=whole(p, "Window", 0, 0, 1 / 128, 1), Time=time(p), **lamps(p), **of(p, "Year", "Air", "Low", "Sun", "Warm", "Gust", "Gust2", "Breath"))
        code = "float Paved; float3 C = NefesGround(Kinds, KindsSampler, A, ASampler, B, BSampler, Tone, ToneSampler, At, Window, Paved); float Ever = 0; Year = NefesThaw(Year, At, Warm); C = NefesMeadow(C, Brush, BrushSampler, Wave, WaveSampler, NefesTile(At), Year);\n"
        if walls:
            pins.update(Wall=pic(p, "Wall", "duvar_kaya"), Snow=p.number("Snow", 0), **of(p, "Top"))
            code += "const float Rock = saturate((.74 - min(Up.z, max(abs(normalize(cross(ddx(At), ddy(At))).z) + .1, Up.z - .12))) * 4 + dot(C, .333) * .5 - .15); C = lerp(C, NefesWall(Wall, WallSampler, At, Up, Window.w * (Snow > 1 ? .6 : 1)), Rock); Ever = Snow * saturate((.985 - Up.z) * 16);\n"
        code += """const float Beyond = NefesBeyond(NefesTile(At));
[branch] if (Breath.z > .5 && Beyond < 1)
{
	float4 S = NefesSigns(Signs, SignsSampler, NefesTile(At)); S.rg = lerp(S.rg, float2(.5, 0), Beyond);
	C = lerp(NefesSoil(C, S, Wave.SampleLevel(WaveSampler, NefesTile(At) * .13, 0).b * .6 + Wave.SampleLevel(WaveSampler, NefesTile(At) * .41, 0).b * .4, Paved), C, ROCK);      // a wall of rock is no mud
	if (Breath.z > 1.5) Year.w = lerp(1.2 * (1 - exp(-10 * S.b * S.b)), Year.w, Beyond);
}
C *= lerp(float3(1, 1, 1), Dye.rgb * 2, .85) * lerp(float3(.42, .40, .52), 1, Dye.a);
C = NefesYear(C, float4(Year.xyz, Year.w * (1 - .26 * Paved)), Up.z, dot(C, .333), Ever, Wave.Sample(WaveSampler, NefesTile(At) * float2(.09, .17)).b * .6 + Wave.Sample(WaveSampler, NefesTile(At) * .031).b * .4);      // where one walks less snow stays
C = NefesLaid(C, At, Time, Gust, Gust2);
const float Wet = saturate((.42 - At.z / 100) * 2.6) * saturate(At.z / 100 + 3) + Air.y * .5;
C *= lerp(1, float3(.60, .63, .68), saturate(Wet)) * NefesShade(Wave, WaveSampler, At, Time, Low.a, Sun.w);
""".replace("ROCK", "Rock" if walls else "0")
        if held or walls:
            pins.update(Field=raw(p, "Field"))
            code += "[branch] if (Breath.x > .01 && Window.w >= 1) { const float4 F = NefesBreath(Field, FieldSampler, NefesTile(At), Time, Breath.x); C = lerp(C, C * .35 + F.rgb * .65, F.a); }\n"
        # Deep snow lifts the ground itself: who stands in it is in it to the knees.
        p.to(P.MP_WORLD_POSITION_OFFSET, p.code(3, "if (Breath.z < 1.5) return 0; const float S = NefesSigns(Signs, SignsSampler, NefesTile(At)).b; return float3(0, 0, S * S * 100 * (1 - NefesBeyond(NefesTile(At))));", Signs=pins["Signs"], At=pins["At"], Breath=pins["Breath"]))
        # Ice lets the light of the sky through.
        c = p.code(3, code + end.replace("ICE", "Snow > 1 ? C * Rock * (Top.rgb * .8 + Low.rgb * .35) : 0" if walls else "0"), **pins); also(c, "Glow"); p.to(P.MP_BASE_COLOR, c); p.to(P.MP_EMISSIVE_COLOR, c, "Glow"); p.save()

    p = Paint("Water", fully_rough=True)
    c = p.code(3, """float3 N; float4 C = NefesWater(Height, HeightSampler, Wave, WaveSampler, Kinds, KindsSampler, At, Eye, Dye, Time, Deep, Shallow, N);
// Foul water is dull and olive, and a skin lies on it.
[branch] if (Breath.z > .5) { const float2 T = NefesTile(At); const float Foul = smoothstep(.08, .6, max(abs(T.x - 64), abs(T.y - 64)) < 64 ? NefesSigns(Signs, SignsSampler, T).g : 0); C.rgb = lerp(C.rgb, lerp(float3(.095, .102, .045), float3(.19, .20, .095), smoothstep(.40, .70, Wave.SampleLevel(WaveSampler, T * .23 + Time * .002, 0).b * .65 + Wave.SampleLevel(WaveSampler, T * .57 - Time * .003, 0).b * .35)), Foul * .85); C.a *= 1 - .7 * Foul; }
Glow = C.a * lerp(Low.rgb, Top.rgb, .85) + SunColor.rgb * NefesGlitter(At, Eye, N, Sun.xyz) * lerp(1.6, .5, SunColor.w);
// Lamps break into golden pieces on the waves that lean towards the eye; beside a blaze they stay gold on dark water and don't become white.
[branch] if (SunColor.w > .02) { const float3 L = NefesLamps(Isik, IsikSampler, At + float3(N.xy, 0) * 900); Glow += L / (1 + 2 * max(L.r, max(L.g, L.b))) * lerp(.12, 1, smoothstep(-.10, .22, dot(N.xy, normalize(Eye.xy - At.xy)))) * 1.4; }
return C.rgb * (1 - C.a * .6) * NefesShade(Wave, WaveSampler, At, Time, Low.a, Sun.w);""",
               Height=raw(p, "Height"), Wave=raw(p, "Wave"), Signs=raw(p, "Signs"), Kinds=pic(p, "Kinds", "Yerler"), At=at(p), Eye=eye(p), Dye=dye(p), Time=time(p), Deep=p.color("Deep", .008, .042, .120, 1), Shallow=p.color("Shallow", .035, .22, .27, 1), **lamps(p), **of(p, "Sun", "Top", "Low", "Breath"))
    also(c, "Glow"); p.to(P.MP_BASE_COLOR, c); p.to(P.MP_EMISSIVE_COLOR, c, "Glow"); p.save()

    p = Paint("Sky", two_sided=True, is_sky=True, **flat)
    p.to(P.MP_EMISSIVE_COLOR, p.code(3, "return NefesSky(Cloud, CloudSampler, Near, NearSampler, Far, FarSampler, Wave, WaveSampler, normalize(At - Eye), Time, Sun, SunColor, Top, Low, Awake);",
         Cloud=pic(p, "Cloud", "gok_bulut"), Near=pic(p, "Near", "dag1"), Far=pic(p, "Far", "dag2"), Wave=raw(p, "Wave"), At=at(p), Eye=eye(p), Time=time(p), **of(p, *light, "Awake"))); p.save()

    def soft(p, c, thick=0):
        """thick: cm over which it fades before what stands behind it."""
        p.to(P.MP_EMISSIVE_COLOR, part(p, c, "rgb")); a = part(p, c, "a")
        if thick: d = p.add(unreal.MaterialExpressionDepthFade); assert mel.connect_material_expressions(a, "", d, "Opacity") and mel.connect_material_expressions(thick, "", d, "FadeDistance"); a = d
        p.to(P.MP_OPACITY, a); p.save()
    p = Paint("Clouds", **veil)
    p.to(P.MP_WORLD_POSITION_OFFSET, p.code(3, "return NefesCloudRise(Wave, WaveSampler, At, Time);", Wave=raw(p, "Wave"), At=at(p), Time=time(p)))
    soft(p, p.code(4, "return NefesClouds(Height, HeightSampler, Wave, WaveSampler, At, Eye, Time, Sun, SunColor, Top.rgb, Low.rgb);", Height=raw(p, "Height"), Wave=raw(p, "Wave"), At=at(p), Eye=eye(p), Time=time(p), **of(p, *light)))
    p = Paint("Stream", **veil)
    soft(p, p.code(4, "return NefesStream(Wave, WaveSampler, Uv, Dye, Time, Sun, SunColor, Top.rgb, Low.rgb);", Wave=raw(p, "Wave"), Uv=p.uv(), Dye=dye(p), Time=time(p), **of(p, *light)))
    p = Paint("Lava", **flat)
    p.to(P.MP_EMISSIVE_COLOR, p.code(3, "return NefesLava(Wave, WaveSampler, At, Uv, Dye, Time, SunColor.w);", Wave=raw(p, "Wave"), At=at(p), Uv=p.uv(), Dye=dye(p), Time=time(p), **of(p, "SunColor"))); p.save()

    p = Paint("Puff", two_sided=True, used_with_instanced_static_meshes=True, **veil)
    who = join(p, *(p.own(i) for i in range(4)))
    p.to(P.MP_WORLD_POSITION_OFFSET, p.code(3, "return NefesPuffMove(Uv, Who, At - Eye, Time, Air);", At=at(p), Eye=eye(p), Uv=p.uv(), Who=who, Time=time(p), **of(p, "Air")))
    soft(p, p.code(4, "return NefesPuff(Wave, WaveSampler, Uv, Who, Whose, Awake, Time, Sun, SunColor, Top.rgb, Low.rgb, Air);", Wave=raw(p, "Wave"), Uv=p.uv(), Who=who, Whose=p.own(4), Time=time(p), **of(p, *light, "Air", "Awake")), p.code(1, "return Kind > 4.5 ? 900 : 120;", Kind=p.own(3)))
    p = Paint("Drops", two_sided=True, **veil)
    p.to(P.MP_WORLD_POSITION_OFFSET, p.code(3, "return NefesDrop(At, Uv, pow(abs(Luck), 2.2), Eye, Time, Move, Dye.a, Air);", At=at(p), Uv=p.uv(), Luck=p.add(unreal.MaterialExpressionVertexColor), Eye=eye(p), Time=time(p), Move=whole(p, "Move", 1, .03, .03, 0), Dye=whole(p, "Dye", 1, 1, 1, 1), **of(p, "Air")))
    soft(p, p.code(4, "return float4(NefesSoftLight(Dye.rgb, Sun, SunColor, Top.rgb, Low.rgb) * 1.15, saturate((1 - length(Uv * float2(1, Move.x > 5 ? .8 : 1))) * 3) * (Move.x > 5 ? .34 : .9));", Uv=p.uv(), Dye=whole(p, "Dye", 1, 1, 1, 1), Move=whole(p, "Move", 1, .03, .03, 0), **of(p, *light)))

    # Plants: a picture (or none) times the colour of the corners. Own numbers: 0 white with blossom in spring (-1: snow lies on it all year; 2: once the source of Kaya is awake; 3: a stone that floats once the source of Esin is), 1 a little lighter or darker than its brothers.
    p = Paint("Plant", fully_rough=True, used_with_instanced_static_meshes=True)
    here = p.add(unreal.MaterialExpressionLocalPosition, included_offsets=unreal.PositionIncludedOffsets.EXCLUDE_OFFSETS, local_origin=unreal.LocalPositionOrigin.INSTANCE)
    turned = p.add(unreal.MaterialExpressionTransform, transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_INSTANCE, transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
    assert mel.connect_material_expressions(here, "", turned, "")
    p.to(P.MP_WORLD_POSITION_OFFSET, p.code(3, "if (Bloom > 2.5) return float3(0, 0, (Awake.w - 1) * 3600 + sin(Time * .35 + Shade * 40) * 70); return NefesSway(At, High.z, Time, Air, Gust, Gust2) - From * (1 - NefesAside(At - From, Eye, Breath.y) * (1 - (Low > 0 && Breath.z > 1.5 ? NefesUnder(Signs, SignsSampler, At - From) : 0)));", Low=p.number("Low", 0), Signs=raw(p, "Signs"), At=at(p), High=here, From=turned, Bloom=p.own(0), Shade=p.own(1, .5), Time=time(p), **of(p, "Air", "Eye", "Breath", "Awake", "Gust", "Gust2")))
    c = p.code(3, """float3 C = Color.Sample(ColorSampler, Uv).rgb * Dye.rgb * (.86 + .28 * Shade);
// What is leaf: green, gold, and the dark blue of firs; not bark, stone or ice.
const float Leaf = saturate(max(max(NefesGreen(C), (C.g - C.b * 2.6) * 12), (C.b - C.r * 1.2) * 40 * step(dot(C, .333), .14))), Dab = NefesDabs(Brush, BrushSampler, Still, Up, length(At - Eye));
C *= lerp(1 + (Dab - .5) * .3, (1 + (Dab - .5) * 2.1) * lerp(float3(.84, .95, 1.08), float3(1.10, 1.03, .84), saturate(Dab * 2.4 - .7)) * (.80 + .28 * saturate(Up.z)), Leaf);
C = lerp(C, dot(C, float3(.4, .5, .1)) * float3(.86, .90, .55), NefesGreen(C) * .5);      // leaves: greyer than their pictures and darker than the grass
C = lerp(C, lerp(float3(.34, .10, .15), float3(1.0, .72, .68), saturate(Dab * 1.8 - .30)) * (.72 + .28 * saturate(Up.z)), Leaf * NefesGreen(C) * saturate(Bloom < 1.5 ? Bloom * Year.x : Bloom < 2.5 ? Awake.z : 0) * .92);
C = NefesYear(C * 1.35 / (1 + 1.2 * dot(C, .333)), NefesThaw(Year, At, Warm), Up.z, .45 + .75 * Dab, Bloom < -.5 ? .66 : 0, Dab);      // the pictures of the models are darker than the ground
""" + end.replace("ICE", "C * (Top.rgb * .55 + Low.rgb * .10)"), At=at(p), Still=at(p, world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS), Eye=eye(p), Brush=pic(p, "Brush", "firca", sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR), Color=p.picture("Color"), Uv=p.uv(), Dye=leafdye(p), Bloom=p.own(0), Shade=p.own(1, .5), Up=up(p), **lamps(p), **of(p, "Year", "Awake", "Top", "Low", "Warm")); also(c, "Glow"); p.to(P.MP_BASE_COLOR, c); p.to(P.MP_EMISSIVE_COLOR, c, "Glow"); p.save()
    p = Paint("Tuft", fully_rough=True, used_with_instanced_static_meshes=True)
    uv = p.uv()
    p.to(P.MP_WORLD_POSITION_OFFSET, p.code(3, "return NefesBladeSway(At, Uv.y, Time, Air, Eye, Gust, Gust2) - float3(0, 0, Breath.z > 1.5 ? 50 * NefesUnder(Signs, SignsSampler, At) : 0);", Signs=raw(p, "Signs"), At=at(p), Uv=uv, Time=time(p), Eye=eye(p), **of(p, "Air", "Breath", "Gust", "Gust2")))
    c = p.code(3, "const float3 C = NefesLaid(NefesYear(Own * Dye.rgb * 1.47, NefesThaw(Year, At, Warm), .75, .3), At, Time, Gust, Gust2);\n" + end.replace("ICE", "0"), At=at(p), Own=join(p, *(p.own(i) for i in range(3))), Dye=leafdye(p), Time=time(p), **lamps(p), **of(p, "Year", "Warm", "Gust", "Gust2")); also(c, "Glow"); p.to(P.MP_BASE_COLOR, c); p.to(P.MP_EMISSIVE_COLOR, c, "Glow"); p.save()

    # The drawn line and the mist, over the whole picture (World/NefesSky.cpp). Rims before something farther away and edges where two walls or a roof meet get deeper in their own colour (NefesDrawn, NefesLife.ush); then mist lies down where the land is low.
    p = Paint("Line", material_domain=unreal.MaterialDomain.MD_POST_PROCESS, blendable_location=unreal.BlendableLocation.BL_SCENE_COLOR_BEFORE_DOF)
    seen = lambda what: (p.add(unreal.MaterialExpressionSceneTexture, scene_texture_id=what), "Color")
    p.to(P.MP_EMISSIVE_COLOR, p.code(3, "return NefesMist(NefesDrawn(Seen.rgb, GetViewportUV(Parameters)), Floor, FloorSampler, Wave, WaveSampler, At, Eye, Time, Breath.y, Sun, SunColor, Top.rgb, Low.rgb, Air, Signs, SignsSampler, Breath.z);", Signs=raw(p, "Signs"), Seen=seen(unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0), Deep=seen(unreal.SceneTextureId.PPI_SCENE_DEPTH), Floor=raw(p, "Floor"), Wave=raw(p, "Wave"), At=at(p), Eye=eye(p), Time=time(p), **of(p, *light, "Breath", "Air"))); p.save()
