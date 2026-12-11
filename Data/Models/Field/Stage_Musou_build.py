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
#   Wall_Invisible  外周の見えない壁(当たり判定だけに使う。描画しない。マテリアルも透明にしてある)
#   Deco_Edge       外周の草原にぽつぽつ置いた小さな岩(見た目だけ。見えない壁の外側なので当たり判定は不要)
#   Deco_Landmark   ボスの広場の奥の大樹(見た目だけ。スタートから見える目的地の目印)
#   Climb_Cliff     のぼれる崖(盆地の岩山の西側の面。のぼる動きは後で入れる)
#   Obstacle        障害物(岩・岩の柱)
# 自然のマップなので、人工物(建物・テント・旗・柵など)は置かない
#   Outer           壁の外側の地形(草原 → 丘 → 遠くの山。見た目だけ。歩いては行けない)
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
    # 6. 盆地(中に岩山がある。岩山はジャンプでは届かず、西側の崖をのぼって上がる)
    dict(name="Basin",    shape="rect",   p=(-160, 160, 1180, 1460), z=0, mat="M_Grass", wall=True),
    # 7. ボスの広場へ向かう坂
    dict(name="Road3",    shape="ramp",   p=(-45, 45, 1440, 1650),  z=(0, 40), mat="M_Road", wall=True),
    # 8. ボスの広場
    dict(name="Arena",    shape="circle", p=(0, 1850, 210),         z=40, mat="M_Arena", wall=True),
]

# 盆地の岩山(高さ60。ジャンプの最高点50より高いので、西側の崖をのぼって上がる)
MESA_HEIGHT = 60.0
MESA_WEST_X = 44.0                # 岩山の西の面(のぼれる崖)のX
MESA_CLIMB_Y = (1320.0, 1420.0)   # のぼれる崖の範囲(Y)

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
    "M_Arena":    (0.68, 0.64, 0.56),
    "M_Cliff":    (0.48, 0.46, 0.43),
    "M_Climb":    (0.36, 0.50, 0.26),
    "M_Outer":    (0.36, 0.56, 0.26),
    "M_Leaf":     (0.24, 0.46, 0.22),
    "M_Trunk":    (0.40, 0.28, 0.18),
    "M_Invisible":(1.00, 0.00, 1.00),
    "M_Rock":     (0.52, 0.50, 0.46),
    "M_Hill":     (0.40, 0.60, 0.30),
    "M_Mountain": (0.46, 0.48, 0.50),
    "M_Snow":     (0.92, 0.94, 0.97),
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
# 見えない壁のマテリアルは透明にする(ゲーム側で描画を止め忘れても見えないように)
_mi = MATERIALS["M_Invisible"]
_mi.diffuse_color = (1.0, 0.0, 1.0, 0.0)
if _mi.node_tree:
    _b = _mi.node_tree.nodes.get("Principled BSDF")
    if _b:
        _b.inputs["Alpha"].default_value = 0.0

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

# --- 外周の草原にぽつぽつ置く岩(見た目だけ) ---
EDGE_ROCK_RATE = 0.04   # 外周の壁1区切りごとに岩を置く確率(0にすると岩なし)
def rock(objname, cx, cy, floor, rad, h, matname="M_Rock", seg=7, taper=0.6):
    """ごつごつした岩を1つ足す。taper: 上の細さ(小さいほど尖る)"""
    t = target(objname)
    bm = t["bm"]
    mi = mat_index(t, matname)
    rot = random.uniform(0, 2 * math.pi)
    bot, top = [], []
    for k in range(seg):
        a = rot + 2 * math.pi * k / seg
        rr = rad * random.uniform(0.7, 1.15)
        x, y = cx + rr * math.cos(a), cy + rr * math.sin(a)
        bot.append(bm.verts.new((x, y, floor - 4)))
        tt = taper * random.uniform(0.85, 1.15)
        top.append(bm.verts.new((cx + (x - cx) * tt, cy + (y - cy) * tt, floor + h * random.uniform(0.8, 1.0))))
    cap = bm.verts.new((cx + random.uniform(-0.2, 0.2) * rad, cy + random.uniform(-0.2, 0.2) * rad, floor + h * 1.12))
    fs = [bm.faces.new(list(reversed(bot)))]
    for k in range(seg):
        j = (k + 1) % seg
        fs.append(bm.faces.new((bot[k], bot[j], top[j], top[k])))
        fs.append(bm.faces.new((top[k], top[j], cap)))
    for f in fs:
        f.material_index = mi

