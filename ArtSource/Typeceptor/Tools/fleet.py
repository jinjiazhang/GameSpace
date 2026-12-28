"""Blender 5.2: build the complete air group in metres with shared material slots."""

import bpy as b, bmesh, sys, random, os
from pathlib import Path
from math import sin, cos, pi, tau

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "Tools"))
from profiles import FLEET, NAMES

b.ops.wm.read_factory_settings(use_empty=True)
b.context.preferences.filepaths.save_version = 0
scene = b.context.scene
assets = {}
random.seed(37)


def material(name):
    if name in b.data.materials:
        return b.data.materials[name]
    m = b.data.materials.new(name)
    m.use_nodes = True
    tree = m.node_tree
    bs = next(n for n in tree.nodes if n.type == "BSDF_PRINCIPLED")

    def sample(tex, slot, raw=False):
        n = tree.nodes.new("ShaderNodeTexImage")
        n.image = b.data.images.load(
            str(ROOT / "RealisticTextures" / ("T_Jet_" + tex + ".png")), check_existing=True
        )
        if raw:
            n.image.colorspace_settings.name = "Non-Color"
        n.location = (-840, slot)
        return n.outputs[0]

    def link(out, node, inp):
        tree.links.new(out, node.inputs[inp])

    if name.startswith("MI_Jet_") or name in ["MI_Boss_B2", "MI_Missile_PL15", "M_Jet_NozzleTitanium"]:
        key = name.split("_")[-1]
        link(sample(key + "_Albedo", 520), bs, "Base Color")
        orm = tree.nodes.new("ShaderNodeSeparateColor")
        orm.location = (-450, 80)
        link(sample(key + "_ORM", 100, True), orm, 0)
        link(orm.outputs[1], bs, "Roughness")
        link(orm.outputs[2], bs, "Metallic")
        norm = tree.nodes.new("ShaderNodeNormalMap")
        norm.location = (-430, -310)
        link(
            sample((key if key in ("J20", "NozzleTitanium") else "Shared") + "_Normal", -310, True),
            norm,
            "Color",
        )
        link(norm.outputs[0], bs, "Normal")
    elif "Canopy" in name or "Glass" in name:
        bs.inputs["Base Color"].default_value = (
            (0.095, 0.056, 0.023, 1) if "Gold" in name else (0.014, 0.032, 0.047, 1)
        )
        bs.inputs["Roughness"].default_value = 0.13
        bs.inputs["Metallic"].default_value = 0.67
        bs.inputs["Coat Weight"].default_value = 1
        if "Glass" in name:
            bs.inputs["Metallic"].default_value = 0.055
            bs.inputs["Base Color"].default_value = (0.73, 0.66, 0.52, 1)
            bs.inputs["Transmission Weight"].default_value = 0.87
            bs.inputs["Roughness"].default_value = 0.048
            bs.inputs["IOR"].default_value = 1.18
    elif "Lights" in name:
        link(sample("TurbineAndLights_Emissive", 100), bs, "Emission Color")
        bs.inputs["Emission Strength"].default_value = 4
    return m


def start(k):
    global key, v, f, indices, uvs, smooth, slots
    key = k
    v = []
    f = []
    indices = []
    uvs = []
    smooth = []
    slots = [
        {"B2": "MI_Boss_B2", "PL15": "MI_Missile_PL15"}.get(k, "MI_Jet_" + k),
        "M_Jet_J20Glass"
        if k == "J20"
        else "M_Jet_CanopyGoldITO"
        if k == "F22"
        else "M_Jet_CanopySmoked",
        "M_Jet_NozzleTitanium",
        "M_Jet_TurbineAndLights",
    ]


def vert(p):
    v.append(p)
    return len(v) - 1


def face(ids, mat=0, s=True, uv=None):
    f.append(ids)
    indices.append(mat)
    smooth.append(s)
    if uv is None:
        uv = []
        for i in ids:
            x, y, z = v[i]
            if key == "debris":
                uv.append((0.5 + x, 0.5 + y + 0.39 * z))
            elif key == "J20" and mat >= 4:
                # Local paint swatches for the seat, helmet, visor and harness.
                uv.append(
                    (
                        (90 + (mat - 4) * 225 + 48 * (x - 5)) / 2048,
                        1 - (106 + 44 * y + 58 * (z - 1)) / 2048,
                    )
                )
            elif mat == 2:
                uv.append((x * 0.35 + y * 0.14, 0.25 + z * 0.44))
            elif mat == 3:
                uv.append((0.5 + y * 0.002, 0.52 + z * 0.005))
            elif key == "PL15":
                uv.append(((x + 2) / 4, 0.5 + y + z * 0.18))
            elif key == "B2":
                uv.append((0.5 + x / 54, 0.5 + y / 54))
            elif key == "E2D":
                uv.append((0.5 + x / 24, 0.5 + y / 24))
            else:
                uv.append(((10 + x) / 21, 0.5 + (y + 0.075 * z) / 21))
    # End caps and thin vertical walls need a usable tangent frame too.
    if key in NAMES or key == "debris":
        a, c, e = uv[:3]
        if abs((c[0] - a[0]) * (e[1] - a[1]) - (e[0] - a[0]) * (c[1] - a[1])) < 1e-9:
            center = [sum(p[i] for p in uv) / len(uv) for i in [0, 1]]
            uv = [
                (
                    center[0] + 0.004 * cos(tau * i / len(ids)),
                    center[1] + 0.004 * sin(tau * i / len(ids)),
                )
                for i in range(len(ids))
            ]
    if key == "J20" and mat >= 4:
        indices[-1] = 0
    uvs.extend(uv)


