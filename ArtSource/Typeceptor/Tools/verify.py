"""Cold-load all remastered UE assets and verify their source dimensions and attachments."""

import unreal as u
from pathlib import Path
import struct

lib = u.EditorAssetLibrary
assets = {p.split(".")[-1]: p for p in lib.list_assets("/Game/Typeceptor")}
root = (
    Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve().parents[1]
    / "ArtSource/Typeceptor"
)
meshes = {p.stem for p in (root / "FBX").rglob("*.fbx")}
textures = {
    p.stem: p
    for p in root.rglob("*.png")
    if p.stem.startswith(("T_Jet_", "T_Ocean_", "T_VFX_", "T_Icon_", "T_HUD_"))
}
assert len(meshes) == 24 and len(textures) == 49
for name, p in textures.items():
    tex = lib.load_asset(assets[name])
    with p.open("rb") as stream:
        stream.seek(16)
        assert struct.unpack(">II", stream.read(8)) == (
            tex.blueprint_get_size_x(),
            tex.blueprint_get_size_y(),
        ), name
    if name.endswith(("_Normal", "_ORM", "_Shelf")):
        assert not tex.srgb, name
count = 0
for name in sorted(meshes):
    mesh = lib.load_asset(assets[name])
    assert mesh.get_num_sections(0) > 0 and all(s.material_interface for s in mesh.static_materials), (
        name
    )
    sockets = []
    if name == "SM_PlayerJet_Typeceptor":
        sockets = [
            k + "_" + side
            for k in ["Afterburner", "Wingtip", "Missile_Inner", "Missile_Outer"]
            for side in "LR"
        ]
        box = mesh.get_bounding_box()
        assert 1059 < box.max.x < 1061 and box.min.x < -900
    if name.startswith("SM_Enemy_"):
        sockets = ["HUD_Anchor"]
        if "SwarmDrone" in name:
            sockets.append("Afterburner")
        elif "EWJammer" not in name:
            sockets += ["Missile_R", "Afterburner_L", "Afterburner_R"]
    if name == "SM_Missile_FoxTwo":
        sockets = ["Trail"]
    if name == "SM_Boss_ArsenalHull":
        sockets = [
            "Part_RadarTower",
            "Part_Engine_L1",
            "Part_Engine_R1",
            "Part_MissileBay_L",
            "Part_MissileBay_R",
            "BossCore",
            "Afterburner_L",
            "Afterburner_R",
            "Missile_R",
        ]
    if name == "SM_Env_TerrainTile":
        assert any("Ocean" in str(s.material_slot_name) for s in mesh.static_materials)
    for key in sockets:
        assert mesh.find_socket("SOCKET_" + key), (name, key)
        count += 1
u.log(f"TC_CHECK passed: {len(meshes)} meshes, {len(textures)} texture sizes and {count} sockets")
