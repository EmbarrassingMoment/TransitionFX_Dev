"""
M_Transition_HeartIris を Named Reroute 注釈付きで構築する (in-place 再構築可)。

プラグインのコンテンツなので UE 5.5 のワークスペースで実行すること (CLAUDE.md "Plugin content is saved with UE 5.5")。
数式の原型は Saved/TransitionIdeas/transition_ideas_3.py (numpy プロトタイプ) の heart_iris (案 21)。

ハート形のアイリスが画面中央へ閉じ、途中 (Progress 0.5〜0.7) で一度だけドクンと脈打つ。
Iris の円を Inigo Quilez の正確なハート SDF に差し替えたもの。

  P      = Progress
  bump   = 0.5 - 0.5 * cos(2 pi * saturate((P - 0.5) / 0.2))      = sin^2(pi t)。0.5〜0.7 で 0→1→0
  s      = max(maxR * K * (1 - P) * (1 + Beat * bump), 1e-4)     ハートの拡大率
           K = 1.01 / R_IN。R_IN = 0.414214 は単位ハートの (0, CY) に内接する円の半径なので、
           P = 0 でハートは画面の外接円 (半径 maxR) を含む = どの縦横比でも画面全体が見える
  q      = (|p.x| / s, CY - p.y / s)                             ハート空間 (y 上向き、下の先端が原点)。CY = 0.585786
  sd     = sdHeart(q)                                            外側が正
           sum = q.x + q.y
           上側 (sum >= 1): length(q - (0.25, 0.75)) - sqrt(2) / 4
           下側           : sqrt(min(dot2(q - (0, 1)), dot2(q - 0.5 * max(sum, 0)))) * sign(q.x - q.y)
           分岐は If を使わず sel = saturate(floor(sum)) の Lerp で選ぶ
  d      = sd * s                                                画面上の距離 (p 単位、外側が正)
  w      = max(2px, Smoothness)
  mask   = smoothstep(-w * P, w * (1 - P), d)                   P = 0 で内側 (d < 0) は 0、P = 1 で d >= 0 の全域が 1
  出力   = lerp(SceneTexture.rgb, FadeColor, MF_ApplyInvert(mask, Invert)) -> EmissiveColor
  Beat = 0 なら単調な普通のアイリス。Beat > 0 だと脈打つ間だけ一度覆った縁が戻る。
ルール: GLSL ローカル変数 = Named Reroute Declaration / 再利用 = Usage。

実行例 (UE 5.5 ワークスペース):
  UnrealEditor-Cmd.exe T55W.uproject -run=pythonscript ^
    -script="<abs>/Plugins/DevMaterialTools/Tools/build_m_heartiris.py" -EnablePlugins=PythonScriptPlugin
"""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from tfx_material_graph import Graph, E, C_CO, C_FX, C_SC, C_UV  # noqa: E402

ADD = E.MaterialExpressionAdd
SUB = E.MaterialExpressionSubtract
MUL = E.MaterialExpressionMultiply
DIV = E.MaterialExpressionDivide
MAX = E.MaterialExpressionMax
MIN = E.MaterialExpressionMin
SAT = E.MaterialExpressionSaturate
ABS = E.MaterialExpressionAbs
FLOOR = E.MaterialExpressionFloor
APPEND = E.MaterialExpressionAppendVector

HEART_CY = 2.0 - math.sqrt(2.0)          # 0.585786: (0, CY) で上の切れ込み (0, 1) と下の辺 x = y までの距離が等しい
HEART_R_IN = (1.0 - HEART_CY)            # 0.414214: その点からハートの縁までの最短距離
START_SCALE = 1.01 / HEART_R_IN


