"""
M_Transition_Equalizer を Named Reroute 注釈付きで構築する (in-place 再構築可)。

プラグインのコンテンツなので UE 5.5 のワークスペースで実行すること (CLAUDE.md "Plugin content is saved with UE 5.5")。
数式の原型は Saved/TransitionIdeas/transition_ideas_2.py (numpy プロトタイプ) の equalizer (案 17)。

画面を Bars 本の縦バーと Segments 段の LED セグメントに分け、各バーが自分のリズムで跳ねながら
全体のレベルが Progress に沿って上がり、最後に隙間が閉じて画面を覆う。バーが上下するので、
一度覆われたピクセルが戻ることがある (しきい値マップでは表せない。Reverse / Invert は正しく動く)。

  bars, segs = max(round(Bars), 1), max(round(Segments), 1)
  cell  = (uv.x * bars, (1 - uv.y) * segs)        バー / セグメント座標 (y は下から)
  idx   = floor(cell)                             (col, seg)
  hash(n) = frac(2 q^2), q = f * (f + 33.33), f = frac(n * 0.1031)
                                                  Dave Hoskins の sin を使わないハッシュ。frac / 積 / 和だけなので
                                                  float32 でも CPU (numpy) と同じ値になる
  freq  = Tempo * (0.625 + 0.75 * hash(col + 1.7)) バーごとの跳ねる回数 (トランジション全体で。平均 Tempo)
  phase = hash(col + 9.3)
  env   = 4 * Progress * (1 - Progress)           跳ねの大きさ。両端でちょうど 0 (sin(pi P) だと P = 1 で
                                                  わずかに 0 にならず、最上段が点かないことがある)
  level = saturate(Progress + Bounce * env * sin(2 pi (freq * Progress + phase)))
  lit   = saturate(floor(level * segs + 0.001) - seg)   このセグメントが点灯しているか (0 / 1)
  close = smoothstep(CloseStart, 1, Progress)    隙間が閉じる度合い
  half  = 1 - (BarGap, SegmentGap) * (1 - close)  点灯部の半幅 (セル単位、1 = セルの端)
  size  = |frac(cell) - 0.5| * 2                  セル中心からの距離 (軸ごと、1 = セルの端)
  w     = |(ddx(cell.x), ddy(cell.y))| * 4        軸ごとの 2px (size 単位)
  edge  = half + w * (0.5 + 0.5 * close)          開いている間は smoothstep の中点がちょうど half、
                                                  閉じきると (half = 1) 端を w だけ越える
  mask  = lit * smoothstep(edge, edge - w, size) の x 成分 * y 成分
  出力  = lerp(SceneTexture.rgb, FadeColor, MF_ApplyInvert(mask, Invert)) -> EmissiveColor
  Progress = 0 で level = 0 → mask = 0、Progress = 1 で level = 1 かつ隙間 0 → mask = 1。
ルール: GLSL ローカル変数 = Named Reroute Declaration / 再利用 = Usage。

実行例 (UE 5.5 ワークスペース):
  UnrealEditor-Cmd.exe T55W.uproject -run=pythonscript ^
    -script="<abs>/Plugins/DevMaterialTools/Tools/build_m_equalizer.py" -EnablePlugins=PythonScriptPlugin
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from tfx_material_graph import Graph, E, C_CO, C_FX, C_SC, C_UV  # noqa: E402

ADD = E.MaterialExpressionAdd
SUB = E.MaterialExpressionSubtract
MUL = E.MaterialExpressionMultiply
MAX = E.MaterialExpressionMax
SAT = E.MaterialExpressionSaturate
ABS = E.MaterialExpressionAbs
FRAC = E.MaterialExpressionFrac
FLOOR = E.MaterialExpressionFloor


def hash11(g, x, y, n, name):
    """frac(2 q^2), q = f * (f + 33.33), f = frac(n * 0.1031)。f と q は <name>F / <name>Q で宣言する。"""
    g.decl(f"{name}F", g.unary(FRAC, x + 150, y, g.binop(MUL, x, y, n, 0.1031)), x + 300, y, C_SC)
    plus = g.binop(ADD, x + 600, y + 60, g.use(f"{name}F", x + 450, y + 60), 33.33)
    g.decl(f"{name}Q", g.binop(MUL, x + 750, y, g.use(f"{name}F", x + 600, y - 40), plus), x + 900, y, C_SC)
    twice = g.binop(ADD, x + 1200, y + 60, g.use(f"{name}Q", x + 1050, y + 30), g.use(f"{name}Q", x + 1050, y + 100))
    return g.unary(FRAC, x + 1500, y, g.binop(MUL, x + 1350, y, g.use(f"{name}Q", x + 1200, y - 40), twice))


def build_equalizer():
    g = Graph("M_Transition_Equalizer")

    # ---- grid = (bars, segs) ----
    bars_p = g.sparam("Bars", 18.0, -4400, 0)
    segs_p = g.sparam("Segments", 14.0, -4400, 180)
    g.decl("bars", g.binop(MAX, -4050, 0, g.unary(E.MaterialExpressionRound, -4200, 0, bars_p), 1.0),
           -3900, 0, C_CO)
    g.decl("segs", g.binop(MAX, -4050, 180, g.unary(E.MaterialExpressionRound, -4200, 180, segs_p), 1.0),
           -3900, 180, C_CO)
    g.comment("bars / segs = max(round(Bars / Segments), 1): vertical bars and LED segments per bar",
              -4470, -100, 900, 420, C_CO)

    # ---- cell = (uv.x * bars, (1 - uv.y) * segs) / idx = floor(cell) ----
    tc = g.expr(E.MaterialExpressionTextureCoordinate, -4400, 500)
    g.decl("uv", tc, -4250, 500, C_UV)
    cx = g.binop(MUL, -3900, 460, g.channel(-4050, 460, g.use("uv", -4200, 460), "r"), g.use("bars", -4050, 380))
    up = g.unary(E.MaterialExpressionOneMinus, -3950, 600, g.channel(-4050, 600, g.use("uv", -4200, 600), "g"))
    cy = g.binop(MUL, -3800, 600, up, g.use("segs", -3950, 700))
    g.decl("cell", g.binop(E.MaterialExpressionAppendVector, -3650, 520, cx, cy), -3500, 520, C_CO)
    g.decl("idx", g.unary(FLOOR, -3300, 520, g.use("cell", -3450, 520)), -3150, 520, C_CO)
    g.decl("column", g.channel(-2900, 460, g.use("idx", -3050, 460), "r"), -2750, 460, C_CO)
    g.decl("seg", g.channel(-2900, 600, g.use("idx", -3050, 600), "g"), -2750, 600, C_CO)
    g.comment("cell = (uv.x * bars, (1 - uv.y) * segs): bar / segment coordinates, y counted from the bottom / "
              "idx = floor(cell) = (column, seg)", -4470, 380, 1900, 420, C_UV)

    # ---- freq = Tempo * (0.625 + 0.75 * hash(col + 1.7)) / phase = hash(col + 9.3) ----
    h_freq = hash11(g, -4250, 1000, g.binop(ADD, -4400, 1000, g.use("column", -4550, 1000), 1.7), "hashFreq")
    tempo_p = g.sparam("Tempo", 4.0, -3450, 1120)
    spread = g.binop(ADD, -3300, 1000, g.binop(MUL, -3450, 1000, h_freq, 0.75), 0.625)
    g.decl("freq", g.binop(MUL, -3150, 1050, spread, tempo_p), -3000, 1050, C_SC)
    h_phase = hash11(g, -4250, 1300, g.binop(ADD, -4400, 1300, g.use("column", -4550, 1300), 9.3), "hashPhase")
    g.decl("phase", h_phase, -3300, 1300, C_SC)
    g.comment("per-bar rhythm: freq = Tempo * (0.625 + 0.75 * hash(column + 1.7)) bounces over the transition, "
              "phase = hash(column + 9.3); hash(n) = frac(2q^2), q = f(f + 33.33), f = frac(0.1031 n) "
              "(no sin: same values in float32 on every GPU)", -4620, 880, 1800, 560, C_SC)

    # ---- level = saturate(P + Bounce * 4P(1 - P) * sin(2 pi (freq * P + phase))) ----
    prog_p = g.sparam("Progress", 0.5, -2700, 1000)
    g.decl("P", prog_p, -2550, 1000, C_SC)
    one_minus = g.unary(E.MaterialExpressionOneMinus, -2300, 1150, g.use("P", -2400, 1150))
    env = g.binop(MUL, -2000, 1100, g.binop(MUL, -2150, 1100, g.use("P", -2300, 1060), one_minus), 4.0)
    beat = g.binop(ADD, -2000, 1300, g.binop(MUL, -2150, 1300, g.use("freq", -2300, 1260), g.use("P", -2300, 1340)),
                   g.use("phase", -2150, 1400))
    wave = g.expr(E.MaterialExpressionSine, -1850, 1300, period=1.0)  # sin(2 pi x)
    g.connect(beat, "", wave, "")
    bounce_p = g.sparam("Bounce", 0.42, -1850, 1450)
    swing = g.binop(MUL, -1550, 1200, g.binop(MUL, -1700, 1200, env, wave), bounce_p)
    g.decl("level", g.unary(SAT, -1250, 1150, g.binop(ADD, -1400, 1150, g.use("P", -1550, 1100), swing)),
           -1100, 1150, C_SC)
    g.comment("level = saturate(P + Bounce * 4P(1 - P) * sin(2 pi (freq * P + phase))): the bar's height; "
              "4P(1 - P) is exactly 0 at both ends (sin(pi P) is not at P = 1 in float32)",
              -2760, 900, 1800, 640, C_SC)

    # ---- lit = saturate(floor(level * segs + 0.001) - seg) ----
    steps = g.binop(ADD, -950, 1700, g.binop(MUL, -1100, 1700, g.use("level", -1250, 1660),
                                            g.use("segs", -1250, 1750)), 0.001)
    lit_n = g.binop(SUB, -650, 1700, g.unary(FLOOR, -800, 1700, steps), g.use("seg", -800, 1800))
    g.decl("lit", g.unary(SAT, -500, 1700, lit_n), -350, 1700, C_FX)
    g.comment("lit = saturate(floor(level * segs + 0.001) - seg): whole LED segments switch on (0 or 1)",
              -1310, 1600, 1150, 330, C_FX)

    # ---- close = smoothstep(CloseStart, 1, P) / half = 1 - (BarGap, SegmentGap) * (1 - close) ----
    close_start_p = g.sparam("CloseStart", 0.82, -2700, 1800)
    one = g.expr(E.MaterialExpressionConstant, -2700, 1950, r=1.0)
    g.decl("close", g.smoothstep(-2500, 1850, close_start_p, one, g.use("P", -2700, 2050)), -2300, 1850, C_SC)
    bar_gap_p = g.sparam("BarGap", 0.26, -2700, 2250)
    seg_gap_p = g.sparam("SegmentGap", 0.28, -2700, 2400)
    gaps = g.binop(E.MaterialExpressionAppendVector, -2450, 2300, bar_gap_p, seg_gap_p)
    open_ = g.unary(E.MaterialExpressionOneMinus, -2300, 2450, g.use("close", -2450, 2450))
    g.decl("half", g.unary(E.MaterialExpressionOneMinus, -2000, 2350, g.binop(MUL, -2150, 2350, gaps, open_)),
           -1850, 2350, C_SC)
    g.comment("close = smoothstep(CloseStart, 1, P) / half = 1 - (BarGap, SegmentGap) * (1 - close): "
              "lit part's half size per axis (1 = the whole cell)", -2760, 1720, 1100, 860, C_SC)

    # ---- size = |frac(cell) - 0.5| * 2 / w = |(ddx(cell.x), ddy(cell.y))| * 4 ----
    centred = g.binop(SUB, -4050, 2900, g.unary(FRAC, -4200, 2900, g.use("cell", -4400, 2900)), 0.5)
    g.decl("size", g.binop(MUL, -3750, 2900, g.unary(ABS, -3900, 2900, centred), 2.0), -3600, 2900, C_CO)
    ddx = g.unary(E.MaterialExpressionDDX, -4050, 3100, g.channel(-4200, 3100, g.use("cell", -4400, 3100), "r"))
    ddy = g.unary(E.MaterialExpressionDDY, -4050, 3220, g.channel(-4200, 3220, g.use("cell", -4400, 3220), "g"))
    grad = g.unary(ABS, -3750, 3150, g.binop(E.MaterialExpressionAppendVector, -3900, 3150, ddx, ddy))
    g.decl("w", g.binop(MUL, -3600, 3150, grad, 4.0), -3450, 3150, C_SC)
    g.comment("size = distance from the cell centre per axis (1 = cell border) / w = 2 pixels per axis in size units",
              -4470, 2800, 1250, 560, C_CO)

    # ---- edge = half + w * (0.5 + 0.5 * close) / mask = lit * smoothstep(edge, edge - w, size).x * .y ----
    grow = g.binop(ADD, -1800, 3000, g.binop(MUL, -1950, 3000, g.use("close", -2100, 3000), 0.5), 0.5)
    reach = g.binop(MUL, -1650, 2950, g.use("w", -1800, 2900), grow)
    g.decl("edge", g.binop(ADD, -1500, 2900, g.use("half", -1650, 2860), reach), -1350, 2900, C_SC)
    inner = g.binop(SUB, -1100, 2970, g.use("edge", -1250, 2930), g.use("w", -1250, 3020))
    g.decl("axisMask", g.smoothstep(-900, 2900, g.use("edge", -1100, 2850), inner, g.use("size", -1100, 3100)),
           -700, 2900, C_FX)
    rect = g.binop(MUL, -350, 2900, g.channel(-500, 2850, g.use("axisMask", -650, 2850), "r"),
                   g.channel(-500, 2960, g.use("axisMask", -650, 2960), "g"))
    mask = g.binop(MUL, -200, 2900, rect, g.use("lit", -350, 3050))
    g.comment("edge = half + w * (0.5 + 0.5 * close): the antialiased edge is centred on half while the gaps "
              "are open, and passes the cell border by w once they are closed / "
              "mask = lit * smoothstep(edge, edge - w, size) in x times y (Min > Max: 1 inside the segment)",
              -1860, 2780, 1800, 500, C_FX)

    g.finish(mask, 200, 2900)
    return g.verify_and_save(["Progress", "Invert", "FadeColor", "Bars", "Segments", "Tempo", "Bounce",
                              "BarGap", "SegmentGap", "CloseStart"])


print("[TEST] RESULT: " + ("PASS" if build_equalizer() else "FAIL"))
