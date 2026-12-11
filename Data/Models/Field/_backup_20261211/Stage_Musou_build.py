# -*- coding: utf-8 -*-
# 無双ゲーム風のマップ(一本道+広場、最後にボスの広場)を組み立てて、.blend と .fbx に書き出すスクリプト
#
# 使い方(コマンドライン):
#   blender -b --factory-startup --python Stage_Musou_build.py
#
# 単位: Blender の 1 = ゲームの 1(キャラの身長が約24、ジャンプの最高点が約50、走りジャンプで約40進む)
# 座標: X=左右、Y=奥へ進む方向、Z=上
#
# オブジェクトの名前(ゲーム側で使い分ける):
#   Ground          歩ける地面(広場・道・段差・坂・穴の底)
#   Wall            外周の壁と、砦の壁(ジャンプでは越えられない高さ)
#   Climb_FortWall  のぼれる壁(砦の西側の壁の一部。のぼる動きは後で入れる)
#   Obstacle        障害物(テント・柱など)
#   Outer           壁の外側の地面(見た目だけ。歩いては行けない)
#   Deco_Trees      壁の外側の木(見た目だけ)
#   Spawn_*         出現位置の目印(空のオブジェクト。ゲームで位置を読み取る)

import bpy, bmesh, math, random, os

random.seed(7)
HERE = os.path.dirname(os.path.abspath(__file__))
BLEND_PATH = os.path.join(HERE, "Stage_Musou.blend")
FBX_PATH = os.path.join(HERE, "Stage_Musou.fbx")
PREVIEW_PATH = os.environ.get("STAGE_PREVIEW", "")

# ---------------------------------------------------------------
# 調整用の数値
# ---------------------------------------------------------------
WALL_HEIGHT = 90.0        # 外周の壁の高さ(床から。ジャンプの最高点50より高くして越えられないようにする)
FORT_WALL_HEIGHT = 70.0   # 砦の壁の高さ
WALL_THICK = 8.0          # 壁の厚さ
WALL_PIECE = 5.0          # 壁を作るときの1区切りの長さ(細かいほど、道との継ぎ目がきれいに開く)
GROUND_DEPTH = 40.0       # 地面のブロックの厚さ(床から下へ)

# 地形の区画。shape: rect=(x0, x1, y0, y1)、circle=(cx, cy, r)
# z: 床の高さ。ramp の場合は (手前の高さ, 奥の高さ) で、Y方向に坂になる
# wall: 外周に壁を作るか、wall_h: 壁の高さ、mat: 床の色
REGIONS = [
    # 1. スタート地点のキャンプ
    dict(name="Camp",     shape="rect",   p=(-110, 110, -110, 110), z=0,  mat="M_Road",  wall=True),
    # 2. 最初の道
    dict(name="Road1",    shape="rect",   p=(-40, 40, 90, 420),     z=0,  mat="M_Road",  wall=True),
    # 3. 広場1(敵がたくさん出る場所)
    dict(name="Plaza1",   shape="circle", p=(0, 560, 170),          z=0,  mat="M_Grass", wall=True),
    # 4. 2本目の道(ジャンプで段差をのぼる区間)
    dict(name="Road2",    shape="rect",   p=(-40, 40, 715, 840),    z=0,  mat="M_Road",  wall=True),
    dict(name="Step1",    shape="rect",   p=(-40, 40, 830, 880),    z=20, mat="M_Stone", wall=True),
    dict(name="Step2",    shape="rect",   p=(-40, 40, 875, 930),    z=40, mat="M_Stone", wall=True),
    dict(name="Plateau",  shape="rect",   p=(-40, 40, 925, 1000),   z=40, mat="M_Road",  wall=True),
    # 5. 穴(飛び越える。落ちても床が浅いので、ジャンプで両側に戻れる)
    dict(name="Pit",      shape="rect",   p=(-40, 40, 995, 1035),   z=10, mat="M_Dirt",  wall=True),
    dict(name="Landing",  shape="rect",   p=(-40, 40, 1025, 1100),  z=40, mat="M_Road",  wall=True),
    dict(name="RampDown", shape="ramp",   p=(-40, 40, 1095, 1190),  z=(40, 0), mat="M_Road", wall=True),
    # 6. 砦(中に、ジャンプで乗れる高台がある。西側の壁の一部はのぼれる壁)
    dict(name="Fort",     shape="rect",   p=(-160, 160, 1180, 1460), z=0, mat="M_Grass", wall=True, wall_h=FORT_WALL_HEIGHT, wall_mat="M_FortWall"),
    dict(name="FortDeck", shape="rect",   p=(60, 140, 1300, 1440),  z=30, mat="M_Wood",  wall=False),
    # 7. ボスの広場へ向かう坂
    dict(name="Road3",    shape="ramp",   p=(-45, 45, 1440, 1650),  z=(0, 40), mat="M_Road", wall=True),
    # 8. ボスの広場
    dict(name="Arena",    shape="circle", p=(0, 1850, 210),         z=40, mat="M_Arena", wall=True),
]

