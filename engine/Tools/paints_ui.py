"""Materials of the interface; read by import.py, which gives Paint, unreal, mel and P."""
def paints():
    p = Paint("Madde", material_domain=unreal.MaterialDomain.MD_UI, blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT)
    n = {k: p.number(k, v) for k, v in dict(FormA=0, FormB=0, Morph=1, Gloss=.3, Heat=0, Hard=.5, Wet=0, Crack=0).items()}
    c = p.code(4, "return NefesMatter(Uv, Dye.rgb, FormA, FormB, Morph, Gloss, Heat, Hard, Wet, Crack, T);", Uv=p.uv(), Dye=p.color("Dye", .4, .25, .15, 1), T=p.add(unreal.MaterialExpressionTime), **n)
    c.set_editor_property("include_file_paths", ["/Nefes/Nefes.ush", "/Nefes/NefesMatter.ush"])
    rgb = p.add(unreal.MaterialExpressionComponentMask, r=True, g=True, b=True, a=False); a = p.add(unreal.MaterialExpressionComponentMask, r=False, g=False, b=False, a=True)
    assert mel.connect_material_expressions(c, "", rgb, "") and mel.connect_material_expressions(c, "", a, "")
    p.to(P.MP_EMISSIVE_COLOR, rgb); p.to(P.MP_OPACITY, a); p.save()
