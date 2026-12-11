# -*- coding: utf-8 -*-
# オープンワールド風の自然のマップ(ゆるい坂だけの谷を北へ進み、最後は木に囲まれた円形のボスの広場)を
# 組み立てて、.blend と .fbx に書き出すスクリプト
#
# 使い方(コマンドライン):
#   blender -b --factory-startup --python Stage_OpenField_build.py
#   (環境変数 STAGE_PREVIEW に画像のパスの先頭部分を入れると、確認用の画像も書き出す)
#
# 単位: Blender の 1 = ゲームの 1(キャラの身長が約24)
# 座標: X=左右、Y=奥へ進む方向(北)、Z=上
#
# 進む方向がわかるようにしている工夫(どれも自然のもの):
#   ・S字の谷と峠で先を隠し、峠に立つと盆地のボスの広場と奥の丘の大樹が見える
#   ・谷の外の丘は、歩ける範囲の縁から OUTER_KEEP までだけ作る(その先は稜線の向こうで見えないので作らない)
#   ・広場の手前の湧き水から流れてくる小川(上流へさかのぼると広場)
#   ・踏みならされた獣道(草の色が薄い帯)と、道沿いに点々と咲く花
#   ・谷の両側の丘が、進む方向へ視線を集める
#
# オブジェクトの名前(ゲーム側で使い分ける):
#   Ground          歩ける地面(谷の中とボスの広場。段差はなく坂だけ。広場はほぼ平ら)
#   Wall_Invisible  谷とボスの広場の縁の見えない壁(当たり判定だけに使う。描画しない。マテリアルも透明)
#                   広場は谷とつながる入口だけ開いている(ボス戦中に閉じるなら、ゲーム側で入口に壁を足す)
#   Outer           壁の外側の丘・遠くの山(見た目だけ。歩いては行けない)
#   Water           小川・湖・湧き水の水面(見た目だけ。浅いので当たり判定は地面だけでよい)
#   Deco_Landmark   ボスの広場の奥の丘の大樹(見た目だけ。壁の外なので当たり判定は不要)
#   Deco_Trees      木の葉と、壁の外側の木(見た目だけ)
#   Deco_Flowers    道沿いの花・花畑(見た目だけ)
#   Deco_Grass      草むら・アシ(見た目だけ。裏表の両面あり)
#   Deco_Rocks      斜面の大きな岩・川の小石(見た目だけ)
#
# 色について: どのメッシュにも頂点カラー("Col")を入れてある(草の濃淡・獣道・水辺・岩肌・雪のグラデーション、
#   木の葉の上下の陰影)。ゲームで MV1SetUseVertDifColor(モデル, TRUE) を呼ぶと頂点カラーで表示される。
#   呼ばない場合は、今まで通り面ごとのマテリアルの色で表示される
#   Obstacle        障害物(谷の中の岩・木の幹。ボスの広場の中には置かない)
#   Spawn_*         出現位置の目印(空のオブジェクト。ゲームで位置を読み取る)
#                   Spawn_Arena_Entrance=広場の入口、Spawn_Boss=ボスの位置(広場の中心の少し奥)
# 自然のマップなので、人工物(建物・柵・橋・看板など)は置かない

import bpy, bmesh, math, random, os
from mathutils import Vector, Matrix, noise

random.seed(11)
HERE = os.path.dirname(os.path.abspath(__file__))
BLEND_PATH = os.path.join(HERE, "Stage_OpenField.blend")
FBX_PATH = os.path.join(HERE, "Stage_OpenField.fbx")
PREVIEW_PATH = os.environ.get("STAGE_PREVIEW", "")

# ---------------------------------------------------------------
# 調整用の数値
# ---------------------------------------------------------------
Y_START = -140.0          # 歩ける範囲の南の端
ARENA_Y = 2330.0          # ボスの広場の中心(Y)。Xは谷の真ん中の線に合わせる
ARENA_R = 240.0           # ボスの広場の半径
ARENA_FLOOR = 100.0       # ボスの広場の床の高さ(峠より低い盆地。ほぼ平ら)
Y_END = ARENA_Y           # 谷はボスの広場の中心で終わる(その先は広場の円)
CELL = 14.0               # 地面の細かさ(1マスの大きさ)
INNER_X = 1250.0          # 地面を作る範囲(左右。S字に曲げた谷+外の丘が入る広さ)
INNER_Y = (-700.0, 3150.0)  # 地面を作る範囲(南北。この中でも OUTER_KEEP より遠い所は作らない)
FAR_CELL = 70.0           # (使っていない。遠くの地形は作らない)
FAR_X = 3000.0
FAR_Y = (-1600.0, 4600.0)
WALL_HEIGHT = 90.0        # 見えない壁の高さ(地面から)
WALL_THICK = 8.0
TRAIL_HALF = 10.0         # 獣道の半分の幅
STREAM_HALF = 13.0        # 小川の半分の幅
STREAM_DEPTH = 4.0        # 小川の深さ
LAKE_R = 115.0            # 湖の半径
LAKE_DEPTH = 9.0

# 色(R, G, B)。アニメ調のオープンワールドを意識して、明るく彩度高めにしている
COLORS = {
    "M_Grass":     (0.36, 0.68, 0.26),
    "M_GrassLight":(0.56, 0.80, 0.32),
    "M_Trail":     (0.72, 0.70, 0.44),
    "M_Riverbed":  (0.50, 0.48, 0.40),
    "M_Sand":      (0.80, 0.74, 0.55),
    "M_Cliff":     (0.55, 0.53, 0.50),
    "M_Hill":      (0.30, 0.58, 0.24),
    "M_Mountain":  (0.47, 0.50, 0.55),
    "M_Snow":      (0.94, 0.96, 0.99),
    "M_Water":     (0.30, 0.62, 0.86),
    "M_Waterfall": (0.82, 0.92, 0.98),
    "M_Rock":      (0.60, 0.58, 0.54),
    "M_Trunk":     (0.42, 0.29, 0.19),
    "M_Leaf":      (0.20, 0.50, 0.24),
    "M_LeafLight": (0.40, 0.70, 0.30),
    "M_Pine":      (0.14, 0.40, 0.26),
    "M_BigLeaf":   (0.52, 0.80, 0.42),
    "M_FlowerW":   (0.97, 0.96, 0.90),
    "M_FlowerY":   (0.98, 0.84, 0.28),
    "M_FlowerP":   (0.95, 0.55, 0.72),
    "M_Invisible": (1.00, 0.00, 1.00),
}

# ---------------------------------------------------------------
# 地形の形(高さを返す関数)
# ---------------------------------------------------------------
def sstep(a, b, x):
    t = (x - a) / (b - a)
    t = 0.0 if t < 0 else (1.0 if t > 1 else t)
    return t * t * (3 - 2 * t)

def bump(y, c, r):
    return math.exp(-((y - c) / r) ** 2)

def smooth_keys(keys, y):
    # (Y, 値) の点をなめらかな曲線でつなぐ(エルミート補間)
    if y <= keys[0][0]:
        return keys[0][1]
    if y >= keys[-1][0]:
        return keys[-1][1]
    for i in range(len(keys) - 1):
        y0, v0 = keys[i]; y1, v1 = keys[i + 1]
        if y <= y1:
            ya, va = keys[max(i - 1, 0)]; yb, vb = keys[min(i + 2, len(keys) - 1)]
            m0 = (v1 - va) / (y1 - ya) * (y1 - y0)
            m1 = (vb - v0) / (yb - y0) * (y1 - y0)
            t = (y - y0) / (y1 - y0)
            return (2 * t ** 3 - 3 * t ** 2 + 1) * v0 + (t ** 3 - 2 * t ** 2 + t) * m0 + (-2 * t ** 3 + 3 * t ** 2) * v1 + (t ** 3 - t ** 2) * m1
    return keys[-1][1]

# 谷の真ん中の線。大きなS字にして、スタートから先(特にボスの広場)が見通せないようにする
# スタート → 右へ曲がって湖の草原 → 左へ大きく回りこむ → 峠 → 盆地のボスの広場
CX_KEYS = [(-600, 0), (-140, 0), (300, -30), (700, 170), (1050, 290), (1400, 110), (1700, -190), (1950, -240), (2300, -70), (2900, -40)]