def edge_rock(cx, cy, floor):
    rock("Deco_Edge", cx, cy, floor, random.uniform(3, 7), random.uniform(3, 8))

# --- 壁(区画の外周に沿って並べる。ほかの区画の中にかかる部分は開けて、道や広場をつなぐ) ---
for r in REGIONS:
    if not r.get("wall", False):
        continue
    pts, _ = region_poly(r)
    wall_h = r.get("wall_h", WALL_HEIGHT)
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
            # 外周は見えない壁(遠くまで見えるように)
            add_prism("Wall_Invisible", quad, top, floor - GROUND_DEPTH, "M_Invisible")
            # 岩は列にせず、たまにぽつんと置くだけ(壁っぽく見えないように)
            if random.random() < EDGE_ROCK_RATE:
                off = random.uniform(10, 60)
                edge_rock(mx + nx * off, my + ny * off, -2.0)

# --- 障害物(キャンプの大岩、ボスの広場を囲む岩の柱) ---
for (cx, cy) in [(-60, -55), (60, -55), (-65, 50)]:
    rock("Obstacle", cx, cy, 0, random.uniform(13, 17), random.uniform(16, 24), "M_Rock", seg=8, taper=0.55)

def circle_poly(cx, cy, r, seg):
    return [(cx + r * math.cos(2 * math.pi * k / seg), cy + r * math.sin(2 * math.pi * k / seg)) for k in range(seg)]

for k in range(8):
    a = 2 * math.pi * k / 8 + math.pi / 8
    px, py = 0 + 150 * math.cos(a), 1850 + 150 * math.sin(a)
    rock("Obstacle", px, py, 40, random.uniform(9, 13), random.uniform(30, 55), "M_Rock", seg=7, taper=0.45)

# --- 壁の外側の地面と木(見た目だけ) ---
from mathutils import noise as _noise, Vector as _V

def play_dist(x, y):
    """遊べる区画までの距離(区画の中なら0)"""
    best = 1e9
    for r in REGIONS:
        if r["shape"] == "circle":
            cx, cy, rad = r["p"]
            d = max(0.0, math.hypot(x - cx, y - cy) - rad)
        else:
            x0, x1, y0, y1 = r["p"]
            dx = max(x0 - x, 0.0, x - x1); dy = max(y0 - y, 0.0, y - y1)
            d = math.hypot(dx, dy)
        best = min(best, d)
    return best

def smooth(a, b, x):
    t = min(1.0, max(0.0, (x - a) / (b - a)))
    return t * t * (3 - 2 * t)

OUT_X = (-1150.0, 1150.0); OUT_Y = (-1000.0, 3050.0); OUT_STEP = 25.0
MEADOW = 70.0      # 壁のすぐ外は平らな草原(遠くまで見通せるように)
def outer_height(x, y):
    d = play_dist(x, y)
    if d < MEADOW:
        return -2.0
    hill = smooth(MEADOW, 420.0, d) * (35.0 + 25.0 * _noise.noise(_V((x * 0.004, y * 0.004, 1.0))))
    mount = smooth(380.0, 820.0, d) * (230.0 + 150.0 * _noise.ridged_multi_fractal(_V((x * 0.0022, y * 0.0022, 3.0)), 1.0, 2.0, 4, 1.0, 2.0))
    return -2.0 + max(0.0, hill) + max(0.0, mount)

nx_ = int((OUT_X[1] - OUT_X[0]) / OUT_STEP) + 1
ny_ = int((OUT_Y[1] - OUT_Y[0]) / OUT_STEP) + 1
t_out = target("Outer")
bm_out = t_out["bm"]
grid = []
for j in range(ny_):
    row = []
    for i in range(nx_):
        x = OUT_X[0] + i * OUT_STEP; y = OUT_Y[0] + j * OUT_STEP
        row.append(bm_out.verts.new((x, y, outer_height(x, y))))
    grid.append(row)
