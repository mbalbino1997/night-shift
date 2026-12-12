"""Reimport the businessman in an isolated folder; never reuse old M_Slot assets."""
import json,re
from pathlib import Path
import unreal
root=Path(unreal.Paths.project_dir()).resolve()
lib=unreal.EditorAssetLibrary
tools=unreal.AssetToolsHelpers.get_asset_tools()
mel=unreal.MaterialEditingLibrary
row=next(r for r in json.loads((root/"Saved"/"CustomerSources.json").read_text(encoding="utf-8-sig")) if r["profile"]==2)
folder="/Game/GeneratedCustomers/ElegantV5"
name="SK_ElegantV5"
target=folder+"/"+name
lib.make_directory(folder)
stamp=root/"Saved"/"elegant-v5-ready.txt"
stamp.unlink(missing_ok=True)
clean=root/"Saved"/"ElegantClean"/"ElegantClean.fbx"
geometry=json.loads((clean.parent/"geometry.json").read_text(encoding="utf-8"))
if geometry["status"]!="ready":raise RuntimeError("Clean mesh not ready")
report={"source":str(clean),"geometry":geometry,"slots":[],"textures":{}}
# The original material name, not a guessed semantic name, identifies the atlas.
# Keep the raw slot metadata from the newly imported FBX for diagnostics.
def save_report():
    (root/"Saved"/"elegant-v5-report.json").write_text(json.dumps(report,indent=2),encoding="utf-8")
def require(value,msg):
    if not value: raise RuntimeError(msg)
    return value
try:
    mesh=lib.load_asset(target) if lib.does_asset_exist(target) else None
    if not isinstance(mesh,unreal.SkeletalMesh):
        ui=unreal.FbxImportUI()
        for k,v in {"automated_import_should_detect_type":False,"mesh_type_to_import":unreal.FBXImportType.FBXIT_SKELETAL_MESH,"import_as_skeletal":True,"import_mesh":True,"import_materials":True,"import_textures":False,"import_animations":False,"create_physics_asset":False}.items():ui.set_editor_property(k,v)
        ui.skeletal_mesh_import_data.set_editor_property("import_mesh_lo_ds",False)
        ui.skeletal_mesh_import_data.set_editor_property("import_morph_targets",True)
        task=unreal.AssetImportTask()
        for k,v in {"filename":str(clean),"destination_path":folder,"destination_name":name,"automated":True,"replace_existing":True,"save":True,"options":ui}.items():task.set_editor_property(k,v)
        try: task.set_editor_property("factory",unreal.FbxFactory())
        except Exception:pass
        tools.import_asset_tasks([task])
        candidates=[lib.load_asset(path) for path in task.get_editor_property("imported_object_paths")]
        candidates=[m for m in candidates if isinstance(m,unreal.SkeletalMesh)]
        require(candidates,"No new skeletal mesh imported")
        mesh=sorted(candidates,key=lambda m:("hipoly" in m.get_name().lower(),"lowpoly" not in m.get_name().lower()),reverse=True)[0]
        if mesh.get_path_name().split(".")[0]!=target:
            require(lib.rename_asset(mesh.get_path_name(),target),"Cannot rename new avatar")
            mesh=lib.load_asset(target)
    def texture(path, name, normal=False):
        task=unreal.AssetImportTask()
        for k,v in {"filename":str(path),"destination_path":folder,"destination_name":name,"automated":True,"replace_existing":True,"save":True}.items():task.set_editor_property(k,v)
        tools.import_asset_tasks([task])
        items=[lib.load_asset(path) for path in task.get_editor_property("imported_object_paths")]
        tex=next((x for x in items if isinstance(x,unreal.Texture2D)),None)
        if not tex:tex=lib.load_asset(folder+"/"+name)
        require(isinstance(tex,unreal.Texture2D),"Texture import failed "+str(path))
        tex.set_editor_property("srgb",not normal)
        # Importing a texture into a fresh path with explicit color/alpha
        # properties prevents the engine from keeping an old RGB-only format.
        if normal:tex.set_editor_property("compression_settings",unreal.TextureCompressionSettings.TC_NORMALMAP)
        else:
            tex.set_editor_property("compression_settings",unreal.TextureCompressionSettings.TC_DEFAULT)
            tex.set_editor_property("compression_no_alpha",False)
        lib.save_loaded_asset(tex,False)
        return tex
    require(geometry.get("atlas_material_count")==1,"Preprocessor did not create one material")
    matname="M_Unified"
    mat=lib.load_asset(folder+"/"+matname) if lib.does_asset_exist(folder+"/"+matname) else tools.create_asset(matname,folder,unreal.Material,unreal.MaterialFactoryNew())
    require(mat,"Cannot create unified material")
    mel.delete_all_material_expressions(mat)
    tex=texture(clean.parent/"ElegantColor.png","T_UnifiedColor")
    ntex=texture(clean.parent/"ElegantNormal.png","T_UnifiedNormal",True)
    mat.set_editor_property("blend_mode",unreal.BlendMode.BLEND_MASKED)
    mat.set_editor_property("two_sided",True)
    mat.set_editor_property("opacity_mask_clip_value",.42)
    try:mat.set_editor_property("used_with_skeletal_mesh",True)
    except Exception:pass
    node=mel.create_material_expression(mat,unreal.MaterialExpressionTextureSample,-500,0)
    node.set_editor_property("texture",tex)
    require(mel.connect_material_property(node,"RGB",unreal.MaterialProperty.MP_BASE_COLOR),"Base color connection failed")
    require(mel.connect_material_property(node,"A",unreal.MaterialProperty.MP_OPACITY_MASK),"Opacity connection failed")
    normal=mel.create_material_expression(mat,unreal.MaterialExpressionTextureSample,-500,400)
    normal.set_editor_property("texture",ntex)
    normal.set_editor_property("sampler_type",unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    require(mel.connect_material_property(normal,"RGB",unreal.MaterialProperty.MP_NORMAL),"Normal connection failed")
    for prop,value,y in [(unreal.MaterialProperty.MP_ROUGHNESS,.72,180),(unreal.MaterialProperty.MP_SPECULAR,.18,280)]:
        v=mel.create_material_expression(mat,unreal.MaterialExpressionConstant,-500,y)
        v.set_editor_property("r",value)
        require(mel.connect_material_property(v,"",prop),"Scalar connection failed")
    mel.recompile_material(mat)
    require(lib.save_loaded_asset(mat,False),"Cannot save unified material")
    slots=list(mesh.get_editor_property("materials"))
    require(len(slots)==1,f"Expected exactly one mesh material, got {len(slots)}")
    slot=slots[0];slot.set_editor_property("material_interface",mat)
    mesh.set_editor_property("materials",[slot])
    require(lib.save_loaded_asset(mesh,False),"Cannot save unified mesh")
    actual=mesh.get_editor_property("materials")[0].get_editor_property("material_interface")
    require(actual and actual.get_path_name()==mat.get_path_name(),"Unified material assignment failed")
    report["slots"]=[{"index":0,"actual_material":actual.get_path_name()}]
    report["textures"]={"color":tex.get_path_name(),"normal":ntex.get_path_name()}
    report["status"]="ready"
    save_report()
    stamp.write_text("ok",encoding="utf-8")
    unreal.log("Elegant V5: fresh mesh and unified UV atlas saved")
except Exception as exc:
    report["status"]="failed"
    report["error"]=str(exc)
    save_report()
    raise
