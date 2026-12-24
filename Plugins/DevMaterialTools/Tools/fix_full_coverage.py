"""
画面を覆い切らないマスターを、グラフの該当箇所だけ直すスクリプト (v1.8.2)。

16:9 で問題のない値 (固定の半径など) はそのまま残し、足りない画面のときだけ値を大きくする。そのため 16:9 の見た目は
変わらない (SlidingDoor だけは最後の数画素が変わる)。

  Diamond      終点の半径が 1.5 固定で、2:1 より横長の画面の角に届かない
               → max(角までの |x|+|y| = (AspectRatio + 1) / 2, 1.5)
  Triangle     セルの距離が 1 までしか想定されていない → 想定する距離 Reach = max(AspectRatio * 9/16, 1) を画面幅に合わせ、
               それより遠いセルは Reach として扱う (Grid の値によって角のセルが残ることもなくなる)
  Split        終点の半幅が 1.3 固定で、横長の画面の角に届かない → max(中心から角までの距離, 1.3)
  SlidingDoor  扉の終点が Smoothness の半分手前で、中央に薄い線が残る → 終点を -0.5 * Smoothness から -Smoothness へ
  Spiral       終点が 画面幅 / 2 * Density + AspectRatio で、角の値 (中心から角までの距離 * Density + 1) に届かない
               画面比・Density がある → その 2 つの大きい方。始点も 0 から -Smoothness にして、Progress = 0 で中央の画素が
               残らないようにする (Reverse + Invert はこの状態で画面を覆い続ける)

ウィジェット版 (M_Widget_*) は最終段以外が同じグラフなので、同じ修正をする。適用済みのマスターは何もしない。
プラグインのコンテンツを保存するので UE 5.5 のワークスペースで実行し、MaterialToolbox の自動整理をかけてからコピーバックする。
"""
import json
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from tfx_material_graph import C_SC, C_UV, E, MAT_DIR, MF_ASPECT_PATH, MF_MAXR_PATH, dmt, lib, mel  # noqa: E402

OUT_DIR = os.path.join(unreal.Paths.project_saved_dir(), "DevMaterialTools")
OUT_FILE = os.path.join(OUT_DIR, "fix_full_coverage.result.json")


class Patch:
    """既存マスターのグラフを部分的に書き換えるヘルパー。接続に失敗したら例外で止める (保存しない)。"""

    def __init__(self, path):
        self.path = path
        self.mat = lib.load_asset(path)
        assert self.mat, f"could not load {path}"

    def exprs(self, cls):
        return [e for e in dmt.get_material_expressions(self.mat) if isinstance(e, cls)]

    def decl_or_none(self, name):
        found = [d for d in self.exprs(E.MaterialExpressionNamedRerouteDeclaration)
                 if str(d.get_editor_property("name")) == name]
        assert len(found) <= 1, f"{self.path}: {len(found)} declarations named {name}"
        return found[0] if found else None

    def decl(self, name):
        d = self.decl_or_none(name)
        assert d, f"{self.path}: no declaration {name}"
        return d

    def source(self, expr, pin="", cls=None):
        """pin (既定 = 最初の入力) に繋がっている式。cls を渡すとクラスも確かめる。"""
        names = [str(n) for n in mel.get_material_expression_input_names(expr)]
        src = list(mel.get_inputs_for_material_expression(self.mat, expr))[names.index(pin) if pin else 0]
        assert cls is None or isinstance(src, cls), f"{self.path}: unexpected {src} -> {expr.get_name()}.{pin}"
        return src

    def function_call(self, path):
        calls = [c for c in self.exprs(E.MaterialExpressionMaterialFunctionCall)
                 if c.get_editor_property("material_function").get_path_name().split(".")[0] == path]
        assert len(calls) == 1, f"{self.path}: {len(calls)} calls of {path}"
        return calls[0]

    def expr(self, cls, near, dx=0, dy=0, **props):
        """near の位置から (dx, dy) ずらして作る。仮の位置で、最後は MaterialToolbox が並べ直す。"""
        e = mel.create_material_expression(self.mat, cls,
                                           near.get_editor_property("material_expression_editor_x") + dx,
                                           near.get_editor_property("material_expression_editor_y") + dy)
        for k, v in props.items():
            e.set_editor_property(k, v)
        return e

    def connect(self, frm, out_name, to, in_name):
        assert mel.connect_material_expressions(frm, out_name, to, in_name), \
            f"{self.path}: could not connect {frm.get_name()}.{out_name} -> {to.get_name()}.{in_name}"

    def binop(self, cls, near, a, b, dx=0, dy=0, **props):
        """2 入力ノード。数値の b は const_b に入れる。"""
        e = self.expr(cls, near, dx, dy, **props)
        self.connect(a, "", e, "A")
        if isinstance(b, (int, float)):
            e.set_editor_property("const_b", float(b))
        else:
            self.connect(b, "", e, "B")
        return e

    def declare(self, name, src, near, color, out="", dx=0, dy=0):
        assert self.decl_or_none(name) is None, f"{self.path}: {name} is already declared"
        d = self.expr(E.MaterialExpressionNamedRerouteDeclaration, near, dx, dy, name=name, node_color=color)
        self.connect(src, out, d, "")
        return d

    def use(self, d, near, dx=0, dy=0):
        u = dmt.create_named_reroute_usage(self.mat, d, near.get_editor_property("material_expression_editor_x") + dx,
                                           near.get_editor_property("material_expression_editor_y") + dy)
        assert u, f"{self.path}: could not create a usage"
        return u

    def declare_max_radius(self, near):
        """中心から画面の角までの距離 (高さ = 1)。"""
        call = self.expr(E.MaterialExpressionMaterialFunctionCall, near, -500, -250,
                         material_function=lib.load_asset(MF_MAXR_PATH))
        return self.declare("MaxScreenRadius", call, near, C_UV, out="Result", dx=-250, dy=-250)

    def declare_aspect(self, near):
        return self.declare("AspectRatio", self.function_call(MF_ASPECT_PATH), near, C_UV, out="AspectRatio",
                            dx=-250, dy=-250)