def center_x(y):
    return smooth_keys(CX_KEYS, y) + 12 * math.sin(y / 170.0 + 1.3)

def width_l(y):
    return 165 + 150 * bump(y, 60, 230) + 90 * bump(y, 1050, 230) - 30 * bump(y, 1910, 80)

def width_r(y):
    return 165 + 150 * bump(y, 60, 230) + 280 * bump(y, 1050, 240) - 30 * bump(y, 1910, 80)

# 谷の底の高さ。(Y, 高さ) の点をなめらかにつなぐ
#   スタートからゆるくのぼって湖へ → 坂をのぼって峠(1910) → 下った先の盆地がボスの広場
#   峠に立つまでボスの広場は見えない。小川は峠の手前の湧き水から南へ下って流れる(水は常に下り)
ELEV_KEYS = [(-400, 0), (250, 0), (700, 18), (1180, 30), (1380, 42), (1660, 96), (1910, 128), (1960, 128), (2120, 100), (2900, 102)]

def elev(y):
    if y <= ELEV_KEYS[0][0]:
        return ELEV_KEYS[0][1]
    for (y0, h0), (y1, h1) in zip(ELEV_KEYS, ELEV_KEYS[1:]):
        if y <= y1:
            return h0 + (h1 - h0) * sstep(y0, y1, y)
    return ELEV_KEYS[-1][1]

def nz(x, y, s, seed=0.0):
    return noise.noise(Vector((x / s, y / s, seed)))

# 湧き水(峠への坂の途中、谷の西の縁)。ここから小川が始まる
SPRING = (center_x(1770) - 0.72 * width_l(1770), 1770)
SPRING_R = 24.0

# 小川の線(湧き水 → 道を横切る → 湖 → 南へ。ずっと下り)
def build_stream_points():
    pts = []
    pts.append(SPRING)
    pts.append((center_x(1660) - 0.35 * width_l(1660), 1660))
    pts.append((center_x(1520), 1520))                       # 道を横切る浅瀬
    pts.append((center_x(1340) + 0.50 * width_r(1340), 1340))
    pts.append((center_x(1180) + 0.55 * width_r(1180), 1180))
    lake = (center_x(1050) + 0.55 * width_r(1050), 1050)
    pts.append(lake)
    pts.append((center_x(860) + 0.60 * width_r(860), 860))
    pts.append((center_x(560) + 0.55 * width_r(560), 560))
    pts.append((center_x(260) + 0.55 * width_r(260), 260))
    pts.append((center_x(-40) + 0.70 * width_r(-40), -40))
    pts.append((center_x(-260) + 0.40 * width_r(-260), -300))
    # なめらかにするため細かく分ける(Catmull-Rom)
    out = []
    P = [pts[0]] + pts + [pts[-1]]
    for i in range(1, len(P) - 2):
        p0, p1, p2, p3 = [Vector((p[0], p[1])) for p in P[i - 1:i + 3]]
        for k in range(8):
            t = k / 8.0
            q = 0.5 * ((2 * p1) + (-p0 + p2) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t * t + (-p0 + 3 * p1 - 3 * p2 + p3) * t ** 3)
            out.append((q.x, q.y))
    out.append(pts[-1])
    return out, lake

STREAM, LAKE_C = build_stream_points()

def seg_dist(px, py, a, b):
    ax, ay = a; vx, vy = b[0] - ax, b[1] - ay
    L = vx * vx + vy * vy or 1e-9
    t = max(0.0, min(1.0, ((px - ax) * vx + (py - ay) * vy) / L))
    return math.hypot(px - ax - t * vx, py - ay - t * vy)

# 小川までの距離を速く求めるため、Yで区切った表を作っておく
_STREAM_SEGS = list(zip(STREAM, STREAM[1:]))
def stream_dist(x, y):
    best = 1e9
    for a, b in _STREAM_SEGS:
        if min(a[1], b[1]) - 60 > y or max(a[1], b[1]) + 60 < y:
            continue
        d = seg_dist(x, y, a, b)
        if d < best:
            best = d
    return best

def trail_x(y):
    # 獣道は谷の真ん中を少しだけ揺らぎながら通る
    return center_x(y) + 18 * math.sin(y / 130.0 + 0.7)

def lateral(x, y):
    # 谷の中心からの距離を、その側の幅で割った値(1で谷の縁)と、縁からはみ出した距離
    dx = x - center_x(y)
    w = width_l(y) if dx < 0 else width_r(y)
    return abs(dx) / w, max(0.0, abs(dx) - w)

ARENA_C = (center_x(ARENA_Y), ARENA_Y)

def arena_dist(x, y):
    return math.hypot(x - ARENA_C[0], y - ARENA_C[1])

def in_valley(x, y):
    u, _ = lateral(x, y)
    return u < 1.0 and Y_START < y < Y_END

def is_walkable(x, y):
    return in_valley(x, y) or arena_dist(x, y) < ARENA_R

def in_arena(x, y, margin=0.0):
    return arena_dist(x, y) < ARENA_R + margin

def out_dist(x, y):
    # 歩ける範囲(谷+広場)の縁からはみ出した距離(中なら0)
    u, dout = lateral(x, y)
    dv = max(dout, max(0.0, Y_START - y) * 0.9, max(0.0, y - Y_END))
    da = max(0.0, arena_dist(x, y) - ARENA_R)
    return min(dv, da)

def outside_rise(x, y, d):
    # 歩ける範囲の外は、木の生えたゆるやかな丘になって高くなる(奥も手前と同じ)
    if d <= 0:
        return 0.0
    rise = 260.0 * (1.0 - math.exp(-d / 430.0)) + 0.06 * d
    rise *= 1.0 + 0.35 * nz(x, y, 420, 3.0)
    hill = 45.0 * max(0.0, nz(x, y, 260, 4.0)) * min(1.0, d / 160.0)
    return rise + hill

def height(x, y):
    # 谷の地形
    u, dout = lateral(x, y)
    dv = max(dout, max(0.0, Y_START - y) * 0.9, max(0.0, y - Y_END))
    inner = 18.0 * min(u, 1.0) ** 2 + 5.0 * nz(x, y, 140, 1.0) + 2.0 * nz(x, y, 55, 2.0)
    hv = elev(y) + inner + outside_rise(x, y, dv)
    # ボスの広場(ほぼ平らな円。縁に向かってほんの少しだけ上がる)
    ad = arena_dist(x, y)
    ka = min(ad / ARENA_R, 1.0)
    ha = ARENA_FLOOR + 6.0 * ka ** 3 + 1.2 * nz(x, y, 120, 12.0) * ka + outside_rise(x, y, max(0.0, ad - ARENA_R))
    h = min(hv, ha)   # 谷と広場の「くぼみ」をつなげる
    # 湧き水のくぼみ
    pd = math.hypot(x - SPRING[0], y - SPRING[1])
    if pd < SPRING_R * 1.5:
        h -= 4.0 * (1.0 - sstep(SPRING_R * 0.5, SPRING_R * 1.5, pd))
    # 小川の溝
    sd = stream_dist(x, y)
    if sd < STREAM_HALF * 2.2:
        h -= STREAM_DEPTH * (1.0 - sstep(STREAM_HALF * 0.6, STREAM_HALF * 2.2, sd))
    # 湖のくぼみ
    ld = math.hypot(x - LAKE_C[0], y - LAKE_C[1])
    if ld < LAKE_R * 1.35:
        h -= LAKE_DEPTH * (1.0 - sstep(LAKE_R * 0.55, LAKE_R * 1.35, ld))
    return h

# 谷の外の丘を残す範囲(歩ける範囲の縁からの距離)。これより先は丘の稜線の向こうで見えないので作らない
OUTER_KEEP = 460.0

# ---------------------------------------------------------------
# ここから下は組み立ての処理
# ---------------------------------------------------------------
bpy.ops.wm.read_factory_settings(use_empty=True)

def make_material(name, rgb, alpha=1.0):
    m = bpy.data.materials.new(name)
    m.diffuse_color = (rgb[0], rgb[1], rgb[2], alpha)
    try:
        m.use_nodes = True
    except Exception:
        pass
    if m.node_tree:
        bsdf = m.node_tree.nodes.get("Principled BSDF")
        if bsdf:
            bsdf.inputs["Base Color"].default_value = (rgb[0], rgb[1], rgb[2], 1.0)
            bsdf.inputs["Roughness"].default_value = 1.0
            if alpha < 1.0:
                bsdf.inputs["Alpha"].default_value = alpha
    return m

