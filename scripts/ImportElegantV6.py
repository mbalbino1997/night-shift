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
if not isinstance(mesh,unreal.SkeletalMesh):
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
    require(lib.save_loaded_asset(mesh,False),"Cannot save rig")
for part in ("body","head","opacity"):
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
    mat.set_editor_property("blend_mode",unreal.BlendMode.BLEND_MASKED if part=="opacity" else unreal.BlendMode.BLEND_OPAQUE)
    node=mel.create_material_expression(mat,unreal.MaterialExpressionTextureSample,-500,0)
    node.set_editor_property("texture",tex)
    require(mel.connect_material_property(node,"RGB",unreal.MaterialProperty.MP_BASE_COLOR),"RGB output missing")
    if part=="opacity":
        mat.set_editor_property("opacity_mask_clip_value",.5)
        require(mel.connect_material_property(node,"A",unreal.MaterialProperty.MP_OPACITY_MASK),"Alpha output missing")
    for prop,value,y in [(unreal.MaterialProperty.MP_ROUGHNESS,.78 if part!="head" else .62,180),(unreal.MaterialProperty.MP_SPECULAR,.05 if part=="opacity" else .23,300)]:
        v=mel.create_material_expression(mat,unreal.MaterialExpressionConstant,-500,y)
        v.set_editor_property("r",value)
        require(mel.connect_material_property(v,"",prop),"Scalar output missing")
    mel.recompile_material(mat)
    require(lib.save_loaded_asset(mat,False),"Cannot save original material")
stamp.write_text("raw-source-6",encoding="utf-8")
unreal.log("Elegant E6: verified original source mesh/UV/skin/morph data and separate materials: "+json.dumps(report))