def fix_diamond(p):
    add = p.source(p.decl("MaxRadius"), cls=E.MaterialExpressionAdd)
    if p.source(add, "A") is not None:
        return False
    assert add.get_editor_property("const_a") == 1.5
    aspect = p.declare_aspect(add)
    plus = p.binop(E.MaterialExpressionAdd, add, p.use(aspect, add, -800, -120), 1.0, -650, -120)
    half = p.binop(E.MaterialExpressionMultiply, add, plus, 0.5, -500, -120)
    corner = p.declare("CornerDistance", half, add, C_SC, dx=-350, dy=-120)
    radius = p.binop(E.MaterialExpressionMax, add, p.use(corner, add, -250, 0), 1.5, -120, 0,
                     desc="Reaches the corners of screens wider than 2:1 as well")
    p.connect(radius, "", add, "A")
    return True


def fix_triangle(p):
    if p.decl_or_none("Reach"):
        return False
    distance = p.decl("CellDistance")
    length = p.source(distance, cls=E.MaterialExpressionLength)
    subtract = p.source(p.source(p.decl("CellAlpha"), cls=E.MaterialExpressionSaturate), cls=E.MaterialExpressionSubtract)
    speed = p.source(subtract, "A", E.MaterialExpressionMultiply)
    assert p.source(speed, "B") is None and speed.get_editor_property("const_b") == 2.0
    aspect = p.declare_aspect(speed)
    scaled = p.binop(E.MaterialExpressionMultiply, speed, p.use(aspect, speed, -700, 150), 9.0 / 16.0, -550, 150)
    widest = p.binop(E.MaterialExpressionMax, speed, scaled, 1.0, -400, 150,
                     desc="Distance of the farthest cells: 1 up to 16:9, more on wider screens")
    reach = p.declare("Reach", widest, speed, C_SC, dx=-250, dy=150)
    p.connect(p.binop(E.MaterialExpressionAdd, speed, p.use(reach, speed, -250, 60), 1.0, -120, 60), "", speed, "B")
    p.connect(p.binop(E.MaterialExpressionMin, distance, length, p.use(reach, distance, -120, 80), -60, 0), "", distance, "")
    return True


def fix_split(p):
    lerp = p.source(p.decl("Size"), cls=E.MaterialExpressionLinearInterpolate)
    if p.source(lerp, "B") is not None:
        return False
    end = lerp.get_editor_property("const_b")
    assert abs(end - 1.3) < 1e-5
    radius = p.declare_max_radius(lerp)
    p.connect(p.binop(E.MaterialExpressionMax, lerp, p.use(radius, lerp, -300, 60), 1.3, -150, 60,
                      desc="Reaches the corners of very wide screens as well, at any Angle"), "", lerp, "B")
    return True


