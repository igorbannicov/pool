# Models the three tables and exports Models/*_<Name>.fbx.
# Run: for t in Pool Snooker Pyramid; do blender -b -P Scripts/make_table.py -- $t; done
# Sizes in metres, the cloth surface at z = 0. Nose lines and jaws match PoolPhysics.cpp.
import math
import os
import sys

import bmesh
import bpy

NAME = sys.argv[-1]
# length, width, ball radius, corner gap, side gap, corner lean, side lean, corner shelf (as in PoolPhysics.cpp)
LENGTH, WIDTH, BALL, CORNER_GAP, SIDE_GAP, CORNER_LEAN, SIDE_LEAN, SHELF = {
    "Pool": (2.54, 1.27, 0.028575, 0.081, 0.064, 0.064, 0.0125, 0.038),
    "Snooker": (3.569, 1.778, 0.02625, 0.0608, 0.0525, 0.050, 0.012, 0.025),
    "Pyramid": (3.55, 1.775, 0.034, 0.0516, 0.0415, 0.050, 0.004, 0.020),
}[NAME]
X, Y = LENGTH / 2, WIDTH / 2
DEPTH = 0.05
K = BALL / 0.028575             # cushion and rail heights follow the ball size
OUTER = 0.12                    # rail edge beyond the nose line
LIP = 0.008                     # leather inside a casting
CASTING = 0.033                 # width of a side casting

# Where the facings end, at the back of the cushions.
CORNER_BACK = CORNER_GAP - CORNER_LEAN          # short of the corner, along the rail
SIDE_BACK = SIDE_GAP - SIDE_LEAN                # half opening of a side pocket


def corner_arc(a, b):
    """Centre and radius of the round back of a corner pocket; it joins both facing ends."""
    off = (DEPTH - CORNER_BACK) / 2
    return a * (X + off), b * (Y + off), math.hypot(CORNER_BACK + off, DEPTH - off)


# Pockets: arc centre x, y, radius w, direction away from the table, distance from the centre to the slate drop.
# Shelf is mouth line to the drop. WPA pool: 38 mm in the corners (allowed 25-57), 4 mm at the sides (0-9.5).
POCKETS = []
for a in (-1, 1):
    for b in (-1, 1):
        cx, cy, w = corner_arc(a, b)
        off = CORNER_GAP / 2 - SHELF / math.sqrt(2)
        drop = math.hypot(abs(cx) - X + off, abs(cy) - Y + off)
        POCKETS.append((cx, cy, w, math.atan2(b, a), drop))
POCKETS += [(0, b * (Y + DEPTH), SIDE_BACK, b * math.pi / 2, DEPTH - 0.004) for b in (-1, 1)]
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Models")


def mesh(name, verts, faces):
    data = bpy.data.meshes.new(name)
    data.from_pydata(verts, [], faces)
    bm = bmesh.new()
    bm.from_mesh(data)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(data)
    bm.free()
    obj = bpy.data.objects.new(name, data)
    bpy.context.collection.objects.link(obj)
    return obj


def prism(name, outline, z0, z1):
    n = len(outline)
    verts = [(x, y, z0) for x, y in outline] + [(x, y, z1) for x, y in outline]
    faces = [list(range(n)), list(range(n, 2 * n))]
    faces += [[i, (i + 1) % n, (i + 1) % n + n, i + n] for i in range(n)]
    return mesh(name, verts, faces)


def box(x, y, z0, z1):
    return prism("box", [(-x, -y), (x, -y), (x, y), (-x, y)], z0, z1)


def local(cx, cy, heading, points):
    """Pocket coordinates (u across, v away from the table) to table x, y."""
    fx, fy = math.cos(heading), math.sin(heading)
    return [(cx + u * fy + v * fx, cy - u * fx + v * fy) for u, v in points]


def arc(r, start=0.0, end=math.pi, n=32):
    return [(r * math.cos(start + (end - start) * i / n), r * math.sin(start + (end - start) * i / n)) for i in range(n + 1)]


def opening(pocket, grow=0.0):
    """The cut in the slate: round at the back, a rounder-than-straight lip towards the table."""
    cx, cy, w, heading, drop = pocket
    w, h = w + grow, (drop + grow) * 4 / 3
    p = ((-w, 0), (-1.17 * w, -h), (1.17 * w, -h), (w, 0))
    front = []
    for i in range(1, 32):
        t = i / 32
        k = ((1 - t) ** 3, 3 * t * (1 - t) ** 2, 3 * t * t * (1 - t), t ** 3)
        front.append(tuple(sum(k[j] * p[j][axis] for j in range(4)) for axis in (0, 1)))
    return local(cx, cy, heading, arc(w) + front)