def finish(name, folder="", closed=True):
    name = "SM_" + name
    mesh = b.data.meshes.new(name)
    mesh.from_pydata(v, [], f)
    mesh.update()
    for slot in slots:
        mesh.materials.append(material(slot))
    for p, m, s in zip(mesh.polygons, indices, smooth):
        p.material_index = m
        p.use_smooth = s
    layer = mesh.uv_layers.new(name="Surface")
    layer.data.foreach_set("uv", [a for pair in uvs for a in pair])
    if key in ("terrain", "massif"):
        # UV1 is an unwrapped macro map. UV0 retains its physical tiling scale.
        sx, sy = (1320, 2200) if key == "terrain" else (310, 322)
        macro = mesh.uv_layers.new(name="Relief")
        macro.data.foreach_set(
            "uv",
            [
                c
                for loop in mesh.loops
                for c in (0.5 + v[loop.vertex_index][0] / sx, 0.5 + v[loop.vertex_index][1] / sy)
            ],
        )
        mesh.uv_layers.active_index = 0
    if key == "terrain":
        attr = mesh.color_attributes.new(name="Shelf", type="FLOAT_COLOR", domain="POINT")
        for d, depth in zip(attr.data, depths):
            d.color = (max(0, min(1, 1 + depth / 18)), max(0, min(1, 1 - abs(depth) / 3)), 0, 1)
    if closed:
        bm = bmesh.new()
        bm.from_mesh(mesh)
        bmesh.ops.recalc_face_normals(bm, faces=list(bm.faces))
        bm.to_mesh(mesh)
        bm.free()
    ob = b.data.objects.new(name, mesh)
    scene.collection.objects.link(ob)
    assets[name] = ob
    b.ops.object.select_all(action="DESELECT")
    ob.select_set(True)
    b.context.view_layer.objects.active = ob
    path = ROOT / "FBX" / folder / (name + ".fbx")
    if not name.startswith(tuple(os.environ.get("TC_MESHES", "").split(","))):
        return ob
    b.ops.export_scene.fbx(
        filepath=str(path),
        use_selection=True,
        axis_forward="-Y",
        axis_up="Z",
        use_mesh_modifiers=True,
        mesh_smooth_type="FACE",
        colors_type="LINEAR",
        use_triangles=True,
        bake_anim=False,
        add_leaf_bones=False,
    )
    return ob


def loft(rows, mat=0, n=32, q=1, axis=0, metal=False):
    # Cross-section superellipse, taper and chine controlled independently at each station
    rings = []
    for x, y, z, w, h in rows:
        ring = []
        for i in range(n):
            t = tau * i / n
            u = cos(t)
            a = sin(t)
            u = w * u * max(0.000001, abs(u)) ** (q - 1)
            a = h * a * max(0.000001, abs(a)) ** (q - 1)
            ring.append(vert((x, y + u, z + a) if not axis else (x + u, y + a, z)))
        rings.append(ring)

    def shell_uv(a):
        px, py, pz = v[a]
        # Unroll the shoulder instead of projecting vertical skin onto the dorsal stripe.
        return ((10 + px) / 21, 0.5 + (py + (1 if py > 0 else -1) * 0.63 * max(0, 0.49 - pz)) / 21)

    for j, r in enumerate(rings[1:]):
        p = rings[j]
        for i in range(n):
            t = (i + 1) % n
            face(
                [p[i], p[t], r[t], r[i]],
                mat,
                True,
                [
                    (a / n, 1 - b / (len(rows) - 1))
                    for a, b in [(i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1)]
                ]
                if metal
                else [shell_uv(a) for a in (p[i], p[t], r[t], r[i])]
                if key == "J20" and mat == 0 and n >= 32
                else None,
            )
    if metal and rows[0] == rows[-1]:
        # Weld the two coincident ends of an annular profile, leaving the bore open.
        for j in range(-n, 0):
            f[j] = [i - n * (len(rows) - 1) if i >= len(v) - n else i for i in f[j]]
        del v[-n:]
    else:
        for ring in [rings[0], rings[-1]]:
            face(ring, mat, False)


def rail(x, y, z, L, w, h, m=2):
    loft(
        [(x + u * L, y, z, w * r, h * r) for u, r in [(-0.5, 0.51), (-0.45, 1), (0.35, 1), (0.5, 0.38)]],
        m,
        8,
        0.34,
    )


def foil(stations, side, vertical=False, mat=0, angle=0):
    # Fin stations use (height, leading, trailing, lateral, thickness)
    path = [
        (0, 0),
        (0.036, 0.58),
        (0.12, 0.86),
        (0.3, 1),
        (0.58, 0.78),
        (0.765, 0.47),
        (0.96, 0.14),
        (1, 0.065),
        (1, -0.065),
        (0.76, -0.36),
        (0.31, -0.69),
        (0.08, -0.56),
    ]
    rings = []
    for span, le, te, h, r in stations:
        ring = []
        for t, d in path:
            x = le + (te - le) * t
            y, z = (h + r * d, span) if vertical else (span, h + r * d)
            ring.append(
                vert((x, side * (cos(angle) * y - sin(angle) * z), sin(angle) * y + cos(angle) * z))
            )
        rings.append(ring)
    for j, (a, c) in enumerate(zip(rings, rings[1:])):
        for i in range(len(path)):
            t = (i + 1) % len(path)
            uv = None
            if vertical and mat == 0 and stations[0][0] >= 0:
                uv = [
                    (
                        0.016 + 0.46 * (1 - path[l][0])
                        if (side == -1) == (i < 7)
                        else 0.016 + 0.46 * path[l][0],
                        0.012
                        + 0.145 * (stations[k][0] - stations[0][0]) / (stations[-1][0] - stations[0][0]),
                    )
                    for k, l in [(j, i), (j, t), (j + 1, t), (j + 1, i)]
                ]
                if key == "J20":
                    # Horizontal numbers retain their aspect ratio on swept fins.
                    direction = 1 if (side == -1) == (i < 7) else -1
                    uv = [
                        (0.25 + direction * (v[k][0] + 7.98) / 19, old[1])
                        for k, old in zip([a[i], a[t], c[t], c[i]], uv)
                    ]
            face([a[i], a[t], c[t], c[i]], mat, i not in (7, 11), uv)
    for r in [rings[0], rings[-1]]:
        face(r, mat, False)


