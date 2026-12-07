# Models the pool room and exports Models/*.fbx. Run: blender -b -P Scripts/make_room.py
# Metres, the cloth surface at z = 0 (so the floor is at -0.82). One mesh per material.
import math
import os

import bmesh
import bpy

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Models")
FLOOR = -0.82
HALF_X, HALF_Y, TOP = 4.2, 3.4, 2.8      # the top view camera hangs at 2.6

bpy.ops.wm.read_factory_settings(use_empty=True)
groups = {}


def finish(obj, group):
    uv = obj.data.uv_layers.active or obj.data.uv_layers.new()
    for face in obj.data.polygons:
        normal = max(range(3), key=lambda i: abs(face.normal[i]))
        axes = [i for i in range(3) if i != normal]
        for loop in face.loop_indices:
            co = obj.data.vertices[obj.data.loops[loop].vertex_index].co
            uv.data[loop].uv = (co[axes[0]], co[axes[1]])
    groups.setdefault(group, []).append(obj)
    return obj


def box(group, x0, x1, y0, y1, z0, z1):
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1)
    for v in bm.verts:
        v.co = ((x0, x1)[v.co.x > 0], (y0, y1)[v.co.y > 0], (z0, z1)[v.co.z > 0])
    data = bpy.data.meshes.new(group)
    bm.to_mesh(data)
    bm.free()
    obj = bpy.data.objects.new(group, data)
    bpy.context.collection.objects.link(obj)
    return finish(obj, group)


def cone(group, x, y, z0, z1, r0, r1=None, caps=True, sides=32):
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=caps, segments=sides, radius1=r0, radius2=r0 if r1 is None else r1, depth=z1 - z0)
    bmesh.ops.translate(bm, verts=bm.verts, vec=(x, y, (z0 + z1) / 2))
    data = bpy.data.meshes.new(group)
    bm.to_mesh(data)
    bm.free()
    obj = bpy.data.objects.new(group, data)
    bpy.context.collection.objects.link(obj)
    return finish(obj, group)


box("SM_Floor", -HALF_X, HALF_X, -HALF_Y, HALF_Y, FLOOR - 0.1, FLOOR)
box("SM_Ceiling", -HALF_X, HALF_X, -HALF_Y, HALF_Y, TOP, TOP + 0.1)
for s in (-1, 1):
    box("SM_Walls", -HALF_X, HALF_X, *sorted((s * HALF_Y, s * (HALF_Y + 0.1))), FLOOR, TOP)
    box("SM_Walls", *sorted((s * HALF_X, s * (HALF_X + 0.1))), -HALF_Y, HALF_Y, FLOOR, TOP)
    # Wainscot with a rail on top, all four walls.
    box("SM_Woodwork", -HALF_X, HALF_X, *sorted((s * (HALF_Y - 0.03), s * HALF_Y)), FLOOR, 0.15)
    box("SM_Woodwork", *sorted((s * (HALF_X - 0.03), s * HALF_X)), -HALF_Y, HALF_Y, FLOOR, 0.15)
    box("SM_Woodwork", -HALF_X, HALF_X, *sorted((s * (HALF_Y - 0.07), s * HALF_Y)), 0.15, 0.2)
    box("SM_Woodwork", *sorted((s * (HALF_X - 0.07), s * HALF_X)), -HALF_Y, HALF_Y, 0.15, 0.2)
    for i in range(-5, 6):
        box("SM_Woodwork", i * 0.72 - 0.03, i * 0.72 + 0.03, *sorted((s * (HALF_Y - 0.05), s * HALF_Y)), FLOOR, 0.15)
# Ceiling beams.
for x in (-2.8, -0.95, 0.95, 2.8):
    box("SM_Woodwork", x - 0.09, x + 0.09, -HALF_Y, HALF_Y, TOP - 0.16, TOP)

# Wall lamps: brass plate, glowing shade. Same spots as the lights in PoolGame.cpp.
for x, y in ((-1.8, -1), (1.8, -1), (-1.8, 1), (1.8, 1)):
    wall = y * HALF_Y
    box("SM_Brass", x - 0.04, x + 0.04, *sorted((wall, wall - y * 0.05)), 0.75, 0.95)
    cone("SM_Bulbs", x, wall - y * 0.11, 0.84, 0.99, 0.075, 0.05)