MATERIALS = {n: make_material(n, c) for n, c in COLORS.items()}
MATERIALS["M_Invisible"].diffuse_color = (1.0, 0.0, 1.0, 0.0)
if MATERIALS["M_Invisible"].node_tree:
    MATERIALS["M_Invisible"].node_tree.nodes["Principled BSDF"].inputs["Alpha"].default_value = 0.0
MATERIALS["M_Water"].diffuse_color = (0.30, 0.62, 0.86, 0.75)

BUILD = {}
# 頂点カラー(オブジェクト名 → {頂点: (R,G,B)})。ここに無い頂点は、その面のマテリアルの色になる
VCOL = {}

def mix(a, b, t):
    t = 0.0 if t < 0 else (1.0 if t > 1 else t)
    return (a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t)

def mul(c, k):
    return (min(1.0, c[0] * k), min(1.0, c[1] * k), min(1.0, c[2] * k))

C_GRASS_D = (0.30, 0.58, 0.22)
C_GRASS_L = (0.50, 0.75, 0.29)
C_GRASS_Y = (0.70, 0.80, 0.34)
C_HILL = (0.26, 0.50, 0.24)
C_TRAIL = (0.76, 0.71, 0.47)
C_SAND = (0.84, 0.78, 0.58)
C_BED = (0.44, 0.47, 0.42)
C_ROCK = (0.58, 0.56, 0.52)
C_MOUNT = (0.52, 0.55, 0.62)
C_SNOW = (0.95, 0.97, 1.00)

def terrain_color(x, y, z, slope, walk):
    # 草の濃淡(大きなまだら)+黄緑のハイライト
    c = mix(C_GRASS_D, C_GRASS_L, sstep(-0.35, 0.45, nz(x, y, 230, 7.0)))
    c = mix(c, C_GRASS_Y, 0.55 * sstep(0.30, 0.75, nz(x, y, 85, 11.0)))
    if not walk:
        c = mix(c, C_HILL, sstep(0, 500, out_dist(x, y)) * 0.7)
    sd = stream_dist(x, y)
    ld = math.hypot(x - LAKE_C[0], y - LAKE_C[1])
    pd = math.hypot(x - SPRING[0], y - SPRING[1])
    if walk:
        tw = 1.0 - sstep(TRAIL_HALF * 0.5, TRAIL_HALF * 1.5, abs(x - trail_x(y)) * (1.0 - 0.3 * nz(x, y, 40, 6.0)))
        tw *= 1.0 - sstep(ARENA_Y - ARENA_R * 0.7, ARENA_Y - ARENA_R * 0.3, y)   # 獣道は広場に入ると消える
        c = mix(c, C_TRAIL, tw * 0.9)
        # ボスの広場は、ふみならされた明るい短い草
        c = mix(c, (0.56, 0.76, 0.33), (1.0 - sstep(ARENA_R * 0.75, ARENA_R * 1.0, arena_dist(x, y))) * 0.6)
    # 水辺の砂と川底
    sand = max(1.0 - sstep(STREAM_HALF * 1.0, STREAM_HALF * 1.9, sd), 1.0 - sstep(LAKE_R * 0.95, LAKE_R * 1.35, ld),
               1.0 - sstep(SPRING_R * 1.0, SPRING_R * 1.5, pd))
    c = mix(c, C_SAND, sand)
    bed = max(1.0 - sstep(STREAM_HALF * 0.5, STREAM_HALF * 1.0, sd), 1.0 - sstep(LAKE_R * 0.6, LAKE_R * 0.95, ld))
    c = mix(c, C_BED, bed)
    # 急な斜面は岩肌、高い所は山肌と雪
    c = mix(c, C_ROCK, sstep(26, 42, slope))
    base = elev(min(max(y, -400), 2800))
    c = mix(c, C_MOUNT, sstep(320, 480, z - base))
    c = mix(c, C_SNOW, sstep(600 + 50 * nz(x, y, 200, 9.0), 680 + 50 * nz(x, y, 200, 9.0), z - elev(2440)))
    return c

def target(objname):
    if objname not in BUILD:
        BUILD[objname] = {"bm": bmesh.new(), "mats": []}
    return BUILD[objname]

def mat_index(t, m):
    if m not in t["mats"]:
        t["mats"].append(m)
    return t["mats"].index(m)

def slope_deg(a, b, c):
    n = (b - a).cross(c - a)
    if n.length == 0:
        return 0.0
    n.normalize()
    return math.degrees(math.acos(max(-1.0, min(1.0, abs(n.z)))))

# --- 細かい地面(谷の中は Ground、外は Outer) ---
def build_grid(x0, x1, y0, y1, cell, hfunc, classify, skip=None, zoff=0.0):
    nx = int(round((x1 - x0) / cell)); ny = int(round((y1 - y0) / cell))
    H = [[hfunc(x0 + i * cell, y0 + j * cell) + zoff for i in range(nx + 1)] for j in range(ny + 1)]
    verts = {}
    def vslope(i, j):
        i0, i1 = max(i - 1, 0), min(i + 1, nx); j0, j1 = max(j - 1, 0), min(j + 1, ny)
        gx = (H[j][i1] - H[j][i0]) / ((i1 - i0) * cell); gy = (H[j1][i] - H[j0][i]) / ((j1 - j0) * cell)
        return math.degrees(math.atan(math.hypot(gx, gy)))
    def V(t, objname, i, j):
        key = (id(t), i, j)
        v = verts.get(key)
        if v is None:
            x, y = x0 + i * cell, y0 + j * cell
            v = t["bm"].verts.new((x, y, H[j][i]))
            verts[key] = v
            VCOL.setdefault(objname, {})[v] = terrain_color(x, y, H[j][i] - zoff, vslope(i, j), objname == "Ground")
        return v
    for j in range(ny):
        for i in range(nx):
            cx = x0 + (i + 0.5) * cell; cy = y0 + (j + 0.5) * cell
            if skip and skip(cx, cy):
                continue
            objname, mname = classify(cx, cy, i, j, H)
            t = target(objname)
            a, b, c, d = V(t, objname, i, j), V(t, objname, i + 1, j), V(t, objname, i + 1, j + 1), V(t, objname, i, j + 1)
            try:
                f = t["bm"].faces.new((a, b, c, d))
                f.material_index = mat_index(t, mname)
            except ValueError:
                pass

def classify_inner(cx, cy, i, j, H):
    a = Vector((0, 0, H[j][i])); b = Vector((CELL, 0, H[j][i + 1])); c = Vector((0, CELL, H[j + 1][i]))
    sl = slope_deg(a, b, c)
    walk = is_walkable(cx, cy)
    sd = stream_dist(cx, cy)
    ld = math.hypot(cx - LAKE_C[0], cy - LAKE_C[1])
    if walk:
        if ld < LAKE_R * 1.05:
            m = "M_Sand"
        elif sd < STREAM_HALF * 1.1:
            m = "M_Riverbed"
        elif ld < LAKE_R * 1.3 or sd < STREAM_HALF * 1.6:
            m = "M_Sand"
        elif math.hypot(cx - SPRING[0], cy - SPRING[1]) < SPRING_R * 1.4:
            m = "M_Sand"
        elif cy < ARENA_Y - ARENA_R * 0.5 and abs(cx - trail_x(cy)) < TRAIL_HALF * (1.0 + 0.35 * nz(cx, cy, 40, 6.0)):
            m = "M_Trail"
        elif sl > 24:
            m = "M_Cliff"
        else:
            m = "M_GrassLight" if nz(cx, cy, 90, 7.0) > 0.18 else "M_Grass"
        return "Ground", m
    if sd < STREAM_HALF * 1.1:
        return "Outer", "M_Riverbed"
    if sl > 40:
        return "Outer", "M_Cliff"
    return "Outer", ("M_Hill" if nz(cx, cy, 160, 8.0) < 0.25 else "M_Grass")