def engine(x, y, z, r, flat=False):
    # Annular casing, articulated overlapping petals, ceramic liner and stepped flameholder
    def ring(profile, m=2):
        loft(
            [(x + a * r, y, z, c * r, c * r * (0.55 if flat else 1)) for a, c in profile],
            m,
            54,
            0.42 if flat else 1,
            metal=True,
        )

    ring([(0.87, 1.15), (1.03, 1.17), (1.19, 1.09), (1.39, 1.09)])
    ring([(0.02, 0.82), (0.84, 0.99), (0.85, 1.07), (0.01, 0.86), (0.02, 0.82)])
    for i in range(18):
        rings = []
        for dx, rad, spread in [
            (-0.037 if i % 2 else -0.09, 0.91, 0.15),
            (0.31, 1.025, 0.166),
            (0.91, 1.16, 0.168),
        ]:
            a = tau * i / 18
            rings.append(
                [
                    vert((x + dx * r, y + cos(t) * c * r, z + sin(t) * c * r * (0.56 if flat else 1)))
                    for t, c in [
                        (a - spread, rad - 0.06),
                        (a - spread, rad),
                        (a, rad + 0.022),
                        (a + spread, rad),
                        (a + spread, rad - 0.06),
                    ]
                ]
            )
        for a, c in zip(rings, rings[1:]):
            for j in range(5):
                t = (j + 1) % 5
                face(
                    [a[j], a[t], c[t], c[j]],
                    2,
                    False,
                    [
                        (i / 18 + 0.003 + j * 0.011, u)
                        for j, u in [(j, 0.12), (t, 0.12), (t, 0.91), (j, 0.91)]
                    ],
                )
        for a in rings[::2]:
            face(a, 2, False)
    if key in FLEET and not flat:
        # Piston sleeves sit proud of each petal. The two bands form the moving collar.
        for d, c in [(0.865, 1.185), (0.978, 1.203)]:
            ring(
                [
                    (d - 0.03, c - 0.06),
                    (d, c),
                    (d + 0.047, c),
                    (d + 0.059, c - 0.06),
                    (d - 0.03, c - 0.06),
                ]
            )
        for i in range(18):
            angle = tau * i / 18
            for stations in [
                [(0.23, 1.033, 0.022), (0.36, 1.071, 0.031), (0.68, 1.151, 0.031)],
                [(0.53, 1.111, 0.041), (0.58, 1.131, 0.056), (0.84, 1.175, 0.056), (0.89, 1.182, 0.032)],
            ]:
                loft(
                    [
                        (x + dx * r, y + c * r * cos(angle), z + c * r * sin(angle), w * r, w * r)
                        for dx, c, w in stations
                    ],
                    2,
                    8,
                )
        # Concentric flameholder grids and six radial struts inside the liner.
        for c in [0.36, 0.61]:
            ring([(0.47, c), (0.49, c + 0.031), (0.54, c + 0.03), (0.54, c - 0.023), (0.47, c)])
        for i in range(6):
            a = tau * i / 6
            bars = []
            for c in [0.31, 0.81]:
                bars.append(
                    [
                        vert(
                            (
                                x + r * u,
                                y + r * (c * cos(a) - w * sin(a)),
                                z + r * (c * sin(a) + w * cos(a)),
                            )
                        )
                        for u, w in [(0.51, -0.018), (0.51, 0.018), (0.55, 0.018), (0.55, -0.018)]
                    ]
                )
            for j in range(4):
                t = (j + 1) % 4
                face([bars[0][j], bars[0][t], bars[1][t], bars[1][j]], 2, False)
            for bar in bars:
                face(bar, 2, False)
    # Burner plate has radial UVs
    disk = [
        vert(
            (
                x + 0.62 * r,
                y + 0.865 * r * cos(i * tau / 48),
                z + 0.865 * r * sin(i * tau / 48) * (0.55 if flat else 1),
            )
        )
        for i in range(48)
    ]
    face(
        disk[::-1],
        3,
        False,
        [(0.5 + 0.49 * cos(i * tau / 48), 0.5 + 0.49 * sin(i * tau / 48)) for i in reversed(range(48))],
    )
    for t in [0.26, 0.51]:
        ring([(t, 0.826), (t + 0.04, 0.843), (t + 0.05, 0.805), (t + 0.01, 0.799), (t, 0.826)])
    for i in range(12):
        t = i * tau / 12
        rail(
            x + 0.43 * r,
            y + 0.79 * r * cos(t),
            z + 0.79 * r * sin(t) * (0.55 if flat else 1),
            r * 0.83,
            r * 0.023,
            r * 0.023,
        )


