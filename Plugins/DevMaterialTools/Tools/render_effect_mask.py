"""
PostProcess マスターのマスク (Lerp.Alpha) を Progress ごとに PNG へ描画する (新エフェクトの検証と README 用 WebP)。

  1. M_Transition_<Effect> を /Game/__TfxTemp に複製する (保存しない。プラグインのアセットには触らない)
  2. EmissiveColor に繋がった Lerp の Alpha 供給元を EmissiveColor に直結し、Surface / Unlit / Opaque にする
  3. 動的マテリアルインスタンスで Progress (と TFX_PARAMS のスカラー) を設定し、
     draw_material_to_render_target → export_render_target で mask_<i>.png (0 = シーン、255 = FadeColor)

TFX_BACKDROP を指定すると、マスクではなくエフェクト全体を描く (frame_<i>.png): SceneTexture をその画像の
TextureSample に置き換え (UVs の配線はそのまま = Swirl などの歪みも再現される)、Emissive は Lerp のまま。
README のプレビューと、シーンを変形するエフェクトの検証に使う。テクスチャは /Game/__TfxTemp に取り込むだけで保存しない。

環境変数:
  TFX_EFFECT    エフェクト名 (例: Equalizer)。必須
  TFX_OUT_DIR   出力フォルダ。既定 <Saved>/DevMaterialTools/mask_<Effect>
  TFX_SIZE      WxH。既定 480x270 (README のプレビューと同じ)
  TFX_FRAMES    フレーム数 N (Progress = i / (N - 1))。既定 30。TFX_PROGRESS を指定するとそちらが優先
  TFX_PROGRESS  カンマ区切りの Progress 値
  TFX_PARAMS    スカラーパラメータの上書き。例: Invert=1,Bars=12
  TFX_BACKDROP  シーンの代わりに使う画像 (PNG のフルパス)。指定するとエフェクト全体を sRGB の frame_<i>.png に描く

UE 5.8 で -Rendering 付きで実行する (NullRHI では描画されない)。何も保存しない。
結果は Saved/DevMaterialTools/render_effect_mask.result.json (frames.json に Progress とファイル名の一覧)。
"""
import json
import os

import unreal

EFFECT = os.environ.get("TFX_EFFECT", "").strip()
assert EFFECT, "TFX_EFFECT is required"
SAVED = os.path.join(unreal.Paths.project_saved_dir(), "DevMaterialTools")
OUT_DIR = os.environ.get("TFX_OUT_DIR") or os.path.join(SAVED, f"mask_{EFFECT}")
W, H = (int(v) for v in os.environ.get("TFX_SIZE", "480x270").lower().split("x"))
if os.environ.get("TFX_PROGRESS"):
    PROGRESS = [float(v) for v in os.environ["TFX_PROGRESS"].split(",")]
else:
    n = int(os.environ.get("TFX_FRAMES", "30"))
    PROGRESS = [i / (n - 1) for i in range(n)]
BACKDROP = os.environ.get("TFX_BACKDROP", "").strip()
PARAMS = {}
for item in filter(None, (s.strip() for s in os.environ.get("TFX_PARAMS", "").split(","))):
    k, v = item.split("=")
    PARAMS[k.strip()] = float(v)

mel = unreal.MaterialEditingLibrary
lib = unreal.EditorAssetLibrary
checks = {}


def check(label, ok):
    checks[label] = bool(ok)
    print(f"[TEST] {label}: {'OK' if ok else 'NG'}")
    return bool(ok)


src_path = f"/TransitionFX/Materials/M_Transition_{EFFECT}"
check("source master exists", lib.does_asset_exist(src_path))
# A fresh name per call: a copy from an earlier call in the same commandlet is still referenced by its MID and
# cannot be deleted (ForceDeleteObjects ensure), so several renders of one effect in one run need distinct names.
tmp_path = f"/Game/__TfxTemp/M_TfxMask_{EFFECT}"
n = 1
while lib.does_asset_exist(tmp_path):
    tmp_path = f"/Game/__TfxTemp/M_TfxMask_{EFFECT}_{n}"
    n += 1
mat = lib.duplicate_asset(src_path, tmp_path)
check("temporary copy", mat is not None)