build_grid(-INNER_X, INNER_X, INNER_Y[0], INNER_Y[1], CELL, height, classify_inner,
           skip=lambda cx, cy: out_dist(cx, cy) > OUTER_KEEP)

# --- 水面(小川と湖) ---
tw = target("Water"); wi = mat_index(tw, "M_Water")
bmw = tw["bm"]
prev = None
for k, (sx, sy) in enumerate(STREAM):
    a = Vector(STREAM[max(k - 1, 0)]); b = Vector(STREAM[min(k + 1, len(STREAM) - 1)])
    tdir = (b - a).normalized() if (b - a).length > 0 else Vector((0, 1))
    nrm = Vector((-tdir.y, tdir.x))
    zc = min(height(sx, sy), height(sx + nrm.x * 4, sy + nrm.y * 4), height(sx - nrm.x * 4, sy - nrm.y * 4)) + STREAM_DEPTH * 0.55
    w = STREAM_HALF * 1.05
    v1 = bmw.verts.new((sx + nrm.x * w, sy + nrm.y * w, zc))
    v2 = bmw.verts.new((sx - nrm.x * w, sy - nrm.y * w, zc))
    if prev:
        f = bmw.faces.new((prev[0], prev[1], v2, v1)); f.material_index = wi
    prev = (v1, v2)
lake_z = height(LAKE_C[0], LAKE_C[1]) + LAKE_DEPTH * 0.62
ring = []
for k in range(32):
    ang = 2 * math.pi * k / 32
    ring.append(bmw.verts.new((LAKE_C[0] + math.cos(ang) * LAKE_R * 1.08, LAKE_C[1] + math.sin(ang) * LAKE_R * 1.08, lake_z)))
cen = bmw.verts.new((LAKE_C[0], LAKE_C[1], lake_z))
for k in range(32):
    f = bmw.faces.new((cen, ring[k], ring[(k + 1) % 32])); f.material_index = wi

# 湧き水の水面
spring_z = height(*SPRING) + 2.6
ring = [bmw.verts.new((SPRING[0] + math.cos(6.283 * k / 20) * SPRING_R * 1.05, SPRING[1] + math.sin(6.283 * k / 20) * SPRING_R * 1.05, spring_z)) for k in range(20)]
cen = bmw.verts.new((SPRING[0], SPRING[1], spring_z))
for k in range(20):
    f = bmw.faces.new((cen, ring[k], ring[(k + 1) % 20])); f.material_index = wi

# --- 見えない壁(谷の縁) ---
twl = target("Wall_Invisible"); wli = mat_index(twl, "M_Invisible")
def wall_strip(points):
    bm = twl["bm"]
    prevq = None
    for k, (x, y) in enumerate(points):
        a = Vector(points[max(k - 1, 0)]); b = Vector(points[min(k + 1, len(points) - 1)])
        tdir = (b - a).normalized(); nrm = Vector((-tdir.y, tdir.x)) * (WALL_THICK * 0.5)
        z0 = height(x, y) - 20.0; z1 = height(x, y) + WALL_HEIGHT
        q = [bm.verts.new((x + nrm.x, y + nrm.y, z0)), bm.verts.new((x - nrm.x, y - nrm.y, z0)),
             bm.verts.new((x - nrm.x, y - nrm.y, z1)), bm.verts.new((x + nrm.x, y + nrm.y, z1))]
        if prevq:
            for s in range(4):
                f = bm.faces.new((prevq[s], prevq[(s + 1) % 4], q[(s + 1) % 4], q[s])); f.material_index = wli
        prevq = q
ys = [Y_START + k * 10.0 for k in range(int((Y_END - Y_START) / 10.0) + 1)]
def cut_at_arena(points):
    # 広場の円に入ったところで止める(すき間ができないよう、円の中の1点まで含める)
    out = []
    for p in points:
        out.append(p)
        if arena_dist(*p) < ARENA_R:
            break
    return out
left = cut_at_arena([(center_x(y) - width_l(y), y) for y in ys])
right = cut_at_arena([(center_x(y) + width_r(y), y) for y in ys])
south = [(left[0][0] + (right[0][0] - left[0][0]) * k / 20.0, Y_START) for k in range(21)]
wall_strip(left); wall_strip(right); wall_strip(south)
# 広場の円の壁(谷とつながる入口だけ開ける)
N_ARC = 180
arc_pts = [(ARENA_C[0] + math.cos(6.283 * k / N_ARC) * ARENA_R, ARENA_C[1] + math.sin(6.283 * k / N_ARC) * ARENA_R) for k in range(N_ARC)]
open_flags = [in_valley(*p) for p in arc_pts]
start = next(i for i in range(N_ARC) if open_flags[i] and not open_flags[(i + 1) % N_ARC])   # 入口の右端
arc = []
i = start
while True:
    arc.append(arc_pts[i])          # 入口の両端は谷の壁と重なるように1点ずつ含める
    i = (i + 1) % N_ARC
    if open_flags[i]:
        arc.append(arc_pts[i])
        break
wall_strip(arc)

# --- 木・岩・花をつくる道具 ---
def add_faces_mat(t, verts, m):
    mi = mat_index(t, m)
    for f in {f for v in verts if v.is_valid for f in v.link_faces}:
        f.material_index = mi

def grad(objname, verts, base, z0, z1, lo=0.72, hi=1.18):
    # 下が暗く上が明るいグラデーション(アニメ調の陰影)
    d = VCOL.setdefault(objname, {})
    for v in verts:
        if not v.is_valid:
            continue
        t = (v.co.z - z0) / max(z1 - z0, 1e-6)
        d[v] = mul(base, lo + (hi - lo) * max(0.0, min(1.0, t)))

def jitter(c, a=0.06):
    return (max(0, c[0] + random.uniform(-a, a)), max(0, c[1] + random.uniform(-a, a)), max(0, c[2] + random.uniform(-a, a) * 0.6))

PINE_COLS = [(0.13, 0.40, 0.27), (0.16, 0.45, 0.25), (0.11, 0.35, 0.28)]
BROAD_COLS = [(0.24, 0.55, 0.24), (0.36, 0.66, 0.28), (0.46, 0.72, 0.30), (0.30, 0.60, 0.22)]

def canopy(objname, m, cx, cy, cz, R, base, lobes, subdiv):
    # 葉のかたまり(もこもこ)。表面を凹凸で崩し、内側ほど暗く・外側と上ほど明るくして奥行きを出す
    t = target(objname)
    c0 = Vector((cx, cy, cz))
    seed = Vector((random.uniform(0, 100), random.uniform(0, 100), random.uniform(0, 100)))
    allv = []
    spots = [(Vector((0, 0, R * 0.05)), R * 0.72)]
    for k in range(lobes):
        th = 6.283 * k / lobes + random.uniform(-0.35, 0.35)
        ph = random.uniform(-0.25, 0.95)
        p = Vector((math.cos(th) * math.cos(ph) * R * 0.62, math.sin(th) * math.cos(ph) * R * 0.62, math.sin(ph) * R * 0.48))
        spots.append((p, R * random.uniform(0.42, 0.58)))
    for p, rr in spots:
        r = bmesh.ops.create_icosphere(t["bm"], subdivisions=subdiv, radius=rr, matrix=Matrix.Translation(c0 + p))
        vs = [v for v in r["verts"] if v.is_valid]
        for v in vs:
            n = (v.co - (c0 + p)).normalized()
            v.co += n * rr * (0.14 * noise.noise(v.co * (1.6 / rr) + seed))
        add_faces_mat(t, vs, m)
        allv += vs
    d = VCOL.setdefault(objname, {})
    allv = [v for v in allv if v.is_valid]
    for v in allv:
        hz = (v.co.z - (cz - R * 0.6)) / (R * 1.3)
        out = (v.co - c0).length / (R * 1.05)
        k = 0.50 + 0.42 * max(0.0, min(1.0, hz)) + 0.30 * max(0.0, min(1.0, out - 0.45))
        d[v] = mul(base, k)
    return allv

PINE_SEG = [14]   # 針葉樹の段のギザギザの数(近くの木は多く、遠くの木は少なく)

