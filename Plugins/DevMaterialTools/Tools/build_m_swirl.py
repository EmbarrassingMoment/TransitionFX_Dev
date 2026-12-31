"""
M_Transition_Swirl を Named Reroute 注釈付きで構築する (in-place 再構築可)。

プラグインのコンテンツなので UE 5.5 のワークスペースで実行すること (CLAUDE.md "Plugin content is saved with UE 5.5")。
数式の原型は Saved/TransitionIdeas/transition_ideas_3.py (numpy プロトタイプ) の swirl (案 28)。

画面がねじれながら中心の渦へ吸い込まれ (カメラが渦へ飛び込むように拡大)、中央に暗い穴が広がって覆う。
シーンを読み直す (SceneTexture の UVs を繋ぐ) 歪み系なので、Pixelate と同じく PostProcess 専用で
ウィジェットレイヤー版は作れない (build_widget_material.py が断る)。

  P      = Progress
  Pw     = MF_ApplyInvert(P, Invert) = |Invert - P|              歪みの進行度。Invert = 1 なら 1 - P
  e      = Pw^2                                                  ねじれと拡大は後半ほど強い
  rn     = length(p) / maxR                                      0 = 中心、1 = 画面の角
  a      = Twist * e * (1 - saturate(rn))^2                      回転量 (turn)。中心ほど強く、角では 0
  p'     = rotate(p, -a) * (1 - Dive * e)                        (x cos a + y sin a, -x sin a + y cos a)
                                                                 拡大 (Dive) なので読む位置は画面の内側に収まる
  uv'    = (p'.x / aspect + 0.5, p'.y + 0.5)                     p から TexCoord に戻した読み取り位置
  scene  = SceneTexture(PostProcessInput0, UVs = uv')
  fade   = smoothstep(FadeStart, 1, P)                           最後に全体を FadeColor へ
  w      = max(2px / maxR, Smoothness)                           rn 単位のエッジ幅
  hole   = smoothstep(Hole * P^3, Hole * P^3 - w, rn)            中央の穴 (Hole > 1 なら P = 1 で画面を覆う)
  mask   = max(fade, hole)
  出力   = lerp(scene.rgb, FadeColor, MF_ApplyInvert(mask, Invert)) -> EmissiveColor
  Progress = 0 で a = 0・拡大なし・mask = 0 (元の画面そのもの)、Progress = 1 で fade = 1 → mask = 1。
  Invert = 1 では mask が反転して Progress = 1 で画面が全部見えるので、そこで歪みが残らないよう
  歪みは 1 - P で進める (Pixelate も Invert でピクセルの大きさを逆に進める)。1.8.0 は P のままで、
  Forward + Invert の最後に最大のねじれから元の画面へ一瞬で切り替わっていた (Reverse + Invert では最初)。
  Invert = 0 の出力は 1.8.0 と同じ。
ルール: GLSL ローカル変数 = Named Reroute Declaration / 再利用 = Usage。

実行例 (UE 5.5 ワークスペース):
  UnrealEditor-Cmd.exe T55W.uproject -run=pythonscript ^
    -script="<abs>/Plugins/DevMaterialTools/Tools/build_m_swirl.py" -EnablePlugins=PythonScriptPlugin
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from tfx_material_graph import Graph, E, C_CO, C_FX, C_SC, C_UV, fn_inv  # noqa: E402

ADD = E.MaterialExpressionAdd
SUB = E.MaterialExpressionSubtract
MUL = E.MaterialExpressionMultiply
DIV = E.MaterialExpressionDivide
MAX = E.MaterialExpressionMax
SAT = E.MaterialExpressionSaturate
APPEND = E.MaterialExpressionAppendVector


def build_swirl():
    g = Graph("M_Transition_Swirl")
    g.screen_coords(-4600, -600, aspect=True)

    prog_p = g.sparam("Progress", 0.5, -4600, 300)
    g.decl("prog", prog_p, -4450, 300, C_SC)
    twist_p = g.sparam("Twist", 1.11, -4600, 900)
    dive_p = g.sparam("Dive", 0.45, -4600, 1500)
    hole_p = g.sparam("Hole", 1.15, -4600, 2300)
    fade_p = g.sparam("FadeStart", 0.55, -4600, 2900)
    smooth_p = g.sparam("Smoothness", 0.0, -4600, 2600)

    # ---- Pw = ApplyInvert(P, Invert) / e = Pw^2 / rn = length(p) / maxR ----
    # A second Invert node: the shared final stage (finish) wires its own straight into the mask's MF_ApplyInvert.
    inv_w = g.sparam("Invert", 0.0, -4600, 600)
    warp_prog = g.call(fn_inv, -4400, 520, Mask=g.use("prog", -4600, 520), Invert=inv_w)
    g.decl("progWarp", warp_prog, -4150, 520, C_SC)
    g.decl("e", g.binop(MUL, -4300, 400, g.use("progWarp", -4450, 380), g.use("progWarp", -4450, 440)),
           -4150, 400, C_SC)
    rn = g.binop(DIV, -4250, 150, g.unary(E.MaterialExpressionLength, -4400, 100, g.use("p", -4550, 100)),
                 g.use("maxR", -4400, 200))
    g.decl("rn", rn, -4100, 150, C_CO)
    g.comment("Pw = ApplyInvert(P) = |Invert - P|: with Invert the screen is fully revealed at P = 1, so the warp "
              "runs on 1 - P and is gone there / e = Pw^2: twist and dive grow late / "
              "rn = length(p) / maxR (0 = centre, 1 = screen corner)", -4660, 50, 700, 700, C_SC)

    # ---- a = Twist * e * (1 - saturate(rn))^2 ----
    falloff = g.unary(E.MaterialExpressionOneMinus, -3800, 800, g.unary(SAT, -3950, 800, g.use("rn", -4100, 800)))
    fall2 = g.expr(E.MaterialExpressionPower, -3650, 800, const_exponent=2.0)
    g.connect(falloff, "", fall2, "Base")
    a = g.binop(MUL, -3350, 850, g.binop(MUL, -3500, 900, twist_p, g.use("e", -3650, 950)), fall2)
    g.decl("a", a, -3200, 850, C_SC)
    cos_a = g.expr(E.MaterialExpressionCosine, -3000, 800, period=1.0)
    g.connect(g.use("a", -3100, 800), "", cos_a, "")
    sin_a = g.expr(E.MaterialExpressionSine, -3000, 950, period=1.0)
    g.connect(g.use("a", -3100, 950), "", sin_a, "")
    g.decl("cs", cos_a, -2850, 800, C_SC)
    g.decl("sn", sin_a, -2850, 950, C_SC)
    g.comment("a = Twist e (1 - saturate(rn))^2 turns: strongest at the centre, 0 at the corners / cs, sn = cos, sin(a)",
              -4010, 700, 1300, 380, C_SC)

    # ---- p' = rotate(p, -a) * (1 - Dive e) ----
    g.decl("x", g.channel(-2700, 0, g.use("p", -2850, 0), "r"), -2550, 0, C_UV)
    g.decl("y", g.channel(-2700, 200, g.use("p", -2850, 200), "g"), -2550, 200, C_UV)
    rx = g.binop(ADD, -2100, 100, g.binop(MUL, -2250, 50, g.use("x", -2400, 20), g.use("cs", -2400, 80)),
                 g.binop(MUL, -2250, 150, g.use("y", -2400, 140), g.use("sn", -2400, 200)))
    ry = g.binop(SUB, -2100, 400, g.binop(MUL, -2250, 350, g.use("y", -2400, 320), g.use("cs", -2400, 380)),
                 g.binop(MUL, -2250, 450, g.use("x", -2400, 440), g.use("sn", -2400, 500)))
    zoom = g.binop(SUB, -2100, 650, 1.0, g.binop(MUL, -2250, 650, dive_p, g.use("e", -2400, 700)))
    warped = g.binop(MUL, -1800, 300, g.binop(APPEND, -1950, 250, rx, ry), zoom)
    g.decl("pWarp", warped, -1650, 300, C_UV)
    g.comment("p' = rotate(p, -a) * (1 - Dive e): the picture spins into the centre while the camera dives in "
              "(zooming in keeps every sample on screen)", -2910, -100, 1400, 880, C_UV)

    # ---- uv' = (p'.x / aspect, p'.y) + 0.5 ----
    one = g.expr(E.MaterialExpressionConstant, -1650, 550, r=1.0)
    scale = g.binop(APPEND, -1500, 500, g.use("aspect", -1650, 450), one)
    uv = g.binop(ADD, -1200, 350, g.binop(DIV, -1350, 350, g.use("pWarp", -1500, 330), scale), 0.5)
    g.decl("uvWarp", uv, -1050, 350, C_UV)
    g.comment("uv' = p' / (aspect, 1) + 0.5: back to TexCoord space for SceneTexture's UVs (same space as Pixelate)",
              -1710, 230, 830, 420, C_UV)

    # ---- mask = max(smoothstep(FadeStart, 1, P), smoothstep(Hole P^3, Hole P^3 - w, rn)) ----
    one_b = g.expr(E.MaterialExpressionConstant, -3800, 3000, r=1.0)
    fade = g.smoothstep(-3550, 2950, fade_p, one_b, g.use("prog", -3800, 3100))
    p3 = g.expr(E.MaterialExpressionPower, -4100, 2350, const_exponent=3.0)
    g.connect(g.use("prog", -4250, 2350), "", p3, "Base")
    g.decl("holeR", g.binop(MUL, -3950, 2300, hole_p, p3), -3800, 2300, C_FX)
    w = g.binop(MAX, -3950, 2600, g.binop(DIV, -4100, 2600, g.binop(MUL, -4250, 2600, g.use("px", -4400, 2600), 2.0),
                                          g.use("maxR", -4250, 2700)), smooth_p)
    inner = g.binop(SUB, -3650, 2500, g.use("holeR", -3800, 2450), w)
    hole = g.smoothstep(-3450, 2350, g.use("holeR", -3650, 2350), inner, g.use("rn", -3650, 2650))
    mask = g.binop(MAX, -3100, 2650, hole, fade)
    g.comment("hole = smoothstep(Hole P^3, Hole P^3 - w, rn), w = max(2px / maxR, Smoothness): the dark eye of the "
              "vortex / fade = smoothstep(FadeStart, 1, P) / mask = max(hole, fade)", -4660, 2200, 1700, 1000, C_FX)

    g.finish(mask, -2600, 2650, scene_uv=g.use("uvWarp", -2800, 2150))
    return g.verify_and_save(["Progress", "Invert", "FadeColor", "Twist", "Dive", "Hole", "FadeStart", "Smoothness"])


print("[TEST] RESULT: " + ("PASS" if build_swirl() else "FAIL"))