def cockpit(x, z, l, w):
    if key == "J20":
        # Raised sill, seat shell, head-rest and the combiner glass in front of the pilot.
        loft(
            [
                (x + l * u, 0, z + 0.064, w * a, 0.147 * a)
                for u, a in [
                    (-0.54, 0.1),
                    (-0.35, 0.81),
                    (-0.14, 1.06),
                    (0.13, 1.05),
                    (0.35, 0.74),
                    (0.49, 0.08),
                ]
            ],
            4,
            32,
            0.52,
        )
        rail(x - 0.61, 0, 0.952, 0.17, 0.222, 0.228, 4)
        rail(x - 0.539, 0, 1.113, 0.153, 0.151, 0.121, 6)
        rail(x - 0.257, 0, 0.904, 0.47, 0.253, 0.102, 5)
        rail(x + 0.59, 0, 0.893, 0.31, 0.338, 0.124, 4)
        for sign in [-1, 1]:
            rail(x - 0.531, 0.188 * sign, 1.081, 0.131, 0.029, 0.103, 2)
            rail(x - 0.488, 0.189 * sign, 1.158, 0.036, 0.033, 0.026, 7)
            rail(x - 0.284, 0.142 * sign, 0.992, 0.31, 0.036, 0.036, 7)
            rail(x + 0.185, 0.292 * sign, 0.867, 0.761, 0.038, 0.031, 2)
            rail(x + 0.387, 0.138 * sign, 1.012, 0.098, 0.014, 0.086, 4)
        rail(x + 0.383, 0, 1.078, 0.021, 0.123, 0.074, 1)
        # Flight helmet, wraparound visor, earcups and oxygen mask.
        loft(
            [
                (x + u, 0, 1.112, w, h)
                for u, w, h in [
                    (-0.437, 0.059, 0.061),
                    (-0.38, 0.123, 0.141),
                    (-0.299, 0.143, 0.158),
                    (-0.24, 0.136, 0.14),
                    (-0.177, 0.098, 0.106),
                    (-0.155, 0.032, 0.042),
                ]
            ],
            5,
            28,
        )
        loft(
            [
                (x + u, 0, 1.122, w, h)
                for u, w, h in [
                    (-0.317, 0.145, 0.051),
                    (-0.235, 0.142, 0.082),
                    (-0.158, 0.11, 0.072),
                    (-0.124, 0.051, 0.047),
                ]
            ],
            6,
            24,
        )
        rail(x - 0.172, 0, 1.047, 0.151, 0.083, 0.061, 4)
        for sign in [-1, 1]:
            rail(x - 0.311, sign * 0.137, 1.078, 0.121, 0.026, 0.066, 4)
        for i in range(9):
            rail(x - 0.126 + 0.014 * i, 0, 1.043 - 0.014 * i, 0.034, 0.029, 0.024, 4)
    for scale, dz, m in [(1, 0, 1)] if key == "J20" else [(1.07, -0.09, 2), (1, 0, 1)]:
        loft(
            [
                (x + l * u, 0, z + dz + w * 0.16 * c, w * a * scale, w * 0.96 * c)
                for u, a, c in [
                    (-0.55, 0.13, 0.07),
                    (-0.38, 0.71, 0.61),
                    (-0.23, 0.93, 0.92),
                    (-0.08, 1, 1),
                    (0.11, 0.99, 0.98),
                    (0.24, 0.91, 0.86),
                    (0.4, 0.6, 0.49),
                    (0.51, 0.065, 0.06),
                ]
            ],
            m,
            28,
        )
    if key in FLEET:
        # Conformal frame, bevelled lip and locking rail.
        for off, a, c in [(0.24, 0.91, 0.86), (-0.38, 0.71, 0.61)]:
            loft(
                [
                    (x + l * off + dx, 0, z + w * 0.16 * c, w * a * r, w * 0.96 * c * r)
                    for dx, r in [(-0.066, 0.965), (-0.043, 1.046), (0.042, 1.046), (0.066, 0.965)]
                ],
                2,
                40,
            )
        for side in (-1, 1):
            loft(
                [
                    (x + l * u, side * w * a, z + 0.041, 0.032, 0.038)
                    for u, a in [
                        (-0.38, 0.735),
                        (-0.23, 0.975),
                        (-0.08, 1.062),
                        (0.11, 1.05),
                        (0.24, 0.96),
                        (0.4, 0.62),
                    ]
                ],
                2,
                8,
            )
            for i in (-0.19, 0.04, 0.175):
                rail(x + i * l, side * w, z + 0.034, 0.109, 0.041, 0.033, 0)
        return
    for off, r in [(0.213, 0.96), (-0.335, 0.79)]:
        loft(
            [(x + l * off + dx, 0, z + w * 0.144, w * r, w * r * 0.94) for dx in [-0.032, 0.032]], 2, 28
        )


