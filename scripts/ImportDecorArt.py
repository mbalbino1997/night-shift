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
    if key in ("gravel","rust"):
        mat.set_editor_property("used_with_instanced_static_meshes",True)
    expr=mel.create_material_expression(mat,unreal.MaterialExpressionTextureSample,-500,0)
    expr.set_editor_property("texture",tex)
    if not mel.connect_material_property(expr,"RGB",unreal.MaterialProperty.MP_BASE_COLOR): mel.connect_material_property(expr,"",unreal.MaterialProperty.MP_BASE_COLOR)
    rough=mel.create_material_expression(mat,unreal.MaterialExpressionConstant,-500,200)
    rough.set_editor_property("r",.85 if key=="wall" else .62)
    mel.connect_material_property(rough,"",unreal.MaterialProperty.MP_ROUGHNESS)
    mel.recompile_material(mat)
    if not lib.save_loaded_asset(mat,False): raise RuntimeError("Cannot save "+matname)
for key,color in (("glass",(.11,.20,.22)),("lamp",(3.8,3.35,2.52))):
    name="M_"+key
    mat=lib.load_asset(folder+"/"+name) if lib.does_asset_exist(folder+"/"+name) else tools.create_asset(name,folder,unreal.Material,unreal.MaterialFactoryNew())
    mel.delete_all_material_expressions(mat)
    if key=="lamp": mat.set_editor_property("used_with_instanced_static_meshes",True)
    if key=="glass":
        mat.set_editor_property("blend_mode",unreal.BlendMode.BLEND_TRANSLUCENT)
        mat.set_editor_property("translucency_lighting_mode",unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
        for prop,value in ((unreal.MaterialProperty.MP_OPACITY,.075),(unreal.MaterialProperty.MP_ROUGHNESS,.13)):
            scalar=mel.create_material_expression(mat,unreal.MaterialExpressionConstant,-320,150 if value<.1 else 260)
            scalar.set_editor_property("r",value)
            if not mel.connect_material_property(scalar,"",prop): raise RuntimeError("Glass input failed")
    tint=mel.create_material_expression(mat,unreal.MaterialExpressionConstant3Vector,-320,0)
    tint.set_editor_property("constant",unreal.LinearColor(*color,1.0))
    output=unreal.MaterialProperty.MP_BASE_COLOR if key=="glass" else unreal.MaterialProperty.MP_EMISSIVE_COLOR
    if not mel.connect_material_property(tint,"",output): raise RuntimeError("Missing color input "+key)
    mel.recompile_material(mat)
    if not lib.save_loaded_asset(mat,False): raise RuntimeError("Cannot save "+name)
(root/"Saved"/"DecorArt"/"ready.txt").write_text("ok",encoding="utf-8")
