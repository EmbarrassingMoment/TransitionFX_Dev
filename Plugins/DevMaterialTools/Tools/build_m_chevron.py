"""
M_Transition_Chevron を Named Reroute 注釈付きで構築する (in-place 再構築可)。

プラグインのコンテンツなので UE 5.5 のワークスペースで実行すること (CLAUDE.md "Plugin content is saved with UE 5.5")。
数式の原型は Saved/TransitionIdeas/transition_ideas_3.py (numpy プロトタイプ) の chevron (案 23)。

「>」形の矢印の帯が何本も連なって Angle の方向 (0 = 左から右) へ流れ込む。各帯は後ろ側の縁から先端側へ
塗られ、手前 (後ろ) の帯ほど早く始まる。

  dir    = (cos Angle, sin Angle), perp = (-sin Angle, cos Angle)    Angle は度 (360 で割って turn)
  x', y' = dot(p, dir), dot(p, perp)
  hx, hy = 画面の半分の長さ (dir 方向 / perp 方向) = 0.5 * (aspect |cos| + |sin|), 0.5 * (aspect |sin| + |cos|)
  c      = x' + hx + Slope * |y'|                                 矢印ごとに一定 (先端が dir 側を向く)
  cmax   = 2 hx + Slope * hy                                      c の最大値
  band   = floor(c / Pitch), fill = frac(c / Pitch)               帯の番号と帯の中の位置 (0 = 後ろの縁、1 = 先端側)
  L(k)   = saturate(P * (1 + Stagger) - Stagger * saturate(k * Pitch / cmax))   帯 k の進み具合
  w      = max(2px * sqrt(1 + Slope^2) / Pitch, Smoothness)       fill 単位のエッジ幅 (c の勾配は sqrt(1 + Slope^2))
  m(k, f) = smoothstep(f, f + w, L(k) * (1 + 2w) - w) * smoothstep(-w, 0, f)
           前側の縁は L に追従し、後ろの縁は帯の外へ w だけはみ出して AA される。L = 0 で 0、L = 1 で f <= 1 が 1
  mask   = max(m(band - 1, fill + 1), m(band, fill), m(band + 1, fill - 1))
           隣の帯も評価して、帯の境目 (fill の不連続) にも AA をかける
  出力   = lerp(SceneTexture.rgb, FadeColor, MF_ApplyInvert(mask, Invert)) -> EmissiveColor
  Progress = 0 で全帯 L = 0 → mask = 0、Progress = 1 で全帯 L = 1 → mask = 1。単調。
ルール: GLSL ローカル変数 = Named Reroute Declaration / 再利用 = Usage。

実行例 (UE 5.5 ワークスペース):
  UnrealEditor-Cmd.exe T55W.uproject -run=pythonscript ^
    -script="<abs>/Plugins/DevMaterialTools/Tools/build_m_chevron.py" -EnablePlugins=PythonScriptPlugin
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from tfx_material_graph import Graph, E, C_CO, C_FX, C_SC, C_UV  # noqa: E402

ADD = E.MaterialExpressionAdd
SUB = E.MaterialExpressionSubtract
MUL = E.MaterialExpressionMultiply
DIV = E.MaterialExpressionDivide
MAX = E.MaterialExpressionMax
SAT = E.MaterialExpressionSaturate
ABS = E.MaterialExpressionAbs
FLOOR = E.MaterialExpressionFloor
APPEND = E.MaterialExpressionAppendVector
DOT = E.MaterialExpressionDotProduct


def build_chevron():
    g = Graph("M_Transition_Chevron")
    g.screen_coords(-5200, -600, aspect=True, maxr=False)

    prog_p = g.sparam("Progress", 0.5, -5200, 3000)
    g.decl("prog", prog_p, -5050, 3000, C_SC)
    pitch_p = g.sparam("Pitch", 0.2, -5200, 1500)
    g.decl("pitch", pitch_p, -5050, 1500, C_SC)
    slope_p = g.sparam("Slope", 1.1, -5200, 1100)
    g.decl("slope", slope_p, -5050, 1100, C_SC)
    stagger_p = g.sparam("Stagger", 2.2, -5200, 3200)
    g.decl("stagger", stagger_p, -5050, 3200, C_SC)
    angle_p = g.sparam("Angle", 0.0, -5200, 200)
    smooth_p = g.sparam("Smoothness", 0.0, -5200, 2200)

    # ---- dir / perp from Angle (degrees -> turns) ----
    turn = g.binop(DIV, -5000, 200, angle_p, 360.0)
    g.decl("turn", turn, -4850, 200, C_SC)
    cos_t = g.expr(E.MaterialExpressionCosine, -4650, 150, period=1.0)
    g.connect(g.use("turn", -4750, 150), "", cos_t, "")
    sin_t = g.expr(E.MaterialExpressionSine, -4650, 300, period=1.0)
    g.connect(g.use("turn", -4750, 300), "", sin_t, "")
    g.decl("cs", cos_t, -4500, 150, C_SC)
    g.decl("sn", sin_t, -4500, 300, C_SC)
    g.decl("dir", g.binop(APPEND, -4200, 150, g.use("cs", -4350, 120), g.use("sn", -4350, 180)), -4050, 150, C_CO)
    neg_sn = g.binop(MUL, -4300, 330, g.use("sn", -4450, 330), -1.0)
    g.decl("perp", g.binop(APPEND, -4150, 330, neg_sn, g.use("cs", -4300, 400)), -4000, 330, C_CO)
    g.comment("dir = (cos, sin)(Angle / 360 turns): the arrows point and travel along dir (0 = left to right) / "
              "perp = dir rotated by 90 degrees", -5260, 80, 1400, 420, C_CO)

    # ---- hx / hy = half screen extent along dir / perp ----
    abs_c = g.unary(ABS, -4300, 650, g.use("cs", -4450, 650))
    abs_s = g.unary(ABS, -4300, 800, g.use("sn", -4450, 800))
    g.decl("absC", abs_c, -4150, 650, C_SC)
    g.decl("absS", abs_s, -4150, 800, C_SC)
    hx = g.binop(MUL, -3700, 650, g.binop(ADD, -3850, 650, g.binop(MUL, -4000, 620, g.use("aspect", -4150, 580),
                                                                     g.use("absC", -4150, 700)),
                                          g.use("absS", -4000, 720)), 0.5)
    hy = g.binop(MUL, -3700, 850, g.binop(ADD, -3850, 850, g.binop(MUL, -4000, 820, g.use("aspect", -4150, 900),
                                                                     g.use("absS", -4150, 960)),
                                          g.use("absC", -4000, 1000)), 0.5)
    g.decl("hx", hx, -3550, 650, C_SC)
    g.decl("hy", hy, -3550, 850, C_SC)
    g.comment("hx / hy = half of the screen measured along dir / perp: 0.5 (aspect |cos| + |sin|), "
              "0.5 (aspect |sin| + |cos|)", -4510, 550, 1080, 520, C_SC)

    # ---- c = x' + hx + Slope |y'| / cmax = 2 hx + Slope hy ----
    xr = g.binop(DOT, -3500, 0, g.use("p", -3650, -40), g.use("dir", -3650, 40))
    yr = g.binop(DOT, -3500, 250, g.use("p", -3650, 210), g.use("perp", -3650, 290))
    bend = g.binop(MUL, -3200, 250, g.use("slope", -3350, 330), g.unary(ABS, -3350, 250, yr))
    c = g.binop(ADD, -3050, 100, g.binop(ADD, -3200, 50, xr, g.use("hx", -3350, 120)), bend)
    g.decl("c", c, -2900, 100, C_CO)
    cmax = g.binop(ADD, -3050, 900, g.binop(MUL, -3200, 850, g.use("hx", -3350, 850), 2.0),
                   g.binop(MUL, -3200, 950, g.use("slope", -3350, 950), g.use("hy", -3350, 1020)))
    g.decl("cmax", cmax, -2900, 900, C_SC)
    g.comment("c = x' + hx + Slope |y'| is constant along each '>' (tip towards dir), 0 at the trailing screen edge / "
              "cmax = 2 hx + Slope hy = its largest value on screen", -3710, -100, 1000, 1180, C_CO)

    # ---- band = floor(c / Pitch) / fill = frac(c / Pitch) ----
    g.decl("bandPos", g.binop(DIV, -2700, 100, g.use("c", -2850, 60), g.use("pitch", -2850, 160)), -2550, 100, C_CO)
    g.decl("band", g.unary(FLOOR, -2400, 50, g.use("bandPos", -2550, 50)), -2250, 50, C_CO)
    g.decl("fill", g.binop(SUB, -2250, 200, g.use("bandPos", -2400, 170), g.use("band", -2400, 250)), -2100, 200, C_CO)
    g.comment("band = floor(c / Pitch) / fill = frac(c / Pitch): position inside the arrow band "
              "(0 = trailing edge, 1 = tip side)", -2910, -50, 940, 380, C_CO)

    # ---- w = max(2px sqrt(1 + Slope^2) / Pitch, Smoothness) ----
    grad = g.unary(E.MaterialExpressionSquareRoot, -2700, 1300,
                   g.binop(ADD, -2850, 1300, g.binop(MUL, -3000, 1300, g.use("slope", -3150, 1260),
                                                    g.use("slope", -3150, 1340)), 1.0))
    two_px = g.binop(MUL, -2700, 1150, g.use("px", -2850, 1150), 2.0)
    w_raw = g.binop(DIV, -2400, 1200, g.binop(MUL, -2550, 1200, two_px, grad), g.use("pitch", -2550, 1300))
    g.decl("w", g.binop(MAX, -2250, 1200, w_raw, smooth_p), -2100, 1200, C_SC)
    g.decl("wScale", g.binop(ADD, -1900, 1300, g.binop(MUL, -2050, 1300, g.use("w", -2200, 1300), 2.0), 1.0),
           -1750, 1300, C_SC)
    g.decl("wNeg", g.binop(MUL, -1900, 1450, g.use("w", -2050, 1450), -1.0), -1750, 1450, C_SC)
    g.comment("w = max(2px sqrt(1 + Slope^2) / Pitch, Smoothness): edge width in fill units (|grad c| = "
              "sqrt(1 + Slope^2)) / wScale = 1 + 2w / wNeg = -w", -3210, 1080, 1600, 520, C_SC)

    g.decl("S1", g.binop(ADD, -4900, 3200, g.use("stagger", -5050, 3260), 1.0), -4750, 3200, C_SC)
    g.decl("PS", g.binop(MUL, -4550, 3050, g.use("prog", -4700, 3000), g.use("S1", -4700, 3100)), -4400, 3050, C_SC)
    g.decl("zero", g.expr(E.MaterialExpressionConstant, -4550, 3300, r=0.0), -4400, 3300, C_SC)

    # ---- m(k, f) for the band before, the own band and the band after ----
    masks = []
    for i, (off, label) in enumerate(((-1.0, "Prev"), (0.0, "Own"), (1.0, "Next"))):
        y0 = 1900 + i * 650
        k = g.binop(ADD, -4100, y0, g.use("band", -4250, y0), off) if off else g.use("band", -4100, y0)
        delay = g.unary(SAT, -3500, y0, g.binop(DIV, -3650, y0, g.binop(MUL, -3800, y0, k, g.use("pitch", -3950, y0 + 80)),
                                                 g.use("cmax", -3800, y0 + 120)))
        lk = g.unary(SAT, -3050, y0, g.binop(SUB, -3200, y0, g.use("PS", -3350, y0 - 60),
                                             g.binop(MUL, -3350, y0 + 60, g.use("stagger", -3500, y0 + 120), delay)))
        lw = g.binop(SUB, -2750, y0, g.binop(MUL, -2900, y0, lk, g.use("wScale", -3050, y0 + 100)),
                     g.use("w", -2900, y0 + 120))
        fname = f"f{label}" if off else "fill"  # own band: fill itself
        if off:
            g.decl(fname, g.binop(SUB, -2750, y0 + 250, g.use("fill", -2900, y0 + 250), off), -2600, y0 + 250, C_CO)
        f_end = g.binop(ADD, -2300, y0 + 120, g.use(fname, -2450, y0 + 120), g.use("w", -2450, y0 + 180))
        front = g.smoothstep(-2100, y0, g.use(fname, -2300, y0 - 40), f_end, lw)
        back = g.smoothstep(-2100, y0 + 300, g.use("wNeg", -2300, y0 + 280), g.use("zero", -2300, y0 + 340),
                            g.use(fname, -2300, y0 + 400))
        g.decl(f"m{label}", g.binop(MUL, -1900, y0 + 150, front, back), -1750, y0 + 150, C_FX)
        masks.append(label)
    g.comment("L(k) = saturate(P (1 + Stagger) - Stagger saturate(k Pitch / cmax)): progress of band k "
              "(trailing bands start first) / m(k, f) = smoothstep(f, f + w, L (1 + 2w) - w) * smoothstep(-w, 0, f): "
              "filled from the trailing edge, the leading edge follows L and the trailing edge reaches w into the "
              "previous band; evaluated for band - 1 (f = fill + 1), band (fill) and band + 1 (fill - 1) so the "
              "band borders are antialiased too", -4300, 1780, 2700, 2050, C_FX)

    mask = g.binop(MAX, -1350, 2550, g.binop(MAX, -1500, 2450, g.use("mPrev", -1650, 2400), g.use("mOwn", -1650, 2500)),
                   g.use("mNext", -1500, 2650))
    g.finish(mask, -900, 2550)
    return g.verify_and_save(["Progress", "Invert", "FadeColor", "Pitch", "Slope", "Stagger", "Angle", "Smoothness"])


print("[TEST] RESULT: " + ("PASS" if build_chevron() else "FAIL"))