def fighter(k):
    start(k)
    name, nose, tail, sep, fin, cant, wing, stab, _ = FLEET[k]
    small = k == "F16"
    width = 0.83 if small else 1.89 if k == "Su57" else 1.62
    # Blended shoulder, waisted forebody, ogival radome
    loft(
        [
            (x, y, z, w, h)
            for x, y, z, w, h in [
                (tail + 0.6, 0, 0.035, 0.31, 0.15),
                (tail + 1.31, 0, 0.04, width * 0.84, 0.48),
                (-5.45, 0, 0.045, width, 0.59),
                (-3.9, 0, 0.08, width * 1.08, 0.63),
                (-1.05, 0, 0.07, width, 0.704),
                (1.2, 0, 0.05, width * 0.95, 0.75),
                (nose * 0.33, 0, 0.04, width * 0.69, 0.745),
                (nose * 0.455, 0, 0.035, 0.774, 0.69),
                (nose * 0.61, 0, 0.015, 0.674, 0.592),
                (nose * 0.743, 0, -0.053, 0.542, 0.47),
                (nose * 0.836, 0, -0.117, 0.404, 0.344),
                (nose * 0.932, 0, -0.205, 0.209, 0.165),
                (nose, 0, -0.29, 0.016, 0.014),
            ]
        ],
        0,
        64 if k == "J20" else 40,
        0.76 if not small else 0.95,
    )
    loft(
        [
            (-5.3, 0, 0.41, 0.19, 0.15),
            (-2, 0, 0.56, 0.48, 0.23),
            (0.1, 0, 0.63, 0.6, 0.26),
            (nose * 0.29, 0, 0.61, 0.6, 0.28),
            (nose * 0.5, 0, 0.53, 0.51, 0.21),
        ],
        0,
        28,
    )
    cockpit(nose * 0.476, 0.665, nose * (0.435 if k == "F15" else 0.354), 0.548 if small else 0.594)
    for s in (-1, 1):
        foil(wing, s)
        foil(stab, s)
        span, le, te, h, _ = wing[-1]
        rail((te + le) / 2, s * span, h, le - te + 0.1, 0.042, 0.046, 0)
        rail(le - 0.18, s * (span + 0.026), h, 0.26, 0.031, 0.031, 3)
        for yy in [1.92, 2.66, 3.65, 4.48]:
            if yy > span - 0.3:
                continue
            a, c = next((a, c) for a, c in zip(wing, wing[1:]) if a[0] <= yy < c[0])
            t = (yy - a[0]) / (c[0] - a[0])
            rail(
                a[2] * (1 - t) + c[2] * t + 0.27,
                s * yy,
                a[3] * (1 - t) + c[3] * t - 0.04,
                0.91,
                0.047,
                0.062,
                0,
            )
        if small and s < 0:
            continue
        y = s * sep
        r = 0.615 if small else 0.575
        loft(
            [
                (x, y, z, w, h)
                for x, w, h, z in [
                    (tail + 0.72, r * 1.12, r * 1.12, 0.04),
                    (tail + 1.33, r * 1.22, r * 1.22, 0.04),
                    (-4.3, r * 1.33, 0.752, 0.06),
                    (-2.6, r * 1.36, 0.722, 0.044),
                    (-0.21, 0.64, 0.514, 0.033),
                    (1.16, 0.51, 0.402, 0.01),
                ]
            ],
            0,
            32,
        )
        engine(tail, y, 0.04, r, k == "F22")
        # DSI inlet lip and recessed duct
        inlet = 2.68 if small else 3.16 if k == "F15" else 2.44
        iy = 0 if small else s * (sep + 0.37)
        iz = -0.606 if small else -0.22
        inlet_start = len(f)
        loft(
            [
                (-3, y, -0.15, 0.68, 0.52),
                (-0.7, iy * 0.87, iz, 0.75, 0.53),
                (inlet - 0.39, iy, iz, 0.625, 0.546),
                (inlet, iy, iz, 0.595, 0.51),
                (inlet + 0.028, iy, iz, 0.552, 0.467),
                (inlet - 0.038, iy, iz, 0.534, 0.452),
                (inlet - 0.42, iy, iz, 0.521, 0.438),
                (inlet - 1.03, iy * 0.95, iz, 0.438, 0.38),
            ],
            0,
            16,
            0.49,
        )
        # Duct walls turn back inside the nacelle, leaving a shadowed opening.
        for j in range(inlet_start + 4 * 16, len(f) - 2):
            indices[j] = 2
        indices[-1] = 2 if k == "J20" else 1
        fy = 0 if small else 1.7 if k == "Su57" else 1.34
        fx = tail + (1.65 if k == "J20" else 2.16)
        rail(fx + 0.36, s * fy, 0.29, 3.93, 0.205, 0.196, 0)
        foil(
            [
                (0.22, fx + 2.14, fx - 1.28, fy, 0.119),
                (0.65, fx + 1.4, fx - 1.32, fy + 0.11 * cant, 0.106),
                (fin, fx - 0.48, fx - 1.87, fy + cant, 0.038),
            ],
            s,
            True,
        )
        rail(fx - 1.17, (fy + cant) * s, fin, 1.41, 0.042, 0.055, 2)
        if k == "J20":
            foil([(-0.87, -7.52, -8.9, 1.73, 0.035), (-0.12, -5.88, -8.32, 1.33, 0.077)], s, True, 0)
            for j in range(7):
                rail(-6.87 + j * 0.108, s * 0.991, 0.674 + j * 0.003, 0.055, 0.109, 0.019)
            # Radar-warning fairing and formation strip on both tail booms.
            rail(-8.926, s * 1.34, 0.303, 0.395, 0.123, 0.102)
            rail(-7.26, s * 1.491, 0.397, 0.635, 0.028, 0.026, 2)
            rail(-7.26, s * 1.511, 0.409, 0.51, 0.014, 0.014, 3)
            for j in range(4):
                rail(-8.21 + j * 0.196, s * 1.341, 0.483, 0.12, 0.052, 0.014, 2)
            # Sawtooth joint at the engine heat shield.
            for j in range(9):
                a = (j + 0.5) * pi / 9
                points = []
                for dx, t, c in [(-0.33, a, 1.18), (0.08, a - 0.172, 1.206), (0.08, a + 0.172, 1.206)]:
                    points.append(vert((tail + 1.07 + dx, y + r * c * cos(t), 0.04 + r * c * sin(t))))
                face(points, 2, False)
        if k in ["F16", "F15"]:
            for side in [-1, 1] if small else [s]:
                yy = side * (4.96 if small else 3.21)
                rail(-2.31, yy, -0.026, 2.34, 0.082, 0.12)
                loft(
                    [
                        (-4.01, yy, -0.16, 0.085, 0.085),
                        (-1, yy, -0.16, 0.085, 0.085),
                        (-0.56, yy, -0.16, 0.013, 0.013),
                    ],
                    0,
                    12,
                )
                for a in [0, pi / 2]:
                    for t in [-1, 1]:
                        foil(
                            [(0.05, -3.51, -4.02, 0, 0.016), (0.32, -3.86, -4, 0, 0.01)], t, False, 2, a
                        )
                        # translate missile control surfaces to the underwing launch rail
                        for i in range(len(v) - 24, len(v)):
                            xx, yy0, zz = v[i]
                            v[i] = (xx, yy0 + yy, zz - 0.16)
    rail(-0.63, 0, 0.858, 1.8, 0.092, 0.05, 0)
    foil([(0.78, 1.19, 0.63, 0, 0.045), (1.15, 0.81, 0.57, 0, 0.015)], 1, True, 2)
    finish(name)


