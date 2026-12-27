"""UE material wiring. Keep existing ocean animation and biome parameter interfaces."""

import unreal as u

e = u.EditorAssetLibrary
lib = u.MaterialEditingLibrary
mp = u.MaterialProperty


def mat(n):
    return e.load_asset("/Game/Typeceptor/Materials/M_" + n)


def node(kind, x, y, **kw):
    a = lib.create_material_expression(m, getattr(u, "MaterialExpression" + kind), x, y)
    for k, v in kw.items():
        a.set_editor_property(k, v)
    return a


def wire(a, b, p, channel=""):
    assert lib.connect_material_expressions(a, channel, b, p), (a, b, p, channel)


def output(a, k, channel=""):
    assert lib.connect_material_property(a, channel, k)


def save():
    # Shader compilation happens on the next renderer launch.
    assert e.save_loaded_asset(m, only_if_is_dirty=False)


for color, name, strength in [("Cyan", "J20", 2.1), ("Red", "Enemy", 1.2)]:
    m = mat("VFX_Afterburner" + color)
    lib.delete_all_material_expressions(m)
    m.set_editor_property("two_sided", True)
    a = node(
        "TextureSample",
        -750,
        0,
        texture=e.load_asset("/Game/Typeceptor/Textures/Realistic/T_VFX_MachDiamonds_" + name),
    )
    boost = node("Multiply", -315, -100, const_b=strength)
    wire(a, boost, "A", "RGB")
    output(boost, mp.MP_EMISSIVE_COLOR)
    output(a, mp.MP_OPACITY, "A")
    save()

m = mat("Env_RealisticOcean")
base = lib.get_material_property_input_node(m, mp.MP_BASE_COLOR)
desc = str(base.get_editor_property("desc"))
if desc != "Tidal foam":
    if desc == "Littoral shelf":
        mix = base
    else:
        mix = node("LinearInterpolate", -490, 1310, desc="Littoral shelf")
        wire(base, mix, "A")
    uv = node("TextureCoordinate", -1690, 1580, u_tiling=0.05, v_tiling=0.03)
    mask = node(
        "TextureSample",
        -1320,
        1600,
        texture=e.load_asset("/Game/Typeceptor/Textures/Realistic/T_Ocean_Shelf"),
        sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS,
    )
    wire(uv, mask, "UVs")
    shallow = node("Constant3Vector", -900, 1370, constant=u.LinearColor(0.012, 0.15, 0.143, 1))
    wire(shallow, mix, "B")
    wire(mask, mix, "Alpha", "R")
    ripples = node("Multiply", -804, 1810, const_b=0.39)
    wire(mask, ripples, "A", "B")
    bias = node("Add", -566, 1790, const_b=0.57)
    wire(ripples, bias, "A")
    color = node("Multiply", -258, 1500)
    wire(mix, color, "A")
    wire(bias, color, "B")
    foam = node("Constant3Vector", -202, 1793, constant=u.LinearColor(0.42, 0.64, 0.66, 1))
    top = node("LinearInterpolate", 118, 1350, desc="Tidal foam")
    wire(color, top, "A")
    wire(foam, top, "B")
    wire(mask, top, "Alpha", "G")
    output(top, mp.MP_BASE_COLOR)
    save()