def fix_sliding_door(p):
    lerp = p.source(p.decl("DoorEdge"), cls=E.MaterialExpressionLinearInterpolate)
    end = p.source(lerp, "B", E.MaterialExpressionMultiply)
    if end.get_editor_property("const_b") == -1.0:
        return False
    assert end.get_editor_property("const_b") == -0.5
    end.set_editor_property("const_b", -1.0)
    return True


def fix_spiral(p):
    max_val = p.decl("MaxVal")
    old = p.source(max_val)
    if isinstance(old, E.MaterialExpressionMax):
        return False
    density = p.source(p.source(old, "A", E.MaterialExpressionMultiply), "B", E.MaterialExpressionScalarParameter)
    assert str(density.get_editor_property("parameter_name")) == "Density"
    radius = p.declare_max_radius(max_val)
    turns = p.binop(E.MaterialExpressionMultiply, max_val, p.use(radius, max_val, -500, 150), density, -350, 150)
    corner = p.declare("CornerGradient", p.binop(E.MaterialExpressionAdd, max_val, turns, 1.0, -200, 150), max_val, C_SC,
                       dx=-50, dy=150)
    p.connect(p.binop(E.MaterialExpressionMax, max_val, old, p.use(corner, max_val, -200, 60), -80, 0,
                      desc="Reaches the end of the spiral at any aspect ratio and Density"), "", max_val, "")

    lerp = p.source(p.decl("CurrentThreshold"), cls=E.MaterialExpressionLinearInterpolate)
    assert p.source(lerp, "A") is None and lerp.get_editor_property("const_a") == 0.0
    soft = [e for e in p.exprs(E.MaterialExpressionScalarParameter) if str(e.get_editor_property("parameter_name")) == "Smoothness"]
    assert len(soft) == 1, f"{p.path}: {len(soft)} Smoothness parameters"
    negative = p.declare("NegSmoothness", p.binop(E.MaterialExpressionMultiply, lerp, soft[0], -1.0, -350, -150), lerp, C_SC,
                         dx=-200, dy=-150)
    p.connect(p.use(negative, lerp, -200, -60), "", lerp, "A")
    return True


TARGETS = [
    (f"{MAT_DIR}/M_Transition_Diamond", fix_diamond),
    (f"{MAT_DIR}/Widget/M_Widget_Diamond", fix_diamond),
    (f"{MAT_DIR}/M_Transition_Triangle", fix_triangle),
    (f"{MAT_DIR}/M_Transition_Split", fix_split),
    (f"{MAT_DIR}/Widget/M_Widget_Split", fix_split),
    (f"{MAT_DIR}/M_Transition_SlidingDoor", fix_sliding_door),
    (f"{MAT_DIR}/Widget/M_Widget_SlidingDoor", fix_sliding_door),
    (f"{MAT_DIR}/M_Transition_Spiral", fix_spiral),
]


def main():
    summary, notes = {}, {}
    for path, fix in TARGETS:
        name = path.split("/")[-1]
        try:
            p = Patch(path)
            params = sorted(str(n) for n in mel.get_scalar_parameter_names(p.mat))
            if not fix(p):
                summary[name], notes[name] = "PASS", "already fixed"
                continue
            mel.recompile_material(p.mat)
            ok = sorted(str(n) for n in mel.get_scalar_parameter_names(p.mat)) == params and lib.save_asset(path)
            summary[name], notes[name] = "PASS" if ok else "FAIL", "fixed"
        except Exception as ex:  # 他のマスターは続ける。失敗したものは保存されない
            summary[name], notes[name] = "FAIL", repr(ex)
        print(f"[TEST] {name}: {notes[name]} {'OK' if summary[name] == 'PASS' else 'NG'}")
    os.makedirs(OUT_DIR, exist_ok=True)
    with open(OUT_FILE, "w", encoding="utf-8") as f:
        json.dump({"result": "PASS" if all(v == "PASS" for v in summary.values()) else "FAIL",
                   "summary": summary, "notes": notes}, f, indent=1, ensure_ascii=False)


main()