def pine_tier(objname, x, y, zc, rr, hh, base, ztop, rot):
    # 縁がギザギザで少し垂れた針葉樹の段
    t = target(objname)
    seg = PINE_SEG[0]
    r = bmesh.ops.create_cone(t["bm"], cap_ends=True, segments=seg, radius1=rr, radius2=0.3, depth=hh,
                              matrix=Matrix.Translation((x, y, zc)) @ rot)
    vs = [v for v in r["verts"] if v.is_valid]
    zmin = min(v.co.z for v in vs)
    for v in vs:
        if abs(v.co.z - zmin) < 1e-3:
            dx, dy = v.co.x - x, v.co.y - y
            dist = math.hypot(dx, dy)
            if dist < rr * 0.2:
                v.co.z += hh * 0.25          # 底の真ん中は持ち上げて、下から見ても段に見えるように
                continue
            ang = math.atan2(dy, dx)
            k = int(round(ang / (2 * math.pi / seg))) % seg
            if k % 2:
                v.co.x = x + dx * 0.68; v.co.y = y + dy * 0.68; v.co.z += hh * 0.10
            else:
                v.co.z -= hh * random.uniform(0.04, 0.12)
    add_faces_mat(t, vs, "M_Pine")
    d = VCOL.setdefault(objname, {})
    for v in vs:
        if not v.is_valid:
            continue
        hz = (v.co.z - (zc - hh * 0.5)) / hh
        out = math.hypot(v.co.x - x, v.co.y - y) / max(rr, 1e-6)
        d[v] = mul(base, 0.55 + 0.35 * max(0.0, min(1.0, hz)) + 0.25 * out)

def tree(objname_leaf, objname_trunk, x, y, s=1.0, kind=None):
    z = height(x, y) - 1.0
    kind = kind or random.choice(["pine", "broad", "broad", "cypress"])
    tt = target(objname_trunk)
    th = (26 if kind != "cypress" else 18) * s
    r = bmesh.ops.create_cone(tt["bm"], cap_ends=True, segments=6, radius1=3.4 * s, radius2=2.0 * s, depth=th,
                              matrix=Matrix.Translation((x, y, z + th * 0.42)))
    add_faces_mat(tt, r["verts"], "M_Trunk")
    grad(objname_trunk, r["verts"], (0.42, 0.29, 0.19), z, z + th, 0.75, 1.1)
    tl = target(objname_leaf)
    rot = Matrix.Rotation(random.uniform(0, 6.28), 4, 'Z')
    detail = objname_trunk == "Obstacle"   # 谷の中の木(近くで見る木)だけ細かく作る
    PINE_SEG[0] = 14 if detail else 10
    if kind == "pine":
        base = jitter(random.choice(PINE_COLS), 0.03)
        tiers = random.choice((4, 5))
        top = z + (30 + 11 * tiers) * s
        for k in range(tiers):
            f = k / (tiers - 1)
            rr = (19 - 13 * f) * s; hh = (22 - 6 * f) * s; zz = (22 + k * 11) * s
            trot = rot @ Matrix.Rotation(random.uniform(0, 6.28), 4, 'Z')
            pine_tier(objname_leaf, x, y, z + zz, rr, hh, base, top, trot)
    elif kind == "cypress":
        base = jitter(random.choice(PINE_COLS), 0.03)
        for k in range(3):
            pine_tier(objname_leaf, x, y, z + (30 + k * 15) * s, (9.5 - k * 2.6) * s, (30 - k * 5) * s, base, z + 75 * s,
                      rot @ Matrix.Rotation(random.uniform(0, 6.28), 4, 'Z'))
    else:
        base = jitter(random.choice(BROAD_COLS), 0.04)
        m = "M_LeafLight" if base[1] > 0.6 else "M_Leaf"
        # 幹から斜めに伸びる枝
        for k in range(3):
            ang = 6.28 * k / 3 + random.uniform(-0.4, 0.4)
            r = bmesh.ops.create_cone(tt["bm"], cap_ends=True, segments=5, radius1=1.6 * s, radius2=0.6 * s, depth=14 * s,
                                      matrix=Matrix.Translation((x + math.cos(ang) * 3.5 * s, y + math.sin(ang) * 3.5 * s, z + 24 * s))
                                      @ Matrix.Rotation(0.75, 4, Vector((-math.sin(ang), math.cos(ang), 0))))
            add_faces_mat(tt, r["verts"], "M_Trunk")
            grad(objname_trunk, r["verts"], (0.42, 0.29, 0.19), z, z + th, 0.75, 1.1)
        canopy(objname_leaf, m, x, y, z + 36 * s, 17 * s, base, random.choice((6, 7, 8)), 2 if detail else 1)

def bush(objname, x, y, s=1.0):
    z = height(x, y) - 1.0
    t = target(objname)
    base = jitter(random.choice(BROAD_COLS), 0.04)
    allv = []
    for k in range(3):
        r = bmesh.ops.create_icosphere(t["bm"], subdivisions=1, radius=random.uniform(5, 8) * s,
                                       matrix=Matrix.Translation((x + random.uniform(-6, 6) * s, y + random.uniform(-6, 6) * s, z + 3 * s))
                                       @ Matrix.Diagonal((1, 1, 0.75, 1)))
        add_faces_mat(t, r["verts"], "M_Leaf")
        allv += r["verts"]
    grad(objname, allv, base, z - 2, z + 10 * s, 0.6, 1.2)

def one_rock(objname, x, y, s, sink, base):
    # 玉を凹凸で崩してから、何枚かの平面で削って「割れた面」を作る
    t = target(objname)
    z = height(x, y)
    cen = Vector((x, y, z + s * sink))
    r = bmesh.ops.create_icosphere(t["bm"], subdivisions=2 if s > 2.5 else 1, radius=s,
                                   matrix=Matrix.Translation(cen) @ Matrix.Rotation(random.uniform(0, 6.28), 4, 'Z')
                                   @ Matrix.Diagonal((random.uniform(0.9, 1.3), random.uniform(0.7, 1.1), random.uniform(0.55, 0.85), 1.0)))
    vs = [v for v in r["verts"] if v.is_valid]
    seed = Vector((random.uniform(0, 100), random.uniform(0, 100), random.uniform(0, 100)))
    for v in vs:
        dvec = (v.co - cen)
        n = dvec.normalized()
        disp = 0.20 * noise.noise(v.co * (0.8 / s) + seed) + 0.08 * noise.noise(v.co * (2.4 / s) + seed * 1.7)
        v.co += n * s * disp
    for k in range(random.randint(2, 4)):
        pn = Vector((random.uniform(-1, 1), random.uniform(-1, 1), random.uniform(0.2, 1.0))).normalized()
        pd = s * random.uniform(0.45, 0.72)
        for v in vs:
            dist = (v.co - cen).dot(pn)
            if dist > pd:
                v.co -= pn * (dist - pd)
    for v in vs:   # 地面にめりこむ底は平らに
        if v.co.z < z - s * 0.3:
            v.co.z = z - s * 0.3
    add_faces_mat(t, vs, "M_Rock")
    d = VCOL.setdefault(objname, {})
    for v in vs:
        n = (v.co - cen).normalized()
        c = mul(base, 0.70 + 0.42 * max(0.0, n.z) + 0.10 * max(0.0, -n.y))
        c = mix(c, (0.36, 0.56, 0.26), sstep(0.55, 0.85, n.z) * 0.75)       # 上を向いた面は苔
        c = mix((0.30, 0.42, 0.24), c, sstep(z - s * 0.25, z + s * 0.25, v.co.z))  # 根元は湿った緑
        d[v] = c

def rock(objname, x, y, s, sink=0.25):
    base = jitter((0.62, 0.60, 0.56), 0.03)
    one_rock(objname, x, y, s, sink, base)
    if s > 3.0:
        # 大きな岩のそばに小さな岩を寄せて、かたまりにする
        for k in range(random.randint(1, 2)):
            ang = random.uniform(0, 6.28); dd = s * random.uniform(0.9, 1.3)
            one_rock(objname, x + math.cos(ang) * dd, y + math.sin(ang) * dd, s * random.uniform(0.35, 0.55), sink, base)

FLOWER_COLS = {"M_FlowerW": (0.98, 0.97, 0.92), "M_FlowerY": (0.99, 0.85, 0.30), "M_FlowerP": (0.96, 0.58, 0.75)}

