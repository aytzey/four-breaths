"""Materials of buildings, people, animals, sparks and what the hand shows on the ground; read by import.py, which gives Paint, unreal, mel and P. The work is in engine/Shaders/NefesLife.ush.
Numbers each copy brings along (PerInstanceCustomData) are listed in Life/NefesMesh.h."""
import struct, zlib
E = unreal
def lamps():
    """/Game/Paint/Isik: black, 256 x 256; Life/NefesGlow.cpp paints the light of all lamps into it while the game runs."""
    part = lambda k, d: struct.pack(">I", len(d)) + k + d + struct.pack(">I", zlib.crc32(k + d)); f = "/tmp/Isik.png"; n = 256
    open(f, "wb").write(b"\x89PNG\r\n\x1a\n" + part(b"IHDR", struct.pack(">IIBBBBB", n, n, 8, 6, 0, 0, 0)) + part(b"IDAT", zlib.compress(b"\0" * (n * (n * 4 + 1)))) + part(b"IEND", b""))
    t = E.AssetImportTask()
    for k, v in dict(filename=f, destination_path="/Game/Paint", automated=True, replace_existing=True, save=False).items(): t.set_editor_property(k, v)
    tools.import_asset_tasks([t]); a = E.load_asset("/Game/Paint/Isik")
    for k, v in dict(srgb=False, compression_settings=E.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP, mip_gen_settings=E.TextureMipGenSettings.TMGS_NO_MIPMAPS, never_stream=True, address_x=E.TextureAddress.TA_CLAMP, address_y=E.TextureAddress.TA_CLAMP).items(): a.set_editor_property(k, v)
    lib.save_loaded_asset(a)