for s in (-1, 1):
    box("SM_Brass", *sorted((s * HALF_X, s * (HALF_X - 0.05))), -0.04, 0.04, 0.75, 0.95)
    cone("SM_Bulbs", s * (HALF_X - 0.11), 0, 0.84, 0.99, 0.075, 0.05)

# Framed pictures (a brass frame around a dark canvas).
for x, s in ((-0.7, -1), (0.7, -1), (0, 1)):
    face = s * HALF_Y
    box("SM_Brass", x - 0.4, x + 0.4, *sorted((face, face - s * 0.025)), 0.55, 1.15)
    box("SM_Leather", x - 0.36, x + 0.36, *sorted((face, face - s * 0.03)), 0.59, 1.11)

# Cue rack on the far wall.
for z in (-0.35, 0.65):
    box("SM_Woodwork", HALF_X - 0.12, HALF_X - 0.03, -1.9, -0.9, z, z + 0.08)
for i in range(6):
    y = -1.8 + i * 0.16
    cone("SM_Woodwork", HALF_X - 0.09, y, -0.5, 0.95, 0.016, 0.006, sides=12)
    cone("SM_Leather", HALF_X - 0.09, y, -0.5, -0.2, 0.018, 0.016, sides=12)

# Bar counter with stools along the other short wall.
box("SM_Woodwork", -HALF_X + 0.55, -HALF_X + 0.95, -1.8, 1.8, FLOOR, 0.25)
box("SM_Woodwork", -HALF_X + 0.45, -HALF_X + 1.08, -1.9, 1.9, 0.25, 0.31)
cone("SM_Brass", -HALF_X + 1.05, 0, FLOOR + 0.18, FLOOR + 0.2, 0.02)
box("SM_Brass", -HALF_X + 1.02, -HALF_X + 1.05, -1.8, 1.8, FLOOR + 0.16, FLOOR + 0.19)
for y in (-1.2, -0.4, 0.4, 1.2):
    x = -HALF_X + 1.35
    cone("SM_Leather", x, y, -0.1, -0.02, 0.17)
    cone("SM_Brass", x, y, FLOOR, -0.1, 0.03)
    cone("SM_Brass", x, y, FLOOR, FLOOR + 0.03, 0.19)
# Shelves with bottles behind the bar.
for z in (0.45, 0.85):
    box("SM_Woodwork", -HALF_X, -HALF_X + 0.22, -1.6, 1.6, z, z + 0.04)
    for i in range(18):
        y = -1.45 + i * 0.17
        tall = 0.18 + 0.05 * ((i * 7) % 3)
        group = ("SM_Brass", "SM_Leather", "SM_Shades")[(i * 5 + int(z * 10)) % 3]
        group = "SM_Bottles" if group == "SM_Shades" else group
        cone(group, -HALF_X + 0.12, y, z + 0.04, z + 0.04 + tall, 0.037, sides=16)
        cone(group, -HALF_X + 0.12, y, z + 0.04 + tall, z + 0.14 + tall, 0.013, sides=12)
groups.setdefault("SM_Leather", []).extend(groups.pop("SM_Bottles", []))

# One table lamp at the origin; the game places two or three. z = 0.98 .. 1.18, its rect light sits at 1.10.
for x in (0,):
    cone("SM_Shades", x, 0, 0.99, 1.16, 0.3, 0.09, caps=False, sides=48)
    cone("SM_Shades", x, 0, 1.16, 1.18, 0.09, 0.05)
    cone("SM_LampGlow", x, 0, 1.115, 1.12, 0.13)
    cone("SM_Rods", x, 0, 1.18, TOP, 0.012, sides=8)
    cone("SM_Rods", x, 0, 0.985, 0.995, 0.303, caps=False, sides=48)

for name, parts in groups.items():
    bpy.ops.object.select_all(action="DESELECT")
    for p in parts:
        p.select_set(True)
    bpy.context.view_layer.objects.active = parts[0]
    if len(parts) > 1:
        bpy.ops.object.join()
    bpy.context.view_layer.objects.active.name = name
    bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, name + ".fbx"), use_selection=True, mesh_smooth_type="EDGE")