def casting_outline(pocket, inner=None):
    """Horseshoe from one cushion end to the other, `inner` beyond the pocket arc. Without it, filled."""
    cx, cy, w, heading, _ = pocket
    if cx == 0:                 # side pocket: concentric arcs
        hole = [] if inner is None else arc(w + inner)[::-1]
        return local(cx, cy, heading, arc(w + LIP + CASTING) + hole)
    # Corner: the outside is the rounded corner of the table itself.
    a, b = math.copysign(1, cx), math.copysign(1, cy)
    outer = OUTER - (abs(cx) - X)
    back = CORNER_BACK
    pts = [(a * (X + OUTER), b * (Y - back))]
    pts += [(cx + a * u, cy + b * v) for u, v in arc(outer, 0, math.pi / 2, 24)]
    pts += [(a * (X - back), b * (Y + OUTER))]
    if inner is None:
        return pts + [(a * (X - back), b * (Y - back))]
    r, start = w + inner, math.radians(135)
    pts += [(cx + a * r * math.cos(t), cy + b * r * math.sin(t))
            for t in (start - math.pi * i / 32 for i in range(33))]
    return pts


def bevel(obj, width):
    mod = obj.modifiers.new("bevel", "BEVEL")
    mod.width, mod.segments, mod.limit_method = width, 3, "ANGLE"
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.modifier_apply(modifier=mod.name)


def cut(obj, tool, operation="DIFFERENCE"):
    mod = obj.modifiers.new("cut", "BOOLEAN")
    mod.operation = operation
    mod.solver = "EXACT"
    mod.object = tool
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.modifier_apply(modifier=mod.name)
    bpy.data.objects.remove(tool)


def unwrap(obj, wood=False):
    """Box-projected UVs in metres. On wood, U follows the grain: along each rail and down the legs."""
    uv = obj.data.uv_layers.new()
    for face in obj.data.polygons:
        normal = max(range(3), key=lambda i: abs(face.normal[i]))
        axes = [i for i in range(3) if i != normal]
        if wood:
            c = face.center
            grain = 2 if c.z < -0.12 else 1 if abs(c.x) > X + DEPTH - 0.001 and abs(c.y) < Y + DEPTH else 0
            if grain in axes:
                axes.sort(key=lambda i: i != grain)
        for loop in face.loop_indices:
            co = obj.data.vertices[obj.data.loops[loop].vertex_index].co
            uv.data[loop].uv = (co[axes[0]], co[axes[1]])


def export(name, parts):
    bpy.ops.object.select_all(action="DESELECT")
    for p in parts:
        p.select_set(True)
    bpy.context.view_layer.objects.active = parts[0]
    if len(parts) > 1:
        bpy.ops.object.join()
    obj = bpy.context.view_layer.objects.active
    obj.name = name
    bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, "%s_%s.fbx" % (name, NAME)), use_selection=True,
                             mesh_smooth_type="EDGE")


bpy.ops.wm.read_factory_settings(use_empty=True)

cloth = box(X + DEPTH, Y + DEPTH, -0.03, 0)
for pocket in POCKETS:
    cut(cloth, prism("hole", opening(pocket), -0.1, 0.1))
unwrap(cloth)
export("SM_Cloth", [cloth])

# Cushion cross-section: (distance back from the nose line, height). The nose overhangs.
PROFILE = [(0.014, 0.0), (0.0, 0.034 * K), (0.003, 0.039 * K), (DEPTH, 0.043 * K), (DEPTH, 0.0)]


SHOULDER = 0.018                # length over which the nose curves into a facing


def shoulder(end, lean, outward, d):
    """Points (along the rail, depth) from the nose face round onto the facing, for one profile depth."""
    corner = (end + outward * lean * d / DEPTH, d)
    length = math.hypot(lean, DEPTH)
    face = (outward * lean / length, DEPTH / length)
    nose = (corner[0] - outward * SHOULDER, d)
    reach = min(SHOULDER, length * (DEPTH - d) / DEPTH)
    tip = (corner[0] + face[0] * reach, d + face[1] * reach)
    return [tuple((1 - t) ** 2 * nose[i] + 2 * t * (1 - t) * corner[i] + t * t * tip[i] for i in (0, 1))
            for t in (k / 8 for k in range(9))]


def cushion(point, a, b, lean_a, lean_b):
    """point(s, d) maps a position along the rail and a depth to x, y. a < b are the nose ends."""
    rows = []
    for d, z in PROFILE:
        path = shoulder(a, lean_a, -1, d)[::-1] + shoulder(b, lean_b, 1, d)
        rows.append([(*point(s, depth), z) for s, depth in path])
    n, m = len(rows), len(rows[0])
    verts = [v for row in rows for v in row]
    faces = [[i * m + j, i * m + j + 1, (i + 1) % n * m + j + 1, (i + 1) % n * m + j]
             for i in range(n) for j in range(m - 1)]
    faces += [[i * m for i in range(n)], [i * m + m - 1 for i in range(n)]]
    return mesh("cushion", verts, faces)