def double_tri(t, d, pts, cols, mi):
    # 両面の三角形(裏は別の頂点で逆向き)
    bm = t["bm"]
    a = [bm.verts.new(p) for p in pts]
    b = [bm.verts.new(p) for p in pts]
    f1 = bm.faces.new(a); f1.material_index = mi
    f2 = bm.faces.new((b[1], b[0], b[2])); f2.material_index = mi
    for v, c in zip(a, cols): d[v] = c
    for v, c in zip(b, cols): d[v] = c

def flower(t, d, fx, fy, mm):
    z = height(fx, fy)
    sh = random.uniform(3.0, 4.6)                 # 茎の長さ
    tilt = Vector((random.uniform(-0.6, 0.6), random.uniform(-0.6, 0.6), 0))
    head = Vector((fx, fy, z + sh)) + tilt
    leafm = mat_index(t, "M_Leaf")
    # 茎(細い三角柱)
    r = bmesh.ops.create_cone(t["bm"], cap_ends=False, segments=3, radius1=0.22, radius2=0.14, depth=sh,
                              matrix=Matrix.Translation((fx + tilt.x * 0.5, fy + tilt.y * 0.5, z + sh * 0.5)))
    for v in r["verts"]:
        if v.is_valid: d[v] = (0.28, 0.52, 0.22)
    for f in {f for v in r["verts"] if v.is_valid for f in v.link_faces}:
        f.material_index = leafm
    # 葉(1枚)
    ang = random.uniform(0, 6.28); dirv = Vector((math.cos(ang), math.sin(ang), 0)); perp = Vector((-dirv.y, dirv.x, 0))
    lb = Vector((fx, fy, z + sh * 0.35)); lt = lb + dirv * 2.2 + Vector((0, 0, 0.8))
    double_tri(t, d, (lb + perp * 0.0, lb + dirv * 1.1 + perp * 0.55 + Vector((0, 0, 0.5)), lt), [(0.26, 0.50, 0.20), (0.34, 0.60, 0.24), (0.42, 0.68, 0.28)], leafm)
    double_tri(t, d, (lb, lt, lb + dirv * 1.1 - perp * 0.55 + Vector((0, 0, 0.5))), [(0.26, 0.50, 0.20), (0.42, 0.68, 0.28), (0.34, 0.60, 0.24)], leafm)
    # 花びら5枚(上向きに開く)
    pm = mat_index(t, mm)
    pc = FLOWER_COLS[mm]; pin = mul(pc, 0.82)
    L = random.uniform(1.3, 1.8)
    a0 = random.uniform(0, 6.28)
    for k in range(5):
        a = a0 + 6.283 * k / 5
        dv = Vector((math.cos(a), math.sin(a), 0)); pv = Vector((-dv.y, dv.x, 0))
        tip = head + dv * L + Vector((0, 0, L * 0.45))
        s1 = head + dv * L * 0.5 + pv * L * 0.38 + Vector((0, 0, L * 0.18))
        s2 = head + dv * L * 0.5 - pv * L * 0.38 + Vector((0, 0, L * 0.18))
        double_tri(t, d, (head, s1, tip), [pin, pc, pc], pm)
        double_tri(t, d, (head, tip, s2), [pin, pc, pc], pm)
    # 花芯
    cm = mat_index(t, "M_FlowerY")
    r = bmesh.ops.create_icosphere(t["bm"], subdivisions=0, radius=0.45, matrix=Matrix.Translation(head + Vector((0, 0, 0.2))))
    ccol = (0.98, 0.62, 0.20) if mm == "M_FlowerY" else (0.99, 0.84, 0.30)
    for v in r["verts"]:
        if v.is_valid: d[v] = ccol
    for f in {f for v in r["verts"] if v.is_valid for f in v.link_faces}:
        f.material_index = cm

def flower_patch(x, y, m, n=12, spread=9):
    t = target("Deco_Flowers")
    d = VCOL.setdefault("Deco_Flowers", {})
    for k in range(n):
        fx, fy = x + random.uniform(-spread, spread), y + random.uniform(-spread, spread)
        mm = m if random.random() < 0.75 else random.choice(list(FLOWER_COLS))
        flower(t, d, fx, fy, mm)

def grass_tuft(objname, x, y, h=4.0, base=(0.26, 0.52, 0.20), tip=(0.62, 0.82, 0.36), blades=3):
    t = target(objname)
    d = VCOL.setdefault(objname, {})
    z = height(x, y) - 0.3
    gi = mat_index(t, "M_Grass")
    for k in range(blades):
        ang = random.uniform(0, 6.28); w = h * 0.12
        lean = Vector((random.uniform(-0.35, 0.35), random.uniform(-0.35, 0.35))) * h
        ox, oy = math.cos(ang) * w, math.sin(ang) * w
        a = t["bm"].verts.new((x - ox, y - oy, z)); b = t["bm"].verts.new((x + ox, y + oy, z))
        top = (x + lean.x, y + lean.y, z + h * random.uniform(0.8, 1.25))
        c = t["bm"].verts.new(top)
        f = t["bm"].faces.new((a, b, c)); f.material_index = gi
        # 裏側の面(どちらから見ても見えるように、別の頂点で逆向きに作る)
        a2 = t["bm"].verts.new(a.co); b2 = t["bm"].verts.new(b.co); c2 = t["bm"].verts.new(top)
        f2 = t["bm"].faces.new((b2, a2, c2)); f2.material_index = gi
        d[a] = d[b] = d[a2] = d[b2] = base; d[c] = d[c2] = tip

def clear_of_features(x, y, margin):
    if abs(x - trail_x(y)) < TRAIL_HALF + margin:
        return False
    if stream_dist(x, y) < STREAM_HALF * 1.6 + margin:
        return False
    if math.hypot(x - LAKE_C[0], y - LAKE_C[1]) < LAKE_R * 1.3 + margin:
        return False
    return True

# --- 大樹(目印)。ボスの広場の奥の丘に立てる(広場の中だと戦いの邪魔になるので壁の外) ---
GOAL = (ARENA_C[0] + 30, ARENA_Y + ARENA_R + 80)
gz = height(*GOAL)
LS = 0.55   # 大樹の大きさ(峠をこえるまで見えないように、以前より小さめ)
tl = target("Deco_Landmark")
r = bmesh.ops.create_cone(tl["bm"], cap_ends=True, segments=10, radius1=28 * LS, radius2=14 * LS, depth=230 * LS,
                          matrix=Matrix.Translation((GOAL[0], GOAL[1], gz + 110 * LS)))
add_faces_mat(tl, r["verts"], "M_Trunk")
for k in range(5):  # 根元の張り出し
    ang = 2 * math.pi * k / 5 + 0.3
    r = bmesh.ops.create_cone(tl["bm"], cap_ends=True, segments=6, radius1=12 * LS, radius2=2 * LS, depth=40 * LS,
                              matrix=Matrix.Translation((GOAL[0] + math.cos(ang) * 24 * LS, GOAL[1] + math.sin(ang) * 24 * LS, gz + 6 * LS))
                              @ Matrix.Rotation(1.25, 4, Vector((-math.sin(ang), math.cos(ang), 0))))
    add_faces_mat(tl, r["verts"], "M_Trunk")
for (ox, oy, oz, rr, lobes) in ((0, 0, 280, 125, 12), (-110, 30, 235, 70, 7), (115, -20, 240, 72, 7), (20, 110, 230, 66, 7), (-15, -110, 245, 64, 7)):
    canopy("Deco_Landmark", "M_BigLeaf", GOAL[0] + ox * LS, GOAL[1] + oy * LS, gz + oz * LS, rr * LS, COLORS["M_BigLeaf"], lobes, 2)
for k in range(5):   # 大樹の太い枝
    ang = 6.283 * k / 5 + 0.6
    r = bmesh.ops.create_cone(tl["bm"], cap_ends=True, segments=7, radius1=9 * LS, radius2=3 * LS, depth=110 * LS,
                              matrix=Matrix.Translation((GOAL[0] + math.cos(ang) * 30 * LS, GOAL[1] + math.sin(ang) * 30 * LS, gz + 200 * LS))
                              @ Matrix.Rotation(0.9, 4, Vector((-math.sin(ang), math.cos(ang), 0))))
    add_faces_mat(tl, r["verts"], "M_Trunk")