# のぼれる壁にする区間(砦の西側の壁: x=-160、y=1250〜1400)
CLIMB_X = -160.0
CLIMB_Y = (1250.0, 1400.0)

# 出現位置の目印(x, y, z)
SPAWNS = {
    "Spawn_Player":  (0, -40, 0),
    "Spawn_Enemy_1": (0, 250, 0),
    "Spawn_Enemy_2": (0, 560, 0),
    "Spawn_Enemy_3": (0, 1320, 0),
    "Spawn_Boss":    (0, 1900, 40),
}

# 色(R, G, B)
COLORS = {
    "M_Grass":    (0.42, 0.66, 0.30),
    "M_Road":     (0.62, 0.50, 0.34),
    "M_Dirt":     (0.40, 0.31, 0.22),
    "M_Stone":    (0.60, 0.60, 0.58),
    "M_Wood":     (0.55, 0.38, 0.22),
    "M_Arena":    (0.68, 0.64, 0.56),
    "M_Cliff":    (0.48, 0.46, 0.43),
    "M_FortWall": (0.58, 0.52, 0.44),
    "M_Climb":    (0.36, 0.50, 0.26),
    "M_Tent":     (0.88, 0.84, 0.72),
    "M_Outer":    (0.36, 0.56, 0.26),
    "M_Leaf":     (0.24, 0.46, 0.22),
    "M_Trunk":    (0.40, 0.28, 0.18),
}

# ---------------------------------------------------------------
# ここから下は組み立ての処理
# ---------------------------------------------------------------
bpy.ops.wm.read_factory_settings(use_empty=True)

def make_material(name, rgb):
    m = bpy.data.materials.new(name)
    m.diffuse_color = (rgb[0], rgb[1], rgb[2], 1.0)
    try:
        m.use_nodes = True
    except Exception:
        pass
    if m.node_tree:
        bsdf = m.node_tree.nodes.get("Principled BSDF")
        if bsdf:
            bsdf.inputs["Base Color"].default_value = (rgb[0], rgb[1], rgb[2], 1.0)
            bsdf.inputs["Roughness"].default_value = 1.0
    return m

MATERIALS = {name: make_material(name, rgb) for name, rgb in COLORS.items()}

# オブジェクトごとに bmesh と使うマテリアルの一覧を持つ
BUILD = {}

def target(objname):
    if objname not in BUILD:
        BUILD[objname] = {"bm": bmesh.new(), "mats": []}
    return BUILD[objname]

def mat_index(t, matname):
    if matname not in t["mats"]:
        t["mats"].append(matname)
    return t["mats"].index(matname)

def add_prism(objname, poly, ztop, zbot, matname):
    """2Dの多角形(反時計回り)を、下 zbot から上 ztop まで伸ばした立体を足す。ztop は数値か、頂点ごとのリスト"""
    t = target(objname)
    bm = t["bm"]
    mi = mat_index(t, matname)
    n = len(poly)
    if not isinstance(ztop, (list, tuple)):
        ztop = [ztop] * n
    bot = [bm.verts.new((x, y, zbot)) for (x, y) in poly]
    top = [bm.verts.new((x, y, ztop[i])) for i, (x, y) in enumerate(poly)]
    faces = [bm.faces.new(top), bm.faces.new(list(reversed(bot)))]
    for i in range(n):
        j = (i + 1) % n
        faces.append(bm.faces.new((bot[i], bot[j], top[j], top[i])))
    for f in faces:
        f.material_index = mi

def region_poly(r):
    """区画の外周(反時計回り)と、各頂点の床の高さ"""
    if r["shape"] == "circle":
        cx, cy, rad = r["p"]
        seg = max(48, int(2 * math.pi * rad / WALL_PIECE))
        pts = [(cx + rad * math.cos(2 * math.pi * k / seg), cy + rad * math.sin(2 * math.pi * k / seg)) for k in range(seg)]
        return pts, [r["z"]] * seg
    x0, x1, y0, y1 = r["p"]
    pts = [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]
    if r["shape"] == "ramp":
        z0, z1 = r["z"]
        return pts, [z0, z0, z1, z1]
    return pts, [r["z"]] * 4