def heavy():
    start("B2")
    for s in [-1, 1]:
        foil(
            [
                (0, 10.45, -9.8, 0.1, 1.3),
                (3.55, 7.52, -7.8, 0.23, 0.97),
                (6.6, 4.87, -10.35, 0.04, 0.62),
                (10.25, 1.9, -7.23, 0.06, 0.48),
                (13.43, -0.75, -9.85, 0.08, 0.41),
                (21.55, -7.6, -8.87, 0.15, 0.18),
                (26.05, -11.33, -11.83, 0.32, 0.058),
            ],
            s,
        )
        loft(
            [
                (-7.41, s * 3.5, 0.71, 0.88, 0.41),
                (-4, s * 3.5, 0.66, 1.34, 0.85),
                (2.3, s * 3.5, 0.89, 1.25, 0.68),
                (4.32, s * 3.5, 0.7, 0.98, 0.35),
            ],
            0,
            24,
            0.67,
        )
        rail(4.11, s * 3.5, 1.02, 0.53, 1.02, 0.225, 1)
        engine(-7.65, s * 3.5, 0.72, 0.65, True)
        rail(-11.45, s * 26.03, 0.32, 0.38, 0.08, 0.06, 3)
    loft(
        [
            (-8, 0, 0.24, 0.28, 0.24),
            (1.5, 0, 0.5, 1.85, 1.35),
            (5.4, 0, 0.67, 1.65, 1.17),
            (8.3, 0, 0.38, 1.08, 0.93),
            (10.34, 0, 0.08, 0.14, 0.1),
        ]
    )
    cockpit(6.31, 1.35, 3.22, 0.93)
    finish(NAMES[key])
    start("E2D")
    loft(
        [
            (x, 0, z, r, 1.09 * r)
            for x, z, r in [
                (-8, 0.32, 0.22),
                (-5, 0.21, 0.64),
                (-3, 0.07, 0.91),
                (0, 0, 1.06),
                (4, 0, 1.06),
                (6, 0.01, 0.964),
                (7.24, -0.13, 0.74),
                (7.82, -0.2, 0.49),
                (8.25, -0.24, 0.06),
            ]
        ]
    )
    cockpit(6.6, 0.44, 2.73, 0.84)
    for s in [-1, 1]:
        foil([(0, 2.28, -1.25, 0.81, 0.28), (9.42, 1.53, -0.63, 1.22, 0.107)], s)
        foil([(0, -6.09, -8.27, 0.63, 0.14), (4.18, -6.26, -8.07, 0.71, 0.09)], s)
        for y in (1.63, 3.78):
            foil([(-0.37, -6.34, -7.86, y, 0.065), (1.95, -6.69, -8.05, y, 0.054)], s, True)
        y = s * 3.17
        loft(
            [
                (-2.28, y, 0.4, 0.14, 0.14),
                (-0.55, y, 0.39, 0.62, 0.74),
                (2.6, y, 0.44, 0.645, 0.73),
                (3.83, y, 0.49, 0.43, 0.49),
            ]
        )
        loft([(3.82, y, 0.49, 0.48, 0.48), (4.4, y, 0.49, 0.27, 0.27), (4.74, y, 0.49, 0.02, 0.02)], 2)
        for j in range(8):
            foil(
                [
                    (0.21, 4.23, 3.98, 0, 0.04),
                    (1.63, 4.17, 3.94, 0.24, 0.06),
                    (2.01, 4.03, 3.91, 0.34, 0.043),
                ],
                1,
                False,
                2,
                j * pi / 4,
            )
            for i in range(len(v) - 36, len(v)):
                x, yy, z = v[i]
                v[i] = (x, y + yy, 0.49 + z)
        foil([(0.85, -0.53, -2.36, 0.92, 0.11), (2.6, -1, -2.71, 0.52, 0.07)], s, True, 2)
    loft(
        [
            (-1.66, 0, z, r, r)
            for z, r in [
                (2.41, 1.1),
                (2.62, 3.47),
                (2.83, 3.88),
                (3.01, 3.62),
                (3.28, 2.11),
                (3.34, 0.56),
            ]
        ],
        1,
        64,
        1,
        1,
    )
    rail(-1.66, 0, 3.24, 4.81, 0.24, 0.118, 0)
    rail(-6, 0, 0.43, 1, 0.05, 0.065, 3)
    finish(NAMES[key])
    start("PL15")
    loft(
        [
            (x, 0, 0, r, r)
            for x, r in [
                (-1.95, 0.093),
                (-1.74, 0.115),
                (1.24, 0.115),
                (1.62, 0.092),
                (1.85, 0.05),
                (1.99, 0.008),
            ]
        ]
    )
    for j in range(4):
        for x, l, r in [(-1.91, 0.55, 0.37), (-0.3, 1.11, 0.262)]:
            foil(
                [(0.09, x + l, x, 0, 0.017), (r, x + l * 0.42, x - 0.054, 0, 0.009)],
                1,
                False,
                0,
                pi / 4 + pi * j / 2,
            )
    for x in [-1.66, -0.56, 1.06]:
        rail(x, 0, 0, 0.052, 0.119, 0.119)
    engine(-1.99, 0, 0, 0.094)
    finish(NAMES[key])
    for part in ["EnginePod", "MissileBay", "RadarTower"]:
        start("B2")
        if part == "EnginePod":
            loft(
                [
                    (x, 0, 0, r, r * 0.82)
                    for x, r in [(-2.81, 0.97), (-1.57, 1.32), (1.57, 1.28), (2.5, 0.88)]
                ],
                0,
                32,
                0.73,
            )
            engine(-3.43, 0, 0, 0.89)
            rail(2.4, 0, 0, 0.34, 0.84, 0.62, 1)
        elif part == "MissileBay":
            rail(0, 0, 0.1, 5.2, 1.41, 0.61, 0)
            for j in range(5):
                y = (j - 2) * 0.491
                rail(0, y, 0.61, 4.71, 0.226, 0.21)
                rail(0, y, 0.77, 3.95, 0.14, 0.131, 0)
                rail(1.52, y, 0.904, 0.26, 0.108, 0.019, 3)
        else:
            rail(0, 0, 0.05, 4.68, 1.5, 0.46, 0)
            loft(
                [
                    (0, 0, z, r, r * 0.81)
                    for z, r in [
                        (0.23, 0.57),
                        (0.55, 0.72),
                        (0.76, 2.45),
                        (0.91, 2.45),
                        (1.22, 1.9),
                        (1.32, 0.41),
                    ]
                ],
                2,
                48,
                1,
                1,
            )
            rail(0, 0, 1.29, 2.12, 0.05, 0.07, 3)
        finish("BossPart_" + part)


