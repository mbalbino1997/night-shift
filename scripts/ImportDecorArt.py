import unreal
from pathlib import Path
root=Path(unreal.Paths.project_dir()).resolve()
lib=unreal.EditorAssetLibrary
tools=unreal.AssetToolsHelpers.get_asset_tools()
mel=unreal.MaterialEditingLibrary
folder="/Game/GeneratedDecor"
lib.make_directory(folder)
for path in sorted((root/"Saved"/"DecorArt").glob("*.png")):
    key=path.stem
    name="T_"+key
    task=unreal.AssetImportTask()
    for k,v in {"filename":str(path),"destination_path":folder,"destination_name":name,"automated":True,"replace_existing":True,"save":True}.items(): task.set_editor_property(k,v)
    tools.import_asset_tasks([task])
    tex=lib.load_asset(folder+"/"+name) or lib.load_asset(folder+"/"+key)
    if not tex: raise RuntimeError("Missing decor texture "+key)
    matname="M_"+key
    mat=lib.load_asset(folder+"/"+matname) if lib.does_asset_exist(folder+"/"+matname) else tools.create_asset(matname,folder,unreal.Material,unreal.MaterialFactoryNew())
    mel.delete_all_material_expressions(mat)
    expr=mel.create_material_expression(mat,unreal.MaterialExpressionTextureSample,-500,0)
    expr.set_editor_property("texture",tex)
    if not mel.connect_material_property(expr,"RGB",unreal.MaterialProperty.MP_BASE_COLOR): mel.connect_material_property(expr,"",unreal.MaterialProperty.MP_BASE_COLOR)
    rough=mel.create_material_expression(mat,unreal.MaterialExpressionConstant,-500,200)
    rough.set_editor_property("r",.85 if key=="wall" else .62)
    mel.connect_material_property(rough,"",unreal.MaterialProperty.MP_ROUGHNESS)
    mel.recompile_material(mat)
    lib.save_loaded_asset(mat,False)
(root/"Saved"/"DecorArt"/"ready.txt").write_text("ok",encoding="utf-8")