def paints():
    lamps()
    glows = lambda p: dict(Isik=p.add(E.MaterialExpressionTextureObjectParameter, parameter_name="Isik", texture=E.load_asset("/Game/Paint/Isik"), sampler_type=E.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR), World=p.add(E.MaterialExpressionWorldPosition))
    own = unreal.LocalPositionOrigin.INSTANCE
    # where the point lies on its own copy of the model, before anything moved it
    still = lambda p: p.add(E.MaterialExpressionLocalPosition, included_offsets=E.PositionIncludedOffsets.EXCLUDE_OFFSETS, local_origin=own)
    normal = lambda p: p.add(E.MaterialExpressionVertexNormalWS)
    eye = lambda p: p.add(E.MaterialExpressionCameraVectorWS)
    time = lambda p: p.add(E.MaterialExpressionTime)
    luck = lambda p: p.add(E.MaterialExpressionPerInstanceRandom)
    def moved(p, e):
        """A way in the model's own directions becomes one in the world."""
        t = p.add(E.MaterialExpressionTransform, transform_source_type=E.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_INSTANCE, transform_type=E.MaterialVectorCoordTransform.TRANSFORM_WORLD)
        assert mel.connect_material_expressions(e, "", t, ""); p.to(P.MP_WORLD_POSITION_OFFSET, t)
    def finish(p, dye, glow, n=None): p.to(P.MP_BASE_COLOR, dye); p.to(P.MP_EMISSIVE_COLOR, glow); p.to(P.MP_NORMAL, p.code(3, "return NefesSteps(normalize(N));", N=n or normal(p))); p.save()
    matt = dict(fully_rough=True, tangent_space_normal=False, used_with_instanced_static_meshes=True)
    picked = "float f = pow(1 - saturate(dot(N, V)), 2); e += float3(1, .62, .2) * Pick * (.02 + .8 * f) * (.85 + .15 * sin(T * 4));"

    for name in ("Prop", "Block"):
        p = Paint(name, **matt); at, cut = still(p), p.code(1, "return C > 0 ? C : 1e6;", C=p.own(2))
        color = dict(Color=p.picture("Color"), Uv=p.uv()) if name == "Prop" else dict(Dye=p.color("Color", .5, .5, .5, 1))
        ghost = (p.color("Ghost", 0, 0, 0, 0), "RGBA")   # what the hand holds
        read = "float3 c = NefesFolk(Color.Sample(ColorSampler, Uv).rgb, N.z, Folk, Luck);" if name == "Prop" else "float3 c = Dye.rgb;"
        # A house grows from the ground: what is above the cut lies on it as planks.
        dye = p.code(3, read + (" float m = NefesLamp(c); c = lerp(NefesDye(c), float3(.74, .42, .13) * (1 - .8 * NefesLitRoom(At, Luck, Lit)), m);" if name == "Prop" else " c = NefesDye(lerp(c, dot(c, .33), .45) * .8);") + """      // by day the amber is paper, at night nothing but light
            if (At.z > Cut) { float2 k = At.xy / float2(28, 190); c = float3(.50, .33, .18) * (.62 + .5 * NefesGrain(floor(k + float2(0, floor(k.x) * .37)))) * (frac(k.x) < .1 ? .5 : 1); }
            const float2 Lain = float2(At.x * .8 + At.y * .6, At.y * .8 - At.x * .6 + At.z * .7); float snow = Snow * smoothstep(.3, .8, Open) * smoothstep(.50, .66, N.z + (NefesNoise(Lain / 83) * .5 + NefesNoise(Lain.yx / 31 + 7) * .3 + NefesNoise(Lain / 11) * .2 - .5) * .5); c = lerp(c, float3(.55, .60, .68), snow);      // turned against the walls and in three sizes, or it lies like a chessboard
            c = NefesLine(NefesWash(c, At), N, V);
            return lerp(c, Ghost.rgb * (.35 + dot(c, .5)), Ghost.a);""", At=at, Cut=cut, Snow=p.own(4), Open=(p.add(E.MaterialExpressionVertexColor), "R"), N=normal(p), V=eye(p), Ghost=ghost, **color, **(dict(Lit=p.own(0), Luck=p.own(1), Folk=p.number("Folk", -1)) if name == "Prop" else {}))
        shine = "float m = NefesLamp(Color.Sample(ColorSampler, Uv).rgb) * (At.z < Cut) * NefesLitRoom(At, Luck, Lit); e += m * float3(1, .47, .075) * (.95 + .12 * sin(T * 2.3 + Luck * 30));" if name == "Prop" else ""
        glow = p.code(3, "float3 e = NefesEdge(C, N, V) + C * 1.8 * NefesLamps(Isik, IsikSampler, World) * saturate(1.15 - At.z / 430) * lerp(.8, saturate(2.6 - At.z / 60), saturate(N.z)); " + shine + picked + " return e + Ghost.rgb * Ghost.a * (.10 + .5 * f);", Ghost=ghost, C=dye, N=normal(p), V=eye(p), At=at, Lit=p.own(0), Luck=p.own(1), Pick=p.own(3), T=time(p), **glows(p), **(dict(color, Cut=cut) if name == "Prop" else {}))
        moved(p, p.code(3, "return float3(0, 0, min(0, Cut - At.z));", At=at, Cut=cut)); finish(p, dye, glow)

    # People: a corner goes where its bones go, and so does its normal. Sleeves and hems are seen from inside, too.
    p = Paint("Folk", two_sided=True, **matt); at = still(p)
    hangs = dict(Moves=p.add(E.MaterialExpressionTextureObjectParameter, parameter_name="Moves", texture=E.load_asset("/Game/Paint/Isik"), sampler_type=E.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR), A=p.uv(1), B=p.uv(2), Rows=p.number("Rows", 0), Was=p.own(1), Row=p.own(2), Into=p.own(3))
    moves = "NefesHangs(Moves, MovesSampler, A, B, Rows, Was, Row, Into)"
    inside = p.add(E.MaterialExpressionTransform, transform_source_type=E.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD, transform_type=E.MaterialVectorCoordTransform.TRANSFORM_INSTANCE); assert mel.connect_material_expressions(normal(p), "", inside, "")
    turned = p.add(E.MaterialExpressionTransform, transform_source_type=E.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_INSTANCE, transform_type=E.MaterialVectorCoordTransform.TRANSFORM_WORLD); assert mel.connect_material_expressions(p.code(3, f"return NefesBodyUp(N, {moves});", N=inside, **hangs), "", turned, "")
    over = p.add(E.MaterialExpressionVertexInterpolator); assert mel.connect_material_expressions(turned, "", over, "")
    n = p.code(3, "float3 n = normalize(N); return n - 2 * min(0, dot(n, V)) * V;", N=over, V=eye(p))
    dye = p.code(3, "float3 c = Color.Sample(ColorSampler, Uv).rgb; return NefesLine(NefesWash(NefesDye(c * (.86 + .3 * frac(Luck * 7.3))), At), N, V);", Color=p.picture("Color"), Uv=p.uv(), Luck=luck(p), At=at, N=n, V=eye(p))
    glow = p.code(3, "float3 e = NefesEdge(C, N, V) + C * (.08 + 1.3 * NefesLamps(Isik, IsikSampler, World)); " + picked + " return e;", C=dye, N=n, V=eye(p), Pick=p.own(0), T=time(p), **glows(p))
    moved(p, p.code(3, f"return NefesBody(At, {moves});", At=at, **hangs)); finish(p, dye, glow, n)

    p = Paint("Beast", **matt); at = still(p)
    dye = p.code(3, "return NefesLine(NefesWash(NefesDye(Color.Sample(ColorSampler, Uv).rgb), At), N, V);", Color=p.picture("Color"), Uv=p.uv(), At=at, N=normal(p), V=eye(p))
    glow = p.code(3, "return NefesEdge(C, N, V) + C * (Glow + 1.8 * NefesLamps(Isik, IsikSampler, World));", C=dye, N=normal(p), V=eye(p), Glow=p.number("Glow", .05), **glows(p))
    moved(p, p.code(3, "return NefesBeast(At, Size, Phase, Walk, Pose, T, Luck);", At=at, Size=(p.color("Size", 100, 40, 120, 1), "RGBA"), Phase=p.own(1), Walk=p.own(2), Pose=p.own(3), T=time(p), Luck=luck(p))); finish(p, dye, glow)

    # Sparks: a square that turns to the eye; one paint for what glows and for smoke, since black with no cover only adds.
    p = Paint("Spark", used_with_instanced_static_meshes=True, blend_mode=E.BlendMode.BLEND_ALPHA_COMPOSITE, shading_model=E.MaterialShadingModel.MSM_UNLIT, two_sided=True, disable_depth_test=False)
    q = [p.own(i) for i in range(10)]; at = still(p); t = time(p); uv = p.uv(); night = p.number("Night", 0)
    p.to(P.MP_WORLD_POSITION_OFFSET, p.code(3, """float2 a = NefesAge(Born, Life, T); if (a.x < 0) return -At * .9999;
        return NefesSpark(At, a, float3(Vx, Vy, Vz), Fall, From, To, Kind, Born);""", At=at, Born=q[0], Life=q[1], Vx=q[2], Vy=q[3], Vz=q[4], Fall=q[5], From=q[6], To=q[7], Kind=q[8], T=t))
    c = p.code(4, "float2 a = NefesAge(Born, Life, T); return NefesSparkDye(Uv * 2 - 1, a, Kind, NefesUnpack(Rgb), Born, Night, Day);", Uv=uv, Born=q[0], Life=q[1], Kind=q[8], Rgb=q[9], Night=night, Day=p.color("Day", 1, 1, 1, 1), T=t)
    rgb = p.add(E.MaterialExpressionComponentMask, r=True, g=True, b=True, a=False); a = p.add(E.MaterialExpressionComponentMask, r=False, g=False, b=False, a=True)
    assert mel.connect_material_expressions(c, "", rgb, "") and mel.connect_material_expressions(c, "", a, ""); p.to(P.MP_EMISSIVE_COLOR, rgb); p.to(P.MP_OPACITY, a); p.save()

    # Plain things made in the code: colour from the vertices times one colour for each copy (numbers 0 to 2), glow (3); number 4: how it hangs in the wind.
    p = Paint("Thing", two_sided=True, **matt); at = still(p); v = p.add(E.MaterialExpressionVertexColor)
    dye = p.code(3, "float3 c = pow(C, 2.2); return lerp(c, c * float3(R, G, B), A);", C=v, A=(v, "A"), R=p.own(0, 1), G=p.own(1, 1), B=p.own(2, 1))
    glow = p.code(3, "return NefesEdge(C, N, V) + C * Glow * A;", C=dye, A=(v, "A"), N=normal(p), V=eye(p), Glow=p.own(3))
    moved(p, p.code(3, "return NefesHang(At, Hang, T, Luck);", At=at, Hang=p.own(4), T=time(p), Luck=luck(p))); finish(p, dye, glow)

    # What callers move (Life/NefesCalling.cpp, engine/Shaders/Calling.ush). A strip of twelve by four that lies along a curve: numbers 0 to 8 the curve, 9 to 12 where it is on the stroke, 13 and 14 where it heads, 15 how wide, 16 its luck, 17 how much of a drop hangs at its head.
    three = lambda p, i: p.code(3, "return float3(a, b, c);", a=p.own(i), b=p.own(i + 1), c=p.own(i + 2))
    four = lambda p, i: p.code(4, "return float4(a, b, c, d);", a=p.own(i), b=p.own(i + 1), c=p.own(i + 2), d=p.own(i + 3))
    curve = lambda p: dict(At=still(p), A=three(p, 0), B=three(p, 3), C=three(p, 6), Span=four(p, 9), Wide=p.own(15), Seed=p.own(16), T=time(p))
    yaw = lambda p: dict(Yaw=p.code(2, "return float2(a, b);", a=p.own(13), b=p.own(14)))
    masked = dict(two_sided=True, blend_mode=E.BlendMode.BLEND_MASKED, used_with_instanced_static_meshes=True)
    def mask(p, c):
        rgb = p.add(E.MaterialExpressionComponentMask, r=True, g=True, b=True, a=False); a = p.add(E.MaterialExpressionComponentMask, r=False, g=False, b=False, a=True)
        assert mel.connect_material_expressions(c, "", rgb, "") and mel.connect_material_expressions(c, "", a, ""); p.to(P.MP_OPACITY_MASK, a); return rgb
    p = Paint("Glass", shading_model=E.MaterialShadingModel.MSM_UNLIT, **masked); k = dict(curve(p), Fat=p.own(17), Eye=p.code(3, "return E - W + At;", E=p.add(E.MaterialExpressionCameraPositionWS), W=p.add(E.MaterialExpressionWorldPosition, world_position_shader_offset=E.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS), At=still(p)))
    p.to(P.MP_WORLD_POSITION_OFFSET, p.code(3, "return NefesGlassMove(At, A, B, C, Span, Wide, Fat, Eye, T);", **{i: v for i, v in k.items() if i != "Seed"}))
    p.to(P.MP_EMISSIVE_COLOR, mask(p, p.code(4, "return NefesGlass(At, A, B, C, Span, Wide, Fat, Eye, T, Seed);", **k))); p.save()
    def out(c, name): o = E.CustomOutput(); o.set_editor_property("output_name", name); o.set_editor_property("output_type", E.CustomMaterialOutputType.CMOT_FLOAT3); c.set_editor_property("additional_outputs", [o])
    # The big forms (Life/NefesForms.cpp): 13 how far it is frozen or burnt out, 14 whether it is a ring, 17 how long the whole stroke is.
    more = lambda p: dict(State=p.own(13), Ring=p.own(14), Long=p.own(17), Eye=p.code(3, "return E - W + At;", E=p.add(E.MaterialExpressionCameraPositionWS), W=p.add(E.MaterialExpressionWorldPosition, world_position_shader_offset=E.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS), At=still(p)))
    for name, wide, dye in (("Ribbon", "NefesRibbonWide(S, K, Wide, T, Seed, State)", "NefesRibbon"), ("Arc", "NefesArcWide(S, K, Wide, T, Seed, Ring)", "NefesArc")):
        p = Paint(name, **(dict(fully_rough=True, tangent_space_normal=False) if name == "Ribbon" else dict(shading_model=E.MaterialShadingModel.MSM_UNLIT)), **masked); k = dict(curve(p), **more(p))
        p.to(P.MP_WORLD_POSITION_OFFSET, p.code(3, "float3 Go; float S; float2 K; const float3 P = NefesStroke(At.x, A, B, C, Span, Go, S, K); return P + NefesFaces(Go, Eye - P) * At.y / 50 * %s - At;" % wide, **k))
        c = p.code(4, "return %s(At, A, B, C, Span, Wide, State, Ring, Long, Eye, T, Seed%s);" % (dye, ", N" if name == "Ribbon" else ""), **k)
        if name == "Ribbon": out(c, "N"); rgb = mask(p, c); p.to(P.MP_BASE_COLOR, rgb); p.to(P.MP_NORMAL, p.code(3, "return NefesSteps(normalize(N));", N=(c, "N")));
        else: p.to(P.MP_EMISSIVE_COLOR, mask(p, c))
        p.save()

    p = Paint("Brook", two_sided=True, **matt); k = dict(curve(p), **yaw(p))
    p.to(P.MP_WORLD_POSITION_OFFSET, p.code(3, "return NefesBrookMove(At, A, B, C, Span, Yaw, Wide, T, Seed);", **k))
    c = p.code(3, "return NefesBrook(At, A, B, C, Span, Yaw, Wide, T, Seed, N);", **k); out(c, "N"); p.to(P.MP_BASE_COLOR, c); p.to(P.MP_NORMAL, p.code(3, "return NefesSteps(normalize(N));", N=(c, "N")))
    p.to(P.MP_EMISSIVE_COLOR, p.code(3, "return C * (.10 + 1.6 * NefesLamps(Isik, IsikSampler, World));", C=c, **glows(p))); p.save()
    p = Paint("Frost", two_sided=True, **matt); k = dict(curve(p), **yaw(p))
    p.to(P.MP_WORLD_POSITION_OFFSET, p.code(3, "return NefesFrostMove(At, A, B, C, Span, Yaw, Wide, Seed);", **{i: v for i, v in k.items() if i != "T"}))
    c = p.code(3, "return NefesFrost(At, Span, Seed, N);", At=k["At"], Span=k["Span"], Seed=k["Seed"]); out(c, "N"); p.to(P.MP_BASE_COLOR, c); p.to(P.MP_NORMAL, p.code(3, "return NefesSteps(normalize(N));", N=(c, "N")))
    p.to(P.MP_EMISSIVE_COLOR, p.code(3, "return C * (.10 + 1.6 * NefesLamps(Isik, IsikSampler, World));", C=c, **glows(p))); p.save()
    # A slab that walks: numbers 0 to 2 its colour, 3 how it glows from inside, 4 luck. The picture lies on its flat faces.
    p = Paint("Slab", **matt); at = still(p); v = p.add(E.MaterialExpressionVertexColor)
    wall = lambda name, file: p.add(E.MaterialExpressionTextureObjectParameter, parameter_name=name, texture=E.load_asset(f"/Game/Paint/{file}"))
    dye = p.code(3, """const float2 q = (A > .5 ? At.yz : At.yz + At.xx) / 230 + Luck * float2(3.7, 7.1);
        float3 c = Wall.Sample(WallSampler, q).rgb; c = lerp(c, dot(c, .333), .72) * float3(R * .52, G * .53, B * .47); c *= lerp(.66, 1, saturate(At.z / 26));      // still damp and dark from the ground at its foot
        const float Moss = smoothstep(.60, .74, .5 * NefesNoise(At.yz / 34 + Luck * 31) + .28 * NefesNoise(At.yz / 9 + Luck * 7) + .12 * NefesNoise(At.yz / 3.1) + .42 * smoothstep(.62, 1, At.z / 100)); c = lerp(c, float3(.085, .110, .038) * (.8 + .5 * NefesNoise(At.yz / 4)), Moss * .85);
        const float Vein = 1 - smoothstep(.0, .035, abs(NefesNoise(At.yz / 27 + Luck * 11) - .5)); c = lerp(c, c * .55, Vein * .5 * (1 - Heat)); return NefesLine(NefesWash(c, At), N, V);""", Wall=wall("Wall", "duvar_kaya"), At=at, A=(v, "A"), Luck=p.own(4), R=p.own(0, 1), G=p.own(1, 1), B=p.own(2, 1), Heat=p.own(3), N=normal(p), V=eye(p))
    glow = p.code(3, "const float k = 1 - smoothstep(.0, .05, abs(NefesNoise(At.yz / 27 + Luck * 11) - .5)); return NefesEdge(C, N, V) + C * 1.8 * NefesLamps(Isik, IsikSampler, World) + Heat * k * float3(1, .34, .05) * (1.1 + .3 * sin(T * 2.2 + At.z / 20));", C=dye, N=normal(p), V=eye(p), At=at, Luck=p.own(4), Heat=p.own(3), T=time(p), **glows(p)); finish(p, dye, glow)

    # What the hand shows on the ground: the tiles, whether it may stand there, the breaths as rings. Vertices carry the place in tiles.
    p = Paint("Mark", blend_mode=E.BlendMode.BLEND_ALPHA_COMPOSITE, shading_model=E.MaterialShadingModel.MSM_UNLIT)
    c = p.code(4, "return NefesMark(Uv, Light, Dye.rgb, T, In);", Uv=p.uv(), Light=p.add(E.MaterialExpressionVertexColor), Dye=p.color("Dye", 1, .82, .45, 1), T=time(p), In=p.number("In", 1))
    rgb = p.add(E.MaterialExpressionComponentMask, r=True, g=True, b=True, a=False); a = p.add(E.MaterialExpressionComponentMask, r=False, g=False, b=False, a=True)
    assert mel.connect_material_expressions(c, "", rgb, "") and mel.connect_material_expressions(c, "", a, ""); p.to(P.MP_EMISSIVE_COLOR, rgb); p.to(P.MP_OPACITY, a); p.save()
