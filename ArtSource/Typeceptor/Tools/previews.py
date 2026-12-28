"""Run in Blender with the authored .blend open. Studio-light renders of actual source meshes."""

import bpy as b, os
from mathutils import Vector
from pathlib import Path

s = b.context.scene
out = Path(b.data.filepath).parents[1] / "Previews"
s.render.engine = "CYCLES"
s.cycles.samples = 8
s.cycles.use_denoising = True
s.render.resolution_percentage = 100
s.render.resolution_x = 1440
s.render.resolution_y = 900
s.view_settings.view_transform = "AgX"
s.view_settings.look = "AgX - Medium High Contrast"
s.world = b.data.worlds.new("Stratosphere")
s.world.use_nodes = True
tree = s.world.node_tree
bg = next(n for n in tree.nodes if n.type == "BACKGROUND")
tex = tree.nodes.new("ShaderNodeTexSky")
tex.sun_elevation = 0.39
tex.sun_rotation = 1.1
tex.altitude = 1800
tree.links.new(tex.outputs[0], bg.inputs[0])
bg.inputs[1].default_value = 0.18
# Soft slate studio cyclorama for camera rays only
mix = tree.nodes.new("ShaderNodeMixShader")
path = tree.nodes.new("ShaderNodeLightPath")
tree.links.new(path.outputs[0], mix.inputs[0])
tree.links.new(bg.outputs[0], mix.inputs[1])
slate = tree.nodes.new("ShaderNodeBackground")
slate.inputs[0].default_value = (0.056, 0.086, 0.133, 1)
tree.links.new(slate.outputs[0], mix.inputs[2])
tree.links.new(mix.outputs[0], next(n for n in tree.nodes if n.type == "OUTPUT_WORLD").inputs[0])
b.ops.object.camera_add()
cam = b.context.object
s.camera = cam
cam.data.lens = 43
s.view_settings.exposure = -1.35


def look(ob, center):
    ob.rotation_euler = (Vector(center) - ob.location).to_track_quat("-Z", "Y").to_euler()


for pos, energy, size, c in [
    ((-10, -7, 16), 4300, 13, (0.72, 0.84, 1)),
    ((8, 14, 8), 6000, 10, (1, 0.81, 0.55)),
]:
    b.ops.object.light_add(type="AREA", location=pos)
    lamp = b.context.object
    lamp.data.energy = energy
    lamp.data.size = size
    lamp.data.color = c
    look(lamp, (0, 0, 0))


def render(name, p, center=(0, 0, 0)):
    cam.location = p
    look(cam, center)
    s.render.filepath = str(out / (name + ".png"))
    b.ops.render.render(write_still=True)


meshes = [o for o in s.objects if o.type == "MESH"]
for o in meshes:
    o.hide_render = True
fleet = [
    ("PlayerJet_Typeceptor", "player_jet_chase", (-22, -13, 12)),
    ("PlayerJet_Typeceptor", "player_jet_front", (18, -16, 9)),
    ("Enemy_Interceptor", "enemy_jet_preview", (19, -16, 10)),
    ("Enemy_Su57", "su57_preview", (18, -17, 12)),
    ("Enemy_HeavyGunship", "heavy_gunship_preview", (19, -17, 10)),
    ("Enemy_SwarmDrone", "swarm_drone_preview", (15, -13, 8)),
    ("Enemy_EWJammer", "ew_jammer_preview", (24, -19, 11)),
    ("Boss_ArsenalHull", "boss_arsenal_preview", (62, -33, 41)),
    ("Missile_FoxTwo", "missile_preview", (2.8, -5, 1.7)),
]
for k, name, p in fleet:
    o = b.data.objects["SM_" + k]
    o.hide_render = False
    o.location = (0, 0, 0)
    render(name, p)
    o.hide_render = True
    if os.getenv("TC_QUICK"):
        break

if not os.getenv("TC_QUICK"):
    hero = b.data.objects["SM_PlayerJet_Typeceptor"]
    hero.hide_render = False
    s.cycles.samples = 20
    s.render.resolution_x = 1920
    s.render.resolution_y = 1080
    cam.data.lens = 56
    s.view_settings.exposure = -1.75
    render("player_jet_nozzles", (-15.6, -4.3, 4.09), (-7.66, 0, 0.46))
    render("player_jet_canopy", (10.8, -7.2, 3.9), (4.65, 0, 0.63))
