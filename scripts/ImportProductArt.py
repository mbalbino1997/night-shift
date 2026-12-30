"""Generate editable Unreal texture/material assets from local original package art."""
import json
from pathlib import Path
import unreal

root = Path(unreal.Paths.project_dir()).resolve()
catalog = json.loads((root / "art" / "ProductCatalog.json").read_text(encoding="utf-8"))
folder = "/Game/GeneratedProducts"
tools = unreal.AssetToolsHelpers.get_asset_tools()
lib = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
lib.make_directory(folder)
for entry in catalog:
    key = entry["id"]
    tex_name = "T_" + key
    tex_path = folder + "/" + tex_name
    task = unreal.AssetImportTask()
    for prop, val in {
        "filename": str(root / "Saved" / "ProductArt" / (key + ".png")),
        "destination_path": folder,
        "destination_name": tex_name,
        "automated": True,
        "replace_existing": True,
        "save": True,
    }.items():
        task.set_editor_property(prop, val)
    tools.import_asset_tasks([task])
    texture = lib.load_asset(tex_path)
    if not texture:
        # Some Interchange importers choose the source filename instead.
        texture = lib.load_asset(folder + "/" + key)
    if not texture:
        raise RuntimeError("Texture import failed for " + key)
    texture.set_editor_property("never_stream", True)
    texture.set_editor_property("filter", unreal.TextureFilter.TF_TRILINEAR)
    if not lib.save_loaded_asset(texture, False):
        raise RuntimeError("Cannot save package texture " + key)
    mat_name = "M_" + key
    mat = lib.load_asset(folder + "/" + mat_name) if lib.does_asset_exist(folder + "/" + mat_name) else None
    if not mat:
        mat = tools.create_asset(mat_name, folder, unreal.Material, unreal.MaterialFactoryNew())
    if not mat:
        raise RuntimeError("Material creation failed: " + key)
    mel.delete_all_material_expressions(mat)
    mat.set_editor_property("two_sided", True)
    tex = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -480, 0)
    tex.set_editor_property("texture", texture)
    # Vertex tint carries contact darkening at the crimp, folds and base.
    tint = mel.create_material_expression(mat, unreal.MaterialExpressionVertexColor, -480, -230)
    multiply = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -210, 0)
    if not (mel.connect_material_expressions(tex, "", multiply, "A") and
            mel.connect_material_expressions(tint, "", multiply, "B") and
            mel.connect_material_property(multiply, "", unreal.MaterialProperty.MP_BASE_COLOR)):
        raise RuntimeError("Package shading failed: " + key)
    rough = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -470, 240)
    rough.set_editor_property("r", {"can": .23, "bottle": .22, "bag": .33, "pillow": .36, "carton": .43, "cup": .37}.get(entry["shape"], .56))
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    metallic = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -470, 340)
    metallic.set_editor_property("r", 0.18 if entry["shape"] == "can" else 0.0)
    mel.connect_material_property(metallic, "", unreal.MaterialProperty.MP_METALLIC)
    mel.recompile_material(mat)
    if not lib.save_loaded_asset(mat, False):
        raise RuntimeError("Material save failed: " + key)
(root / "Saved" / "ProductArt" / "ready.txt").write_text("ok", encoding="utf-8")
unreal.log("Night Shift: package assets generated successfully.")