def build_heart_iris():
    g = Graph("M_Transition_HeartIris")
    g.screen_coords(-4600, -500)

    prog_p = g.sparam("Progress", 0.5, -4600, 300)
    g.decl("prog", prog_p, -4450, 300, C_SC)
    beat_p = g.sparam("Beat", 0.3, -4600, 600)
    smooth_p = g.sparam("Smoothness", 0.0, -4600, 2600)

    # ---- bump = 0.5 - 0.5 cos(2 pi saturate((P - 0.5) / 0.2)) ----
    beat_t = g.unary(SAT, -4000, 450, g.binop(MUL, -4150, 450, g.binop(SUB, -4300, 450, g.use("prog", -4450, 450), 0.5), 5.0))
    cos_t = g.expr(E.MaterialExpressionCosine, -3850, 450, period=1.0)  # cos(2 pi x)
    g.connect(beat_t, "", cos_t, "")
    g.decl("bump", g.binop(SUB, -3550, 450, 0.5, g.binop(MUL, -3700, 450, cos_t, 0.5)), -3400, 450, C_SC)
    g.comment("bump = sin^2(pi t), t = saturate((P - 0.5) / 0.2): one heartbeat between Progress 0.5 and 0.7",
              -4660, 230, 1450, 340, C_SC)

    # ---- s = max(maxR * K * (1 - P) * (1 + Beat * bump), 1e-4) ----
    grow = g.binop(ADD, -3050, 700, g.binop(MUL, -3200, 700, beat_p, g.use("bump", -3350, 700)), 1.0)
    shrink = g.unary(E.MaterialExpressionOneMinus, -3050, 820, g.use("prog", -3200, 820))
    start = g.binop(MUL, -3050, 580, g.use("maxR", -3200, 580), START_SCALE)
    raw = g.binop(MUL, -2750, 650, g.binop(MUL, -2900, 620, start, shrink), grow)
    g.decl("s", g.binop(MAX, -2600, 650, raw, 1e-4), -2450, 650, C_SC)
    g.comment(f"s = heart scale: maxR * {START_SCALE:.6f} at P = 0 (the heart's inscribed circle covers the screen's "
              "circumcircle, any aspect ratio) -> 0 at P = 1, enlarged by Beat during the heartbeat",
              -3420, 520, 1100, 420, C_SC)

    # ---- q = (|p.x| / s, CY - p.y / s) ----
    hx = g.binop(DIV, -2150, 0, g.unary(ABS, -2300, 0, g.channel(-2450, 0, g.use("p", -2600, 0), "r")),
                 g.use("s", -2300, 80))
    g.decl("hx", hx, -2000, 0, C_CO)
    hy = g.binop(SUB, -2000, 200, HEART_CY, g.binop(DIV, -2150, 200, g.channel(-2450, 200, g.use("p", -2600, 200), "g"),
                                                g.use("s", -2300, 280)))
    g.decl("hy", hy, -1850, 200, C_CO)
    g.decl("q", g.binop(APPEND, -1700, 100, g.use("hx", -1850, 60), g.use("hy", -1850, 140)), -1550, 100, C_CO)
    g.decl("sum", g.binop(ADD, -1700, 300, g.use("hx", -1850, 300), g.use("hy", -1850, 380)), -1550, 300, C_CO)
    g.comment(f"q = (|p.x| / s, {HEART_CY:.6f} - p.y / s): heart space (y up, bottom tip at the origin, "
              "mirrored in x) / sum = q.x + q.y", -2660, -100, 1240, 500, C_CO)

    # ---- upper lobes: length(q - (0.25, 0.75)) - sqrt(2) / 4 ----
    lobe_c = g.expr(E.MaterialExpressionConstant2Vector, -1300, -350, r=0.25, g=0.75)
    lobe = g.unary(E.MaterialExpressionLength, -1000, -400, g.binop(SUB, -1150, -400, g.use("q", -1300, -450), lobe_c))
    g.decl("dUp", g.binop(SUB, -850, -400, lobe, math.sqrt(2.0) / 4.0), -700, -400, C_SC)

    # ---- lower part: sqrt(min(dot2(q - (0, 1)), dot2(q - 0.5 max(sum, 0)))) * sign(q.x - q.y) ----
    top_c = g.expr(E.MaterialExpressionConstant2Vector, -1300, 0, r=0.0, g=1.0)
    g.decl("toCusp", g.binop(SUB, -1150, -50, g.use("q", -1300, -100), top_c), -1000, -50, C_CO)
    d_cusp = g.binop(E.MaterialExpressionDotProduct, -850, -50, g.use("toCusp", -1000, -100), g.use("toCusp", -1000, 0))
    half = g.binop(MUL, -1150, 300, g.binop(MAX, -1300, 300, g.use("sum", -1450, 300), 0.0), 0.5)
    g.decl("toEdge", g.binop(SUB, -1000, 250, g.use("q", -1150, 200), half), -850, 250, C_CO)
    d_edge = g.binop(E.MaterialExpressionDotProduct, -700, 250, g.use("toEdge", -850, 200), g.use("toEdge", -850, 300))
    near = g.unary(E.MaterialExpressionSquareRoot, -550, 100, g.binop(MIN, -700, 100, d_cusp, d_edge))
    side = g.unary(E.MaterialExpressionSign, -700, 450, g.binop(SUB, -850, 450, g.use("hx", -1000, 420),
                                                                  g.use("hy", -1000, 500)))
    g.decl("dLo", g.binop(MUL, -400, 200, near, side), -250, 200, C_SC)

    # ---- sd = lerp(dLo, dUp, saturate(floor(sum))) / d = sd * s ----
    sel = g.unary(SAT, -400, 500, g.unary(FLOOR, -550, 500, g.use("sum", -700, 560)))
    sd = g.lerp(-100, 300, g.use("dLo", -250, 260), g.use("dUp", -250, 340), sel)
    g.decl("d", g.binop(MUL, 100, 300, sd, g.use("s", -50, 420)), 250, 300, C_FX)
    g.comment("sdHeart(q) (Inigo Quilez, exact): upper lobes = circle of radius sqrt(2)/4 at (0.25, 0.75); lower part = "
              "distance to the cusp (0, 1) or to the edge x = y, signed by sign(q.x - q.y); the branch is picked "
              "with saturate(floor(sum)) instead of an If / d = sd * s = distance in screen units (outside > 0)",
              -1360, -560, 1750, 1160, C_FX)

    # ---- mask = smoothstep(-w P, w (1 - P), d), w = max(2px, Smoothness) ----
    g.decl("w", g.binop(MAX, -250, 900, g.binop(MUL, -400, 900, g.use("px", -550, 900), 2.0), smooth_p), -100, 900, C_SC)
    lo = g.binop(MUL, 150, 850, g.binop(MUL, 0, 850, g.use("w", -100, 820), g.use("prog", -100, 880)), -1.0)
    hi = g.binop(MUL, 150, 1000, g.use("w", 0, 960), g.unary(E.MaterialExpressionOneMinus, 0, 1040, g.use("prog", -150, 1040)))
    mask = g.smoothstep(400, 900, lo, hi, g.use("d", 250, 1100))
    g.comment("mask = smoothstep(-w P, w (1 - P), d): the AA band slides from outside to inside, so P = 0 leaves the "
              "heart's inside at 0 and P = 1 covers every d >= 0 (the whole screen once s ~ 0)",
              -620, 780, 1250, 420, C_FX)

    g.finish(mask, 800, 900)
    return g.verify_and_save(["Progress", "Invert", "FadeColor", "Beat", "Smoothness"])


print("[TEST] RESULT: " + ("PASS" if build_heart_iris() else "FAIL"))