# --- 谷の中の木(縁ぞいに少しだけ。幹は当たり判定あり。ボスの広場には置かない) ---
inner_trees = 0
tries = 0
while inner_trees < 34 and tries < 4000:
    tries += 1
    y = random.uniform(Y_START + 60, Y_END - 120)
    side = random.choice((-1, 1))
    w = width_l(y) if side < 0 else width_r(y)
    x = center_x(y) + side * w * random.uniform(0.72, 0.93)
    if not clear_of_features(x, y, 20) or in_arena(x, y, 40) or math.hypot(x - SPRING[0], y - SPRING[1]) < SPRING_R * 2:
        continue
    tree("Deco_Trees", "Obstacle", x, y, random.uniform(0.9, 1.3))
    inner_trees += 1

# --- 谷の中の岩 ---
rocks = 0; tries = 0
while rocks < 28 and tries < 4000:
    tries += 1
    y = random.uniform(Y_START + 80, Y_END - 100)
    side = random.choice((-1, 1))
    w = width_l(y) if side < 0 else width_r(y)
    x = center_x(y) + side * w * random.uniform(0.3, 0.9)
    if not clear_of_features(x, y, 16) or in_arena(x, y, 40) or math.hypot(x - SPRING[0], y - SPRING[1]) < SPRING_R * 2:
        continue
    rock("Obstacle", x, y, random.uniform(5, 13))
    rocks += 1

# --- 壁の外側の木(見た目だけ)。森のかたまりと、開けた草地ができるように配置する ---
def forest_density(x, y):
    return sstep(-0.15, 0.35, nz(x, y, 380, 21.0))

outer_trees = 0; tries = 0
while outer_trees < 720 and tries < 50000:
    tries += 1
    x = random.uniform(-INNER_X + 20, INNER_X - 20); y = random.uniform(INNER_Y[0] + 20, ARENA_Y + ARENA_R + 420)
    dout = out_dist(x, y)
    if is_walkable(x, y) or dout > OUTER_KEEP - 40 or math.hypot(x - GOAL[0], y - GOAL[1]) < 140:
        continue
    dens = forest_density(x, y) * math.exp(-dout / 300.0) + 0.12 * math.exp(-dout / 120.0)
    # ボスの広場のまわりは、木でぐるりと囲む(森の濃さに関係なく密に)
    ad = arena_dist(x, y)
    if ARENA_R < ad < ARENA_R + 260:
        dens = max(dens, 0.85 * math.exp(-(ad - ARENA_R) / 160.0))
    if random.random() > dens:
        continue
    if stream_dist(x, y) < STREAM_HALF * 2:
        continue
    h0 = height(x, y); sl = abs(height(x + 8, y) - h0) + abs(height(x, y + 8) - h0)
    if sl > 9:   # 急な崖には生やさない
        continue
    hi = h0 - elev(y)
    kind = random.choice(["pine", "pine", "cypress"]) if hi > 120 else random.choice(["pine", "broad", "broad", "cypress"])
    tree("Deco_Trees", "Deco_Trees", x, y, random.uniform(1.0, 1.8), kind=kind)
    outer_trees += 1

# --- 茂み(森の縁と谷の縁。見た目だけ) ---
bushes = 0; tries = 0
while bushes < 220 and tries < 20000:
    tries += 1
    x = random.uniform(-INNER_X + 20, INNER_X - 20); y = random.uniform(INNER_Y[0] + 20, ARENA_Y + ARENA_R + 160)
    u, dout = lateral(x, y)
    near_edge_inside = (0.88 < u < 1.0 and in_valley(x, y) and not in_arena(x, y)) or (ARENA_R - 18 < arena_dist(x, y) < ARENA_R)
    if not near_edge_inside and not (0 < out_dist(x, y) < 160):
        continue
    if not clear_of_features(x, y, 10):
        continue
    bush("Deco_Trees", x, y, random.uniform(0.8, 1.5))
    bushes += 1

# --- 斜面の大きな岩(見た目だけ。少し埋めて置く) ---
deco_rocks = 0; tries = 0
while deco_rocks < 90 and tries < 20000:
    tries += 1
    x = random.uniform(-INNER_X + 20, INNER_X - 20); y = random.uniform(INNER_Y[0] + 20, ARENA_Y + ARENA_R + 300)
    if is_walkable(x, y) or out_dist(x, y) > 420:
        continue
    h0 = height(x, y); sl = abs(height(x + 8, y) - h0) + abs(height(x, y + 8) - h0)
    if sl < 4 and random.random() > 0.25:   # 主に斜面に置く
        continue
    rock("Deco_Rocks", x, y, random.uniform(10, 26), sink=-0.15)
    deco_rocks += 1

# --- 川の中と岸の小石(見た目だけ) ---
stones = 0
for k in range(0, len(STREAM) - 1, 2):
    for n in range(2):
        a, b = Vector(STREAM[k]), Vector(STREAM[k + 1])
        p = a.lerp(b, random.random())
        tdir = (b - a).normalized() if (b - a).length else Vector((0, 1))
        nrm = Vector((-tdir.y, tdir.x)) * random.uniform(-1.6, 1.6) * STREAM_HALF
        rock("Deco_Rocks", p.x + nrm.x, p.y + nrm.y, random.uniform(1.8, 4.5), sink=0.0)
        stones += 1

# --- 草むら(谷の中の草地。見た目だけ) ---
tufts = 0; tries = 0
while tufts < 1800 and tries < 30000:
    tries += 1
    y = random.uniform(Y_START + 20, Y_END - 20)
    side = random.choice((-1, 1))
    w = width_l(y) if side < 0 else width_r(y)
    x = center_x(y) + side * w * random.uniform(0.0, 0.97)
    if not clear_of_features(x, y, 2):
        continue
    if nz(x, y, 120, 31.0) < -0.2 and random.random() < 0.7:   # 草むらにもまばらな所を作る
        continue
    for m in range(random.randint(2, 4)):
        grass_tuft("Deco_Grass", x + random.uniform(-4, 4), y + random.uniform(-4, 4), random.uniform(3.5, 6.5))
    tufts += 1
# ボスの広場の草むら(短めで、縁に多い)
for k in range(260):
    ang = random.uniform(0, 6.283); rr = ARENA_R * math.sqrt(random.uniform(0.15, 0.97))
    x, y = ARENA_C[0] + math.cos(ang) * rr, ARENA_C[1] + math.sin(ang) * rr
    if rr < ARENA_R * 0.7 and random.random() < 0.55:
        continue
    for m in range(random.randint(2, 3)):
        grass_tuft("Deco_Grass", x + random.uniform(-4, 4), y + random.uniform(-4, 4), random.uniform(3.0, 5.0))
    tufts += 1
# 湧き水のまわりのアシ
for k in range(30):
    ang = random.uniform(0, 6.283); rr = SPRING_R * random.uniform(1.05, 1.4)
    grass_tuft("Deco_Grass", SPRING[0] + math.cos(ang) * rr, SPRING[1] + math.sin(ang) * rr, random.uniform(8, 12),
               base=(0.30, 0.45, 0.22), tip=(0.66, 0.74, 0.40), blades=4)

# --- 湖と小川のほとりのアシ(見た目だけ) ---
reeds = 0
for k in range(140):
    ang = random.uniform(0, 6.28); rr = LAKE_R * random.uniform(1.0, 1.25)
    grass_tuft("Deco_Grass", LAKE_C[0] + math.cos(ang) * rr, LAKE_C[1] + math.sin(ang) * rr, random.uniform(9, 14),
               base=(0.30, 0.45, 0.22), tip=(0.66, 0.74, 0.40), blades=4)
    reeds += 1
for k in range(0, len(STREAM) - 1, 3):
    a, b = Vector(STREAM[k]), Vector(STREAM[k + 1])
    tdir = (b - a).normalized() if (b - a).length else Vector((0, 1))
    nrm = Vector((-tdir.y, tdir.x))
    s = random.choice((-1, 1)) * STREAM_HALF * random.uniform(1.4, 1.9)
    grass_tuft("Deco_Grass", a.x + nrm.x * s, a.y + nrm.y * s, random.uniform(8, 12), base=(0.30, 0.45, 0.22), tip=(0.66, 0.74, 0.40), blades=4)
    reeds += 1