def floor_at(r, x, y):
    if r["shape"] == "ramp":
        z0, z1 = r["z"]
        y0, y1 = r["p"][2], r["p"][3]
        t = min(1.0, max(0.0, (y - y0) / (y1 - y0)))
        return z0 + (z1 - z0) * t
    return r["z"]

def inside(r, x, y, margin):
    if r["shape"] == "circle":
        cx, cy, rad = r["p"]
        return math.hypot(x - cx, y - cy) < rad - margin
    x0, x1, y0, y1 = r["p"]
    return x0 + margin < x < x1 - margin and y0 + margin < y < y1 - margin

def inside_any_other(r, x, y, margin=2.0):
    for o in REGIONS:
        if o is r:
            continue
        if inside(o, x, y, margin):
            return True
    return False

# --- 地面(各区画を、床の高さまでのブロックにする) ---
for r in REGIONS:
    pts, ztops = region_poly(r)
    add_prism("Ground", pts, ztops, min(ztops) - GROUND_DEPTH, r["mat"])

# --- 壁(区画の外周に沿って並べる。ほかの区画の中にかかる部分は開けて、道や広場をつなぐ) ---
for r in REGIONS:
    if not r.get("wall", False):
        continue
    pts, _ = region_poly(r)
    wall_h = r.get("wall_h", WALL_HEIGHT)
    wall_mat = r.get("wall_mat", "M_Cliff")
    n = len(pts)
    for i in range(n):
        ax, ay = pts[i]
        bx, by = pts[(i + 1) % n]
        length = math.hypot(bx - ax, by - ay)
        if length < 1e-6:
            continue
        # 反時計回りの多角形では、辺の右側が外側
        nx, ny = (by - ay) / length, -(bx - ax) / length
        pieces = max(1, int(math.ceil(length / WALL_PIECE)))
        for k in range(pieces):
            t0, t1 = k / pieces, (k + 1) / pieces
            p0 = (ax + (bx - ax) * t0, ay + (by - ay) * t0)
            p1 = (ax + (bx - ax) * t1, ay + (by - ay) * t1)
            mx, my = (p0[0] + p1[0]) / 2, (p0[1] + p1[1]) / 2
            if inside_any_other(r, mx, my):
                continue
            floor = min(floor_at(r, *p0), floor_at(r, *p1))
            top = max(floor_at(r, *p0), floor_at(r, *p1)) + wall_h
            quad = [p0, p1, (p1[0] + nx * WALL_THICK, p1[1] + ny * WALL_THICK), (p0[0] + nx * WALL_THICK, p0[1] + ny * WALL_THICK)]
            is_climb = (r["name"] == "Fort" and abs(mx - CLIMB_X) < 1.0 and CLIMB_Y[0] <= my <= CLIMB_Y[1])
            if is_climb:
                add_prism("Climb_FortWall", quad, top, floor - GROUND_DEPTH, "M_Climb")
            else:
                add_prism("Wall", quad, top, floor - GROUND_DEPTH, wall_mat)

# --- 砦の四隅の見張り台(壁の一部として扱う) ---
fx0, fx1, fy0, fy1 = (-160, 160, 1180, 1460)
for (cx, cy) in [(fx0, fy0), (fx1, fy0), (fx0, fy1), (fx1, fy1)]:
    s = 16
    add_prism("Wall", [(cx - s, cy - s), (cx + s, cy - s), (cx + s, cy + s), (cx - s, cy + s)], 110, -GROUND_DEPTH, "M_FortWall")

# --- 障害物(キャンプのテント、ボスの広場の柱) ---
def add_pyramid(objname, cx, cy, size, height, z, matname):
    t = target(objname)
    bm = t["bm"]
    mi = mat_index(t, matname)
    s = size / 2
    b = [bm.verts.new((cx - s, cy - s, z)), bm.verts.new((cx + s, cy - s, z)),
         bm.verts.new((cx + s, cy + s, z)), bm.verts.new((cx - s, cy + s, z))]
    tip = bm.verts.new((cx, cy, z + height))
    faces = [bm.faces.new(list(reversed(b)))]
    for i in range(4):
        faces.append(bm.faces.new((b[i], b[(i + 1) % 4], tip)))
    for f in faces:
        f.material_index = mi

for (cx, cy) in [(-60, -55), (60, -55), (-65, 50)]:
    add_pyramid("Obstacle", cx, cy, 30, 26, 0, "M_Tent")