lerp = mel.get_material_property_input_node(mat, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
check("emissive is a Lerp", isinstance(lerp, unreal.MaterialExpressionLinearInterpolate))
inputs = mel.get_inputs_for_material_expression(mat, lerp)  # [A, B, Alpha]
alpha_src = inputs[2] if len(inputs) == 3 else None
check("Lerp.Alpha connected", alpha_src is not None)
if BACKDROP:
    # Replace SceneTexture by the backdrop image, keeping whatever drives its UVs.
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", BACKDROP)
    task.set_editor_property("destination_path", "/Game/__TfxTemp")
    task.set_editor_property("destination_name", "T_TfxBackdrop")
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", False)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    tex = lib.load_asset("/Game/__TfxTemp/T_TfxBackdrop")
    check("backdrop imported", tex is not None)
    tex.set_editor_property("address_x", unreal.TextureAddress.TA_CLAMP)  # SceneTexture clamps at the screen border
    tex.set_editor_property("address_y", unreal.TextureAddress.TA_CLAMP)
    exprs = list(mel.get_material_expressions(mat))
    scene = [e for e in exprs if isinstance(e, unreal.MaterialExpressionSceneTexture)]
    check("one SceneTexture", len(scene) == 1)
    st = scene[0]
    uv_src = mel.get_inputs_for_material_expression(mat, st)[0]
    sample = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -400, -800)
    sample.set_editor_property("texture", tex)
    if uv_src is None:
        uv_src = mel.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -600, -800)
    check("backdrop UVs", mel.connect_material_expressions(uv_src, "", sample, "UVs"))
    consumers = [e for e in exprs if any(i is not None and i.get_name() == st.get_name()
                                         for i in mel.get_inputs_for_material_expression(mat, e))]
    check("SceneTexture consumers found", len(consumers) > 0)
    for e in consumers:
        names = [str(n) for n in mel.get_material_expression_input_names(e)]
        srcs = mel.get_inputs_for_material_expression(mat, e)
        for name, src in zip(names, srcs):
            if src is not None and src.get_name() == st.get_name():
                check(f"backdrop -> {e.get_name()}.{name}", mel.connect_material_expressions(sample, "RGB", e, name))
    mel.delete_material_expression(mat, st)
else:
    check("alpha -> emissive", mel.connect_material_property(alpha_src, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR))
mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_SURFACE)
mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
mel.recompile_material(mat)
stats = mel.get_statistics(mat)  # waits for the shader compile
check("compiled (pixel shader instructions > 0)", stats.num_pixel_shader_instructions > 0)
print(f"[TEST] pixel shader instructions (unlit surface copy): {stats.num_pixel_shader_instructions}")

world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
rt_format = unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB if BACKDROP else unreal.TextureRenderTargetFormat.RTF_RGBA8
rt = unreal.RenderingLibrary.create_render_target2d(world, W, H, rt_format)
mid = unreal.MaterialLibrary.create_dynamic_material_instance(world, mat)
for k, v in PARAMS.items():
    mid.set_scalar_parameter_value(k, v)
os.makedirs(OUT_DIR, exist_ok=True)
frames = []
for i, p in enumerate(PROGRESS):
    mid.set_scalar_parameter_value("Progress", p)
    unreal.RenderingLibrary.clear_render_target2d(world, rt, unreal.LinearColor(1, 0, 1, 1))
    unreal.RenderingLibrary.draw_material_to_render_target(world, rt, mid)
    name = f"{'frame' if BACKDROP else 'mask'}_{i:03d}.png"  # an RGBA8 target exports PNG; the name is used as given (no extension added)
    unreal.RenderingLibrary.export_render_target(world, rt, OUT_DIR, name)
    frames.append({"progress": p, "file": name if os.path.exists(os.path.join(OUT_DIR, name)) else None})
check("all frames exported", all(f["file"] for f in frames))
with open(os.path.join(OUT_DIR, "frames.json"), "w", encoding="utf-8") as f:
    json.dump({"effect": EFFECT, "size": [W, H], "params": PARAMS, "backdrop": BACKDROP or None, "frames": frames},
              f, indent=1)

os.makedirs(SAVED, exist_ok=True)
result = "PASS" if all(checks.values()) else "FAIL"
with open(os.path.join(SAVED, "render_effect_mask.result.json"), "w", encoding="utf-8") as f:
    json.dump({"result": result, "checks": checks, "out_dir": OUT_DIR}, f, indent=1)
print(f"[TEST] RESULT: {result} ({len(frames)} frames in {OUT_DIR})")