# --- 道沿いの花(進む方向の目印) ---
flowers = 0
for k, y in enumerate(range(int(Y_START + 80), int(ARENA_Y - ARENA_R - 20), 95)):
    side = 1 if k % 2 == 0 else -1
    x = trail_x(y) + side * (TRAIL_HALF + 12)
    if stream_dist(x, y) < STREAM_HALF * 1.8 or math.hypot(x - LAKE_C[0], y - LAKE_C[1]) < LAKE_R * 1.3:
        continue
    flower_patch(x, y, ("M_FlowerW", "M_FlowerY", "M_FlowerP")[k % 3])
    flowers += 1
# ボスの広場の縁(内側)をぐるりと花で縁どる(中は戦うので空けておく)
for k in range(30):
    ang = 2 * math.pi * k / 30 + random.uniform(-0.05, 0.05)
    rr = ARENA_R * random.uniform(0.86, 0.95)
    x, y = ARENA_C[0] + math.cos(ang) * rr, ARENA_C[1] + math.sin(ang) * rr
    if in_valley(x, y) and y < ARENA_Y - ARENA_R * 0.75:   # 入口はふさがない
        continue
    flower_patch(x, y, ("M_FlowerW", "M_FlowerP", "M_FlowerY")[k % 3], n=10, spread=9)
# 大樹のまわり(壁の外の丘)も花畑にする
for k in range(16):
    ang = 2 * math.pi * k / 16
    rr = random.uniform(55, 110)
    flower_patch(GOAL[0] + math.cos(ang) * rr, GOAL[1] + math.sin(ang) * rr, ("M_FlowerW", "M_FlowerP", "M_FlowerY")[k % 3], n=10, spread=12)
# 草原(スタート・湖・広場の手前)には、ところどころに小さな花のかたまり
meadow = 0; tries = 0
while meadow < 50 and tries < 5000:
    tries += 1
    cy = random.choice((60, 1050, 1850)); y = cy + random.uniform(-220, 220)
    side = random.choice((-1, 1)); w = width_l(y) if side < 0 else width_r(y)
    x = center_x(y) + side * w * random.uniform(0.1, 0.85)
    if not is_walkable(x, y) or in_arena(x, y, 20) or not clear_of_features(x, y, 6):
        continue
    flower_patch(x, y, random.choice(list(FLOWER_COLS)), n=8, spread=7)
    meadow += 1

# --- bmesh からオブジェクトを作る ---
scene = bpy.context.scene
for objname, t in BUILD.items():
    bm = t["bm"]
    if objname not in ("Deco_Grass", "Deco_Flowers"):   # 草の裏表の面は頂点を分けたままにする
        bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=0.001)
    bm.normal_update()
    if objname in ("Ground", "Outer", "Water"):
        # 開いた面なので、上を向いていない面だけ裏返す
        bmesh.ops.reverse_faces(bm, faces=[f for f in bm.faces if f.normal.z < 0])
    elif objname == "Deco_Waterfall":
        bmesh.ops.recalc_face_normals(bm, faces=[f for f in bm.faces if len(f.verts) == 3])
        bm.normal_update()
        # 滝の帯(四角形)は谷の側(南)を向ける
        bmesh.ops.reverse_faces(bm, faces=[f for f in bm.faces if len(f.verts) == 4 and f.normal.y > 0])
    elif objname in ("Deco_Grass", "Deco_Flowers"):
        pass
    else:
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    # 頂点カラー(VCOL に無い頂点は、その面のマテリアルの色)
    cl = bm.loops.layers.color.new("Col")
    vd = VCOL.get(objname, {})
    for f in bm.faces:
        mc = COLORS[t["mats"][f.material_index]]
        for l in f.loops:
            c = vd.get(l.vert, mc)
            l[cl] = (c[0], c[1], c[2], 1.0)
    me = bpy.data.meshes.new(objname)
    bm.to_mesh(me)
    bm.free()
    if me.color_attributes:
        me.color_attributes.active_color_index = 0
        me.color_attributes.render_color_index = 0
    for mname in t["mats"]:
        me.materials.append(MATERIALS[mname])
    smooth = objname in ("Ground", "Outer")
    for p in me.polygons:
        p.use_smooth = smooth
    ob = bpy.data.objects.new(objname, me)
    scene.collection.objects.link(ob)

# --- 出現位置の目印 ---
SPAWNS = {
    "Spawn_Player":  (trail_x(-20), -20),
    "Spawn_Enemy_1": (center_x(600), 600),
    "Spawn_Enemy_2": (center_x(1050) - 60, 1050),
    "Spawn_Enemy_3": (center_x(1760), 1760),
    "Spawn_Arena_Entrance": (center_x(ARENA_Y - ARENA_R), ARENA_Y - ARENA_R),   # 広場の入口
    "Spawn_Boss":    (ARENA_C[0], ARENA_C[1] + ARENA_R * 0.35),                 # 広場の中心の少し奥
}
for name, (x, y) in SPAWNS.items():
    e = bpy.data.objects.new(name, None)
    e.empty_display_type = 'ARROWS'; e.empty_display_size = 10
    e.location = (x, y, height(x, y))
    scene.collection.objects.link(e)

# --- 保存と書き出し(Stage_Musou と同じ設定) ---
bpy.ops.wm.save_as_mainfile(filepath=BLEND_PATH)
bpy.ops.export_scene.fbx(
    filepath=FBX_PATH, use_selection=False, object_types={'MESH', 'EMPTY'}, use_mesh_modifiers=True,
    axis_forward='Z', axis_up='Y', apply_scale_options='FBX_SCALE_UNITS', bake_anim=False,
    add_leaf_bones=False, path_mode='AUTO',
)

# --- 確認用の画像 ---
if PREVIEW_PATH:
    scene.render.engine = 'BLENDER_WORKBENCH'
    scene.display.shading.light = 'STUDIO'
    scene.display.shading.color_type = 'VERTEX'
    scene.display.shading.show_shadows = True
    scene.display.shading.show_cavity = True
    w = bpy.data.worlds.new("PreviewSky"); w.color = (0.55, 0.75, 0.95); scene.world = w
    scene.render.resolution_x = 1280; scene.render.resolution_y = 720
    wi_ob = bpy.data.objects.get("Wall_Invisible")
    if wi_ob:
        wi_ob.hide_render = True
    cam_data = bpy.data.cameras.new("PreviewCam"); cam_data.clip_end = 20000
    cam = bpy.data.objects.new("PreviewCam", cam_data); scene.collection.objects.link(cam)
    scene.camera = cam
    shots = {
        "overview": ((1500, -900, 1700), (0, 1100, 0), 24),
        "start":    ((trail_x(-60), -60, height(trail_x(-60), -60) + 22), (trail_x(500), 600, 90), 30),
        "lake":     ((center_x(820) - 80, 820, 60), (center_x(1600), 1700, 120), 30),
        "climb":    ((center_x(1560), 1560, height(center_x(1560), 1560) + 22), (center_x(1900), 1900, 150), 30),
        "arena":    ((center_x(1935), 1935, height(center_x(1935), 1935) + 22), (ARENA_C[0], ARENA_C[1] + 60, ARENA_FLOOR + 20), 28),
        "arena_top": ((ARENA_C[0] + 520, ARENA_C[1] - 620, ARENA_FLOOR + 620), (ARENA_C[0], ARENA_C[1], ARENA_FLOOR), 30),
    }
    for name, (loc, tgt, lens) in shots.items():
        cam.location = loc; cam_data.lens = lens
        cam.rotation_euler = (Vector(tgt) - Vector(loc)).to_track_quat('-Z', 'Y').to_euler()
        scene.render.filepath = PREVIEW_PATH + "_" + name + ".png"
        bpy.ops.render.render(write_still=True)
    bpy.data.objects.remove(cam)

counts = {ob.name: len(ob.data.polygons) for ob in scene.objects if ob.type == 'MESH'}
print("STAGE_DONE", counts, "inner_trees=%d outer_trees=%d rocks=%d flowers=%d bushes=%d tufts=%d" % (inner_trees, outer_trees, rocks, flowers, bushes, tufts))
if PREVIEW_PATH:
    with open(PREVIEW_PATH + "_counts.txt", "w") as fp:
        fp.write(repr(counts))