def circle_poly(cx, cy, r, seg):
    return [(cx + r * math.cos(2 * math.pi * k / seg), cy + r * math.sin(2 * math.pi * k / seg)) for k in range(seg)]

for k in range(8):
    a = 2 * math.pi * k / 8 + math.pi / 8
    px, py = 0 + 150 * math.cos(a), 1850 + 150 * math.sin(a)
    add_prism("Obstacle", circle_poly(px, py, 9, 8), 40 + random.uniform(25, 45), 40 - GROUND_DEPTH, "M_Stone")

# --- 壁の外側の地面と木(見た目だけ) ---
add_prism("Outer", [(-900, -700), (900, -700), (900, 2700), (-900, 2700)], -2.0, -2.0 - GROUND_DEPTH, "M_Outer")

def near_play_area(x, y, margin):
    for r in REGIONS:
        if r["shape"] == "circle":
            cx, cy, rad = r["p"]
            if math.hypot(x - cx, y - cy) < rad + margin:
                return True
        else:
            x0, x1, y0, y1 = r["p"]
            if x0 - margin < x < x1 + margin and y0 - margin < y < y1 + margin:
                return True
    return False

tree_count = 0
for _ in range(4000):
    if tree_count >= 260:
        break
    x, y = random.uniform(-650, 650), random.uniform(-450, 2450)
    if near_play_area(x, y, 30) or not near_play_area(x, y, 320):
        continue
    sc = random.uniform(0.8, 1.6)
    add_prism("Deco_Trees", circle_poly(x, y, 3 * sc, 6), 14 * sc, -2.0, "M_Trunk")
    # 葉は円すい
    t = target("Deco_Trees")
    bm = t["bm"]
    mi = mat_index(t, "M_Leaf")
    ring = [bm.verts.new((px, py, 10 * sc)) for (px, py) in circle_poly(x, y, 13 * sc, 7)]
    tip = bm.verts.new((x, y, 10 * sc + 34 * sc))
    fs = [bm.faces.new(list(reversed(ring)))]
    for i in range(7):
        fs.append(bm.faces.new((ring[i], ring[(i + 1) % 7], tip)))
    for f in fs:
        f.material_index = mi
    tree_count += 1

# --- bmesh からオブジェクトを作る(法線は外向きにそろえる) ---
scene = bpy.context.scene
for objname, t in BUILD.items():
    bm = t["bm"]
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=0.001)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new(objname)
    bm.to_mesh(me)
    bm.free()
    for mname in t["mats"]:
        me.materials.append(MATERIALS[mname])
    ob = bpy.data.objects.new(objname, me)
    scene.collection.objects.link(ob)

# --- 出現位置の目印(空のオブジェクト) ---
for name, (x, y, z) in SPAWNS.items():
    e = bpy.data.objects.new(name, None)
    e.empty_display_type = 'ARROWS'
    e.empty_display_size = 10
    e.location = (x, y, z)
    scene.collection.objects.link(e)

# --- 保存と書き出し(キャラの fbx と同じ設定) ---
bpy.ops.wm.save_as_mainfile(filepath=BLEND_PATH)
bpy.ops.export_scene.fbx(
    filepath=FBX_PATH,
    use_selection=False,
    object_types={'MESH', 'EMPTY'},
    use_mesh_modifiers=True,
    axis_forward='Z',
    axis_up='Y',
    apply_scale_options='FBX_SCALE_UNITS',
    bake_anim=False,
    add_leaf_bones=False,
    path_mode='AUTO',
)

# --- 確認用の画像(全体を斜め上から) ---
if PREVIEW_PATH:
    cam_data = bpy.data.cameras.new("PreviewCam")
    cam_data.lens = 24
    cam_data.clip_end = 10000
    cam = bpy.data.objects.new("PreviewCam", cam_data)
    scene.collection.objects.link(cam)
    cam.location = (950, -650, 1350)
    target_pt = (0, 950, 0)
    import mathutils
    d = mathutils.Vector(target_pt) - cam.location
    cam.rotation_euler = d.to_track_quat('-Z', 'Y').to_euler()
    scene.camera = cam
    scene.render.engine = 'BLENDER_WORKBENCH'
    scene.display.shading.light = 'STUDIO'
    scene.display.shading.color_type = 'MATERIAL'
    scene.render.resolution_x = 1280
    scene.render.resolution_y = 720
    scene.render.filepath = PREVIEW_PATH
    bpy.ops.render.render(write_still=True)

print("STAGE_DONE objects=%d trees=%d" % (len(BUILD), tree_count))