for j in range(ny_ - 1):
    for i in range(nx_ - 1):
        q = (grid[j][i], grid[j][i + 1], grid[j + 1][i + 1], grid[j + 1][i])
        zc = sum(v.co.z for v in q) / 4
        if zc > 300:
            m = "M_Snow"
        elif zc > 120:
            m = "M_Mountain"
        elif zc > 8:
            m = "M_Hill"
        else:
            m = "M_Outer"
        f = bm_out.faces.new(q)
        f.material_index = mat_index(t_out, m)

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
    if tree_count >= 420:
        break
    x, y = random.uniform(-800, 800), random.uniform(-650, 2650)
    d = play_dist(x, y)
    # 壁のすぐ外(草原)には木を置かず、丘のあたりに林として置く
    if d < MEADOW + 20 or d > 520:
        continue
    gz = outer_height(x, y)
    sc = random.uniform(0.8, 1.6)
    add_prism("Deco_Trees", circle_poly(x, y, 3 * sc, 6), gz + 14 * sc, gz - 2.0, "M_Trunk")
    # 葉は円すい
    t = target("Deco_Trees")
    bm = t["bm"]
    mi = mat_index(t, "M_Leaf")
    ring = [bm.verts.new((px, py, gz + 10 * sc)) for (px, py) in circle_poly(x, y, 13 * sc, 7)]
    tip = bm.verts.new((x, y, gz + 10 * sc + 34 * sc))
    fs = [bm.faces.new(list(reversed(ring)))]
    for i in range(7):
        fs.append(bm.faces.new((ring[i], ring[(i + 1) % 7], tip)))
    for f in fs:
        f.material_index = mi
    tree_count += 1

# --- 盆地の岩山(上は地面。西の面はのぼれる崖) ---
_mesa = [(MESA_WEST_X, MESA_CLIMB_Y[0]), (70, 1296), (112, 1290), (142, 1318), (150, 1362),
         (140, 1410), (116, 1440), (78, 1444), (MESA_WEST_X, MESA_CLIMB_Y[1])]
add_prism("Ground", _mesa, MESA_HEIGHT, -GROUND_DEPTH, "M_Stone")
add_prism("Climb_Cliff", [(MESA_WEST_X - 3, MESA_CLIMB_Y[0] + 4), (MESA_WEST_X, MESA_CLIMB_Y[0] + 4),
                          (MESA_WEST_X, MESA_CLIMB_Y[1] - 4), (MESA_WEST_X - 3, MESA_CLIMB_Y[1] - 4)],
          MESA_HEIGHT - 2, 0, "M_Climb")
# 岩山のまわりに小さな岩(ふもとを自然に見せる)
for (cx, cy) in [(150, 1300), (158, 1380), (128, 1452), (60, 1452), (62, 1288)]:
    rock("Obstacle", cx, cy, 0, random.uniform(8, 12), random.uniform(10, 20), "M_Rock")

# --- ボスの広場の奥の大樹(スタートからも見える目的地の目印) ---
TREE = (0.0, 2230.0)
add_prism("Deco_Landmark", circle_poly(TREE[0], TREE[1], 90, 11), 30, -10, "M_Hill")           # 根元の小山
add_prism("Deco_Landmark", circle_poly(TREE[0], TREE[1], 30, 10), 260, 20, "M_Trunk")          # 幹
for (dx, dy, dz, r, h) in [(0, 0, 200, 150, 170), (-90, 30, 160, 95, 110), (95, -20, 170, 100, 110),
                           (20, 70, 250, 100, 130), (-30, -60, 230, 90, 110)]:
    # 葉のかたまり(上下の円すいを合わせたひし形)
    t = target("Deco_Landmark"); bm = t["bm"]; mi = mat_index(t, "M_Leaf")
    cx, cy = TREE[0] + dx, TREE[1] + dy
    ring = [bm.verts.new((px, py, dz + h * 0.35)) for (px, py) in circle_poly(cx, cy, r, 10)]
    tip = bm.verts.new((cx, cy, dz + h)); bot = bm.verts.new((cx, cy, dz))
    fs = [bm.faces.new((ring[i], ring[(i + 1) % 10], tip)) for i in range(10)]
    fs += [bm.faces.new((ring[(i + 1) % 10], ring[i], bot)) for i in range(10)]
    for f in fs:
        f.material_index = mi

# --- 広場1のジャンプで乗れる岩の足場(地面として扱う。高さ18 → 34 の2段) ---
for (cx, cy, rad, h) in [(-95, 600, 20, 18), (-120, 640, 16, 34), (100, 500, 22, 18)]:
    add_prism("Ground", circle_poly(cx, cy, rad, 9), h, -GROUND_DEPTH, "M_Stone")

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
