"""Import original rig for pose transforms only; render original verified data ourselves."""
import json,sys
from pathlib import Path
import unreal
root=Path(unreal.Paths.project_dir()).resolve()
sys.path.insert(0,str(root/"scripts"))
from ElegantSource import prepare
out=root/"Saved"/"ElegantRaw"
report=prepare(root/"Saved"/"ElegantRawSource",out)
lib=unreal.EditorAssetLibrary
tools=unreal.AssetToolsHelpers.get_asset_tools()
mel=unreal.MaterialEditingLibrary
folder="/Game/GeneratedCustomers/ElegantV6"
lib.make_directory(folder)
stamp=root/"Saved"/"elegant-v6-ready.txt"
stamp.unlink(missing_ok=True)
def require(value,msg):
    if not value:raise RuntimeError(msg)
    return value
target=folder+"/SK_ElegantV6"
mesh=lib.load_asset(target) if lib.does_asset_exist(target) else None
if not isinstance(mesh,unreal.SkeletalMesh) or not mesh.get_editor_property("skeleton"):
    ui=unreal.FbxImportUI()
    for k,v in {"automated_import_should_detect_type":False,"mesh_type_to_import":unreal.FBXImportType.FBXIT_SKELETAL_MESH,"import_as_skeletal":True,"import_mesh":True,"import_materials":False,"import_textures":False,"import_animations":False,"create_physics_asset":False}.items():ui.set_editor_property(k,v)
    ui.skeletal_mesh_import_data.set_editor_property("import_mesh_lo_ds",False)
    ui.skeletal_mesh_import_data.set_editor_property("import_morph_targets",False)
    task=unreal.AssetImportTask()
    for k,v in {"filename":str(root/"Saved"/"ElegantRawSource"/"Export"/"Business_Male_01_facial.fbx"),"destination_path":folder,"destination_name":"SK_ElegantV6","automated":True,"replace_existing":True,"save":True,"options":ui}.items():task.set_editor_property(k,v)
    task.set_editor_property("factory",unreal.FbxFactory())
    tools.import_asset_tasks([task])
    candidates=[x for x in task.get_objects() if isinstance(x,unreal.SkeletalMesh)]
    require(len(candidates)==1,"Expected one original skeletal mesh")
    mesh=candidates[0]
    if mesh.get_path_name().split(".")[0]!=target:
        require(lib.rename_asset(mesh.get_path_name(),target),"Cannot rename original rig")
        mesh=lib.load_asset(target)
    skeleton=require(mesh.get_editor_property("skeleton"),"FBX import did not produce a skeleton")
    require(lib.save_loaded_asset(skeleton,False),"Cannot save skeleton")
    require(lib.save_loaded_asset(mesh,False),"Cannot save rig")
for part in ("body","head"):
    texname="T_Source_"+part
    task=unreal.AssetImportTask()
    for k,v in {"filename":str(out/(part+".png")),"destination_path":folder,"destination_name":texname,"automated":True,"replace_existing":True,"save":True}.items():task.set_editor_property(k,v)
    tools.import_asset_tasks([task])
    tex=next((x for x in task.get_objects() if isinstance(x,unreal.Texture2D)),None)
    require(tex,"Original texture import failed "+part)
    tex.set_editor_property("srgb",True)
    tex.set_editor_property("compression_settings",unreal.TextureCompressionSettings.TC_DEFAULT)
    tex.set_editor_property("compression_no_alpha",False)
    require(lib.save_loaded_asset(tex,False),"Cannot save texture")
    n="M_Source_"+part
    mat=lib.load_asset(folder+"/"+n) if lib.does_asset_exist(folder+"/"+n) else tools.create_asset(n,folder,unreal.Material,unreal.MaterialFactoryNew())
    require(mat,"Cannot create source material")
    mel.delete_all_material_expressions(mat)
    mat.set_editor_property("two_sided",True)
    mat.set_editor_property("blend_mode",unreal.BlendMode.BLEND_OPAQUE)
    node=mel.create_material_expression(mat,unreal.MaterialExpressionTextureSample,-500,0)
    node.set_editor_property("texture",tex)
    if part=="head":
        effect=mel.create_material_expression(mat,unreal.MaterialExpressionCustom,-190,10)
        uv=mel.create_material_expression(mat,unreal.MaterialExpressionTextureCoordinate,-520,-180)
        sources=[("Albedo",node,"RGB"),("Atlas",uv,"")]
        for i,key in enumerate(("Hollow","Scream")):
            param=mel.create_material_expression(mat,unreal.MaterialExpressionScalarParameter,-520,-300-100*i)
            param.set_editor_property("parameter_name",key)
            sources.append((key,param,""))
        pins=[]
        for key,source,pin in sources:
            entry=unreal.CustomInput()
            entry.set_editor_property("input_name",key)
            pins.append(entry)
        effect.set_editor_property("inputs",pins)
        effect.set_editor_property("output_type",unreal.CustomMaterialOutputType.CMOT_FLOAT3)
        effect.set_editor_property("code",(root/"scripts"/"Watcher.usf").read_text(encoding="utf-8"))
        for key,source,pin in sources:
            require(mel.connect_material_expressions(source,pin,effect,key),"Cannot bind "+key)
        require(mel.connect_material_property(effect,"",unreal.MaterialProperty.MP_BASE_COLOR),"Head material missing")
    else:
        require(mel.connect_material_property(node,"RGB",unreal.MaterialProperty.MP_BASE_COLOR),"RGB output missing")
    for prop,value,y in [(unreal.MaterialProperty.MP_ROUGHNESS,.78 if part!="head" else .62,180),(unreal.MaterialProperty.MP_SPECULAR,.23,300)]:
        v=mel.create_material_expression(mat,unreal.MaterialExpressionConstant,-500,y)
        v.set_editor_property("r",value)
        require(mel.connect_material_property(v,"",prop),"Scalar output missing")
    mel.recompile_material(mat)
    require(lib.save_loaded_asset(mat,False),"Cannot save original material")
stamp.write_text("raw-source-9-watcher",encoding="utf-8")
unreal.log("Elegant E6: verified original source mesh/UV/skin/morph data and separate materials: "+json.dumps(report))
