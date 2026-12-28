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


def texture(name):
    t = e.load_asset("/Game/Typeceptor/Textures/Realistic/T_" + name)
    assert t, name
    return t


def product(a, b, x, y, channel="", second=""):
    n = node("Multiply", x, y)
    wire(a, n, "A", channel)
    wire(b, n, "B", second)
    return n


m = mat("Env_RealisticCloud")
lib.delete_all_material_expressions(m)
m.set_editor_property("two_sided", True)
m.set_editor_property("use_translucency_vertex_fog", False)
uv = node("TextureCoordinate", -1440, -80)
row = node("ScalarParameter", -1470, 240, parameter_name="BankRow", default_value=0.0)
offset = node("AppendVector", -1180, 190)
wire(node("Constant", -1420, 110, r=0.0), offset, "A")
wire(row, offset, "B")
coords = node("Add", -940, 0)
wire(uv, coords, "A")
wire(offset, coords, "B")
cloud = node("TextureSample", -720, 0, texture=texture("Cloud_Cumulus"))
wire(coords, cloud, "UVs")
tint = node(
    "VectorParameter",
    -720,
    -300,
    parameter_name="BaseColor",
    default_value=u.LinearColor(0.77, 0.84, 0.94, 1),
)
lit = product(cloud, tint, -410, -220, "RGB", "RGB")
sunlight = node("Multiply", -195, -220, const_b=1.42)
wire(lit, sunlight, "A")
output(sunlight, mp.MP_EMISSIVE_COLOR)
alpha = node("ScalarParameter", -720, 360, parameter_name="Opacity", default_value=0.96)
fade = node("DepthFade", -169, 170, fade_distance_default=2350.0)
wire(product(cloud, alpha, -402, 219, "A"), fade, "Opacity")
output(fade, mp.MP_OPACITY)
save()

m = mat("Env_DynamicBiome")
base = lib.get_material_property_input_node(m, mp.MP_BASE_COLOR)
if str(base.get_editor_property("desc")) != "Coastal relief":
    # Reuse biome blending and the existing cliff normals on isolated massifs.
    uv = node("TextureCoordinate", -2410, 2350, coordinate_index=1)
    mask = node(
        "TextureSample",
        -2130,
        2220,
        texture=texture("Land_Relief"),
        sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS,
    )
    detail = node(
        "TextureSample",
        -2100,
        2590,
        texture=texture("Land_Canopy_Normal"),
        sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL,
    )
    wire(uv, mask, "UVs")
    wire(uv, detail, "UVs")
    strength = node("ScalarParameter", -940, 2680, parameter_name="ReliefStrength", default_value=1.0)
    weights = node(
        "VectorParameter",
        -2060,
        1910,
        parameter_name="BiomeWeights",
        default_value=u.LinearColor(1, 0, 0, 1),
    )
    forest = node("LinearInterpolate", -1480, 2110, const_a=1.0)
    wire(node("Constant3Vector", -1790, 1910, constant=u.LinearColor(0.37, 0.77, 0.46, 1)), forest, "B")
    wire(product(mask, weights, -1780, 2240, "G", "R"), forest, "Alpha")
    cavity = node("Multiply", -1800, 2440, const_b=1.24)
    wire(mask, cavity, "A", "R")
    tint = product(forest, cavity, -1190, 2210)
    sand = node("LinearInterpolate", -763, 2050)
    wire(product(base, tint, -964, 2070), sand, "A")
    wire(node("Constant3Vector", -1070, 1800, constant=u.LinearColor(0.24, 0.197, 0.135, 1)), sand, "B")
    wire(mask, sand, "Alpha", "B")
    final = node("LinearInterpolate", -430, 1930, desc="Coastal relief")
    wire(base, final, "A")
    wire(sand, final, "B")
    wire(strength, final, "Alpha")
    output(final, mp.MP_BASE_COLOR)
    cliff = lib.get_material_property_input_node(m, mp.MP_NORMAL)
    combined = node("Add", -1110, 2890)
    wire(cliff, combined, "A", "RGB")
    wire(
        product(
            detail,
            node("Constant3Vector", -1770, 2950, constant=u.LinearColor(0.81, 0.81, 0, 1)),
            -1420,
            2850,
            "RGB",
        ),
        combined,
        "B",
    )
    blend = node("LinearInterpolate", -680, 2900)
    wire(cliff, blend, "A", "RGB")
    wire(combined, blend, "B")
    wire(strength, blend, "Alpha")
    unit = node("Normalize", -422, 2890)
    wire(blend, unit, "")
    output(unit, mp.MP_NORMAL)
    save()

hero = e.load_asset("/Game/Typeceptor/Materials/MI_Jet_J20")
assert lib.set_material_instance_texture_parameter_value(hero, "NormalTex", texture("Jet_J20_Normal"))
assert e.save_loaded_asset(hero, only_if_is_dirty=False)

# This section shares the coastline's transforms and disappears in the desert biome.
m = mat("Env_Pines")
lib.delete_all_material_expressions(m)
m.set_editor_property("two_sided", True)
m.set_editor_property("blend_mode", u.BlendMode.BLEND_MASKED)
m.set_editor_property("opacity_mask_clip_value", 0.29)
leaf = node("TextureSample", -1190, 0, texture=texture("Land_Pines"))
weights = node(
    "VectorParameter", -1190, 362, parameter_name="BiomeWeights", default_value=u.LinearColor(1, 0, 0, 1)
)
frost = node("LinearInterpolate", -510, -21)
wire(leaf, frost, "A", "RGB")
snow = node("Multiply", -838, -230, const_b=2.6)
wire(leaf, snow, "A", "G")
wire(snow, frost, "B")
# Keep the trees in the same exposure range as the rock faces in storm light.
wire(product(weights, weights, -762, 135, "G", "G"), frost, "Alpha")
exposure = product(weights, weights, -507, -251, "A", "A")
output(product(frost, exposure, -269, -83), mp.MP_BASE_COLOR)
output(node("Constant", -282, 178, r=0.11), mp.MP_SPECULAR)
barren = node("OneMinus", -829, 421)
wire(weights, barren, "", "B")
output(product(leaf, barren, -501, 281, "A"), mp.MP_OPACITY_MASK)
output(node("Constant", -283, 85, r=0.94), mp.MP_ROUGHNESS)
save()

# Thin-film tint on the hero's external canopy. Keep the other aircraft opaque.
m = mat("Jet_J20Glass")
lib.delete_all_material_expressions(m)
m.set_editor_property("blend_mode", u.BlendMode.BLEND_TRANSLUCENT)
m.set_editor_property(
    "translucency_lighting_mode", u.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING
)
fresnel = node("Fresnel", -780, 30)
alpha = node("LinearInterpolate", -315, 210, const_a=0.32, const_b=0.89)
wire(fresnel, alpha, "Alpha")
output(alpha, mp.MP_OPACITY)
gradient = node("LinearInterpolate", -336, -210)
wire(node("Constant3Vector", -720, -391, constant=u.LinearColor(0.075, 0.044, 0.018, 1)), gradient, "A")
wire(node("Constant3Vector", -720, -196, constant=u.LinearColor(0.13, 0.256, 0.34, 1)), gradient, "B")
wire(fresnel, gradient, "Alpha")
output(gradient, mp.MP_BASE_COLOR)
output(node("Constant", -219, 44, r=0.105), mp.MP_ROUGHNESS)
output(node("Constant", -409, 48, r=0.43), mp.MP_METALLIC)
save()