cushions = []
for side in (-1, 1):
    long_rail = lambda s, d, side=side: (s, side * (Y + d))
    cushions.append(cushion(long_rail, -X + CORNER_GAP, -SIDE_GAP, CORNER_LEAN, SIDE_LEAN))
    cushions.append(cushion(long_rail, SIDE_GAP, X - CORNER_GAP, SIDE_LEAN, CORNER_LEAN))
    short_rail = lambda s, d, side=side: (side * (X + d), s)
    cushions.append(cushion(short_rail, -Y + CORNER_GAP, Y - CORNER_GAP, CORNER_LEAN, CORNER_LEAN))
for c in cushions:
    unwrap(c)
export("SM_Cushions", cushions)

# Wooden rail with rounded outer corners, interrupted at every pocket.
corner = OUTER - (corner_arc(1, 1)[0] - X)
outline = []
for i, (a, b) in enumerate(((1, 1), (-1, 1), (-1, -1), (1, -1))):
    for k in range(13):
        t = math.radians(90 * i + 90 * k / 12)
        outline.append((a * (X + OUTER - corner) + corner * math.cos(t), b * (Y + OUTER - corner) + corner * math.sin(t)))


def frame(name, z1):
    part = prism(name, outline, -0.11, z1)
    cut(part, box(X + DEPTH, Y + DEPTH, -0.2, 0.1))
    return part


rails = frame("rails", 0.043 * K)
for pocket in POCKETS:
    cut(rails, prism("seat", casting_outline(pocket), -0.3, 0.3))
bevel(rails, 0.006)
legs = [prism("leg", [(a * (X - 0.14) + i * 0.08, b * (Y - 0.08) + j * 0.08) for i, j in ((-1, -1), (1, -1), (1, 1), (-1, 1))],
              -0.82, -0.08) for a in ((-1, 0, 1) if X > 1.5 else (-1, 1)) for b in (-1, 1)]
for part in [rails] + legs:
    unwrap(part, wood=True)
export("SM_Rails", [rails] + legs)

# Castings: horseshoes that carry the line of the facings round the back of each pocket.
castings = []
for pocket in POCKETS:
    casting = prism("casting", casting_outline(pocket, LIP), -0.035, 0.052 * K)
    bevel(casting, 0.012)
    unwrap(casting)
    castings.append(casting)
export("SM_Castings", castings)

# Leather: a lip inside each casting and a cup under the cloth.
pockets = []
for pocket in POCKETS:
    cx, cy, w, heading, _ = pocket
    lip = prism("lip", local(cx, cy, heading, arc(w + LIP) + arc(w)[::-1]), -0.001, 0.047 * K)
    cup = prism("cup", opening(pocket, 0.008), -0.13, -0.001)
    cut(cup, prism("hollow", opening(pocket), -0.12, 0.1))
    pockets += [lip, cup]
export("SM_Pockets", pockets)

# Table markings, a hair above the cloth.
def stripe(points, width=0.004):
    parts = []
    for (ax, ay), (bx, by) in zip(points, points[1:]):
        length = math.hypot(bx - ax, by - ay)
        nx, ny = -(by - ay) / length * width / 2, (bx - ax) / length * width / 2
        parts.append(prism("line", [(ax + nx, ay + ny), (bx + nx, by + ny), (bx - nx, by - ny), (ax - nx, ay - ny)], 0.0001, 0.0004))
    return parts


def dot(x, y):
    return prism("spot", [(x + 0.006 * math.cos(i * math.pi / 8), y + 0.006 * math.sin(i * math.pi / 8)) for i in range(16)], 0.0001, 0.0005)


if NAME == "Snooker":
    baulk, d = -X + 0.737, 0.292
    lines = stripe([(baulk, -Y), (baulk, Y)])
    lines += stripe([(baulk - d * math.sin(i * math.pi / 32), d * math.cos(i * math.pi / 32)) for i in range(33)])
    lines += [dot(x, y) for x, y in ((baulk, d), (baulk, -d), (baulk, 0), (0, 0), (X / 2, 0), (X - 0.324, 0))]
    export("SM_Lines", lines)
if NAME == "Pyramid":
    export("SM_Lines", stripe([(-X / 2, -Y), (-X / 2, Y)]) + [dot(X / 2, 0), dot(0, 0)])