for k in FLEET:
    fighter(k)
heavy()

# Scenery, vapor surfaces and shrapnel

import numpy as np

from relief import terrain, ridges, erode


def surface(x, y, h, mat, repeat, water=False):
    oy, ox = h.shape
    base = len(v)
    for j in range(oy):
        for i in range(ox):
            z = h[j, i]
            depths.append(z)
            vert((x[j, i], y[j, i], 0.2 if water else z))
    for j in range(oy - 1):
        for i in range(ox - 1):
            if water and h[j : j + 2, i : i + 2].min() > 35:
                continue
            if mat == 0 and h[j : j + 2, i : i + 2].max() < -3:
                continue
            p = base + j * ox + i
            ids = [p, p + 1, p + 1 + ox, p + ox]
            face(
                ids,
                mat,
                True,
                [(v[ii][0] / repeat, v[ii][1] / repeat + 0.0021 * v[ii][2]) for ii in ids],
            )


start("terrain")
slots = ["M_Slot_TerrainLand", "M_Slot_RealisticOcean", "M_Env_Pines"]
depths = []
x, y, h = terrain()
surface(x, y, h, 0, 88)
surface(x[::2, ::2], y[::2, ::2], h[::2, ::2], 1, 66, True)
# Pine stands. Match each strip to the local contour and bury the lower edge.
# Preserve the original tile extent so all five sections can still wrap.
trees = np.random.default_rng(182)
gy, gx = np.gradient(h, 2200 / 480, 1320 / 288)
slope = np.hypot(gy, gx)
stands = ridges(289, 481, 4, 828)
sites = np.argwhere(
    (h > 6)
    & (h < 120)
    & (abs(x) < 646)
    & (abs(y) < 641)
    & (slope < 0.94)
    & (trees.random(h.shape) < (0.46 + 0.24 * stands - 0.27 * slope))
)
for j, i in sites:
    size = trees.uniform(10, 22)
    a = trees.uniform(-0.71, 0.71)
    dx, dy = size * 0.5 * sin(a), size * 0.5 * cos(a)
    dz = dx * gx[j, i] + dy * gy[j, i]
    row = trees.integers(4)
    points = []
    coords = []
    for side, t in [(-1, 0), (1, 0), (1, 1), (-1, 1)]:
        px = x[j, i] + dx * side
        py = y[j, i] + dy * side
        pz = h[j, i] + dz * side + size * (0.79 * t - 0.23)
        points.append(vert((px, py, pz)))
        coords.append((0.5 + 0.5 * side, 1 - (row + 1 - t) * 0.25))
        depths.append(0)
    face(points, 2, False, coords)
print("Pine stands:", len(sites))
finish("Env_TerrainTile", closed=False)
start("massif")
slots = ["M_MassifRock"]
y, x = np.mgrid[-161:161:100j, -155:155:100j]
t = np.maximum(0, 1 - np.hypot(x, y) / 150)
h = erode(159 * t**1.18 + 24 * ridges(100, 100, 5, 717) * np.sqrt(t)) - 15
surface(x, y, h, 0, 76)
finish("Env_FloatingIsland_Rock", closed=False)

start("cloud")
slots = ["M_CloudSlot"]
# Curved, two-sided bank. Each instance selects one quarter of the volume atlas.
for row in range(5):
    for column in range(13):
        u, w = column / 12, row / 4
        vert((9 * (u - 0.5) ** 2, 100 * (0.5 - u), 50 * (0.5 - w)))
for j in range(4):
    for i in range(12):
        k = j * 13 + i
        face(
            [k, k + 1, k + 14, k + 13],
            uv=[(a / 12, 1 - b / 16) for a, b in [(i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1)]],
        )
finish("Env_CloudCluster", closed=False)


def plume(sonic=False):
    global slots
    start("vapor")
    slots = ["M_VFX_Shockwave" if sonic else "M_VFX_AfterburnerCyan"]
    for layer in range(1 if sonic else 2):
        rings = []
        for i in range(25):
            t = i / 24
            r = (
                0.4 + 4.3 * t**0.72
                if sonic
                else (0.535 if not layer else 0.32)
                * (1 - 0.92 * t**2)
                * (0.98 + 0.081 * sin(t * 8 * pi))
            )
            x = 1.2 - 4.2 * t if sonic else 0.03 - t * (4.85 if not layer else 3.45)
            rings.append([vert((x, r * cos(j * tau / 32), r * sin(j * tau / 32))) for j in range(32)])
        for i, (p, q) in enumerate(zip(rings, rings[1:])):
            for j in range(32):
                l = (j + 1) % 32
                face(
                    [p[j], q[j], q[l], p[l]],
                    0,
                    True,
                    [(a / 24, 1 - b / 32) for a, b in [(i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1)]],
                )
    finish("VFX_SonicBoomCone" if sonic else "VFX_AfterburnerCone", "VFX_Meshes", False)


