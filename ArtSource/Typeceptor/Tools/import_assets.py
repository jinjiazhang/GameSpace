"""UE PythonScript commandlet, run from Typeceptor.uproject with legacy FBX enabled."""

import unreal as u
from pathlib import Path
import os

root = (
    Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve().parents[1]
    / "ArtSource/Typeceptor"
)
ed = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
assets = {p.split(".")[-1]: p.split(".")[0] for p in ed.list_assets("/Game/Typeceptor")}


for name in [
    "T_Ocean_Shelf",
    "T_Land_Relief",
    "T_Land_Pines",
    "T_Land_Canopy_Normal",
    "T_Cloud_Cumulus",
    "T_Jet_J20_Normal",
]:
    assets.setdefault(name, "/Game/Typeceptor/Textures/Realistic/" + name)


# These two mesh sections have their own lighting models.
for material in ("M_Env_Pines", "M_Jet_J20Glass"):
    if material not in assets:
        a = tools.create_asset(
            material, "/Game/Typeceptor/Materials", u.Material, u.MaterialFactoryNew()
        )
        assert ed.save_loaded_asset(a)
        assets[material] = a.get_path_name()


def put(o, **props):
    for key, val in props.items():
        o.set_editor_property(key, val)
    return o


def load(p):
    a = ed.load_asset(assets[p])
    assert a, p
    return a


def update(src):
    n = src.stem
    path = assets[n]
    old = load(n) if ed.does_asset_exist(path) else None
    mesh = n.startswith("SM_")
    task = put(
        u.AssetImportTask(),
        filename=str(src),
        destination_path=path.rsplit("/", 1)[0],
        destination_name=n,
        automated=True,
        replace_existing=True,
        replace_existing_settings=True,
        save=False,
    )
    if mesh:
        names = "Afterburner Trail Afterburner_L Afterburner_R HUD_Anchor Missile_R Part_RadarTower Part_Engine_L1 Part_Engine_R1 Part_MissileBay_L Part_MissileBay_R BossCore Missile_Inner_L Missile_Inner_R Missile_Outer_L Missile_Outer_R Wingtip_L Wingtip_R".split()
        sockets = {
            s.socket_name: s.relative_location
            for s in [old.find_socket("SOCKET_" + k) for k in names]
            if s
        }
        prior = [s.material_interface.get_name() for s in old.static_materials]
        opts = put(
            u.FbxImportUI(),
            automated_import_should_detect_type=False,
            import_as_skeletal=False,
            mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH,
            import_materials=False,
            import_textures=False,
            import_mesh=True,
            import_animations=False,
        )
        put(
            opts.static_mesh_import_data,
            combine_meshes=True,
            auto_generate_collision=False,
            generate_lightmap_u_vs=False,
            vertex_color_import_option=u.VertexColorImportOption.REPLACE,
            normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS,
            build_nanite=False,
        )
        put(task, options=opts, factory=u.FbxFactory())
    elif n in ("T_Cloud_Cumulus", "T_Land_Pines"):
        props = dict(srgb=True, compression_settings=u.TextureCompressionSettings.TC_DEFAULT)
    elif n in ("T_Land_Canopy_Normal", "T_Jet_J20_Normal"):
        props = dict(srgb=False, compression_settings=u.TextureCompressionSettings.TC_NORMALMAP)
    elif n in ("T_Ocean_Shelf", "T_Land_Relief"):
        props = dict(srgb=False, compression_settings=u.TextureCompressionSettings.TC_MASKS)
    else:
        props = {
            a: old.get_editor_property(a)
            for a in [
                "srgb",
                "compression_settings",
                "lod_group",
                "mip_gen_settings",
                "address_x",
                "address_y",
                "never_stream",
                "flip_green_channel",
            ]
        }
    tools.import_asset_tasks([task])
    assert task.imported_object_paths, n
    a = load(n)
    if mesh:
        for name, pos in sockets.items():
            sock = a.find_socket(name)
            if not sock:
                sock = put(u.StaticMeshSocket(outer=a), socket_name=name, relative_location=pos)
                a.add_socket(sock)
            assert a.find_socket(name).relative_location == pos, name
        if n.startswith(("SM_Player", "SM_Enemy", "SM_Boss", "SM_Missile")):
            # FBX can omit unused slots. Use imported slot identifiers, never assume a canopy on a missile.
            for j, s in enumerate(a.static_materials):
                slot = str(s.material_slot_name)
                if "Glass" in slot or ("Canopy" in slot and n == "SM_PlayerJet_Typeceptor"):
                    m = "M_Jet_J20Glass"
                elif "Canopy" in slot:
                    m = (
                        "M_Jet_CanopyGoldITO"
                        if n.endswith(("Typeceptor", "Interceptor"))
                        else "M_Jet_CanopySmoked"
                    )
                elif "Nozzle" in slot:
                    m = "M_Jet_NozzleTitanium"
                elif "Lights" in slot:
                    m = "M_Jet_TurbineAndLights"
                elif "Boss" in n:
                    m = "MI_Boss_B2"
                elif "Missile" in n:
                    m = "MI_Missile_PL15"
                else:
                    m = prior[0]
                a.set_material(j, load(m))
        else:
            for j, s in enumerate(a.static_materials):
                m = prior[min(j, len(prior) - 1)]
                if "TerrainTile" in n:
                    m = (
                        "M_Env_RealisticOcean"
                        if "Ocean" in str(s.material_slot_name)
                        else "M_Env_DynamicBiome"
                    )
                    if "Pines" in str(s.material_slot_name):
                        m = "M_Env_Pines"
                a.set_material(j, load(m))
        u.log(
            "TC_MESH "
            + str(
                (
                    n,
                    a.get_bounding_box(),
                    a.get_num_sections(0),
                    len(sockets),
                    [
                        (str(s.material_slot_name), s.material_interface.get_name())
                        for s in a.static_materials
                    ],
                )
            )
        )
    else:
        put(a, **props)
        u.log("TC_TEXTURE " + str((n, a.blueprint_get_size_x(), a.blueprint_get_size_y())))
    assert ed.save_loaded_asset(a, only_if_is_dirty=False), n


for src in sorted(root.glob("**/*")):
    if src.suffix.lower() not in (".fbx", ".png", ".jpg") or src.stem not in assets:
        continue
    if src.name == "SM_VFX_AfterburnerCone.fbx" and src.parent.name == "FBX":
        continue
    if src.stem.startswith(
        tuple(
            os.environ.get(
                "TC_PREFIX", "T_Jet_,T_HUD_,T_Icon_,T_VFX_,T_Ocean_,T_Cloud_,T_Land_,SM_"
            ).split(",")
        )
    ):
        update(src)