plume()
plume(True)
import shutil

shutil.copyfile(
    ROOT / "FBX/VFX_Meshes/SM_VFX_AfterburnerCone.fbx", ROOT / "FBX/SM_VFX_AfterburnerCone.fbx"
)

# Fractured wing skin and engine shrapnel with curled, incandescent torn edges.
for variant in ["A", "B"]:
    start("debris")
    slots = ["M_Jet_EnemyHull", "M_DarkMetal", "M_Emissive_Red"]
    for j in range(5):
        a = j * 0.073 - 0.15
        rail(
            random.uniform(-0.08, 0.08),
            a,
            0.46 * a if variant == "A" else 4 * a * a,
            0.86 - j * 0.061,
            0.046,
            0.019,
            0 if j % 2 == 0 else 1,
        )
        rail(0.3 - j * 0.053, a, 0.46 * a if variant == "A" else 4 * a * a, 0.064, 0.036, 0.029, 2)
    loft(
        [
            (-0.33, 0, -0.06, 0.066, 0.063),
            (0.21, 0, -0.08, 0.072, 0.091),
            (0.34, 0, -0.047, 0.024, 0.051),
        ],
        1,
        10,
    )
    finish("VFX_DebrisChunk_" + variant, "VFX_Meshes")

start("fire")
slots = ["M_VFX_ExplosionCore"]
for angle in [-0.63, 0.5]:
    # A curved billboard avoids the hard intersection of planar crossed quads.
    grid = []
    for j in range(9):
        t = (j - 4) * 0.5
        row = []
        for i in range(9):
            a = (i - 4) * 0.5
            x = 0.106 * (a * a + t * t) - 0.34
            row.append(vert((x * cos(angle) - a * sin(angle), x * sin(angle) + a * cos(angle), t)))
        grid.append(row)
    for j in range(8):
        for i in range(8):
            idx = [(j, i), (j + 1, i), (j + 1, i + 1), (j, i + 1)]
            face([grid[y][x] for y, x in idx], 0, True, [(x / 8, y / 8) for y, x in idx])
finish("VFX_ExplosionCard", closed=False)
start("shield")
slots = ["M_Emissive_Amber"]
loft(
    [(0, 0, sin(t), max(0.001, cos(t)), max(0.001, cos(t))) for t in np.linspace(-pi / 2, pi / 2, 25)],
    0,
    40,
    1,
    1,
    True,
)
finish("VFX_ShieldHexSphere", "VFX_Meshes")

# Reserve scenery assets use the same world-space rock materials as the coastal tiles.
start("cap")
slots = ["M_Env_Slot_002"]
loft(
    [
        (0, 0, z, r, r * 0.91)
        for z, r in [(0.32, 10.2), (0.7, 12.1), (1.5, 11.1), (2.4, 8.7), (3.2, 4.1)]
    ],
    0,
    46,
    0.93,
    1,
)
finish("Env_FloatingIsland_Cap")
start("arch")
slots = ["M_Env_Slot_003"]
for s in [-1, 1]:
    loft(
        [
            (0, s * y, z, r, r * 1.27)
            for z, y, r in [
                (-22, 30, 7.1),
                (-15, 29, 7.8),
                (-4, 28, 5.3),
                (5, 26, 5.7),
                (11, 23, 6.25),
                (17, 20, 6.5),
                (21, 17, 4.5),
            ]
        ],
        0,
        20,
        0.65,
        1,
    )
loft(
    [
        (0, 0, z, r, w)
        for z, r, w in [
            (11, 1.8, 6),
            (14, 4.5, 18),
            (18, 6.8, 24),
            (21, 6.2, 24),
            (25, 3.6, 17),
            (26, 1.9, 6),
        ]
    ],
    0,
    36,
    0.69,
    1,
)
for i, (x, y, z) in enumerate(v):
    v[i] = (
        x + random.uniform(-0.71, 0.71),
        y + random.uniform(-0.67, 0.67),
        z + random.uniform(-0.52, 0.52),
    )
finish("Env_CanyonArch")
start("tower")
slots = ["M_Env_Slot_005"]
loft(
    [
        (0, 0, z, r, r)
        for z, r in [
            (-26, 4.6),
            (-23, 4.2),
            (-19, 3.1),
            (14, 1.71),
            (19, 2.06),
            (20.5, 1.43),
            (23, 1.43),
        ]
    ],
    0,
    16,
    1,
    1,
)
for z in [-21, -16, 12, 17, 19]:
    r = 3.71 if z < 0 else 2.25
    loft([(0, 0, z + t, r, r) for t in [-0.22, 0.22]], 0, 32, 1, 1)
finish("Env_SkyPylon_Body")
start("ring")
slots = ["M_Env_Slot_006"]
loft(
    [
        (x, 0, 27.4, r, r)
        for x, r in [
            (-0.69, 5.63),
            (-0.63, 6.1),
            (-0.48, 6.36),
            (0.48, 6.36),
            (0.63, 6.1),
            (0.69, 5.63),
            (-0.69, 5.63),
        ]
    ],
    0,
    72,
    1,
    0,
    True,
)
finish("Env_SkyPylon_Ring")

for i, (name, ob) in enumerate(assets.items()):
    ob.location = (i % 4 * 43, i // 4 * 65, 0)
    ob.hide_set("_Env_" in name or "_VFX_" in name)
b.ops.object.select_all(action="DESELECT")
hero = assets["SM_PlayerJet_Typeceptor"]
hero.select_set(True)
b.context.view_layer.objects.active = hero
b.ops.wm.save_as_mainfile(
    filepath=str(ROOT / "Blend/Typeceptor_CoreAssets.blend"), compress=True, relative_remap=False
)
b.ops.file.make_paths_relative()
b.ops.wm.save_as_mainfile(filepath=b.data.filepath, compress=True)
