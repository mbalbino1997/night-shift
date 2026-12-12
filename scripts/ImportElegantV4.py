"""Reimport the businessman in an isolated folder; never reuse old M_Slot assets."""
import json,re
from pathlib import Path
import unreal
root=Path(unreal.Paths.project_dir()).resolve()
lib=unreal.EditorAssetLibrary
tools=unreal.AssetToolsHelpers.get_asset_tools()
mel=unreal.MaterialEditingLibrary
row=next(r for r in json.loads((root/"Saved"/"CustomerSources.json").read_text(encoding="utf-8-sig")) if r["profile"]==2)
folder="/Game/GeneratedCustomers/ElegantV4"
name="SK_ElegantV4"
target=folder+"/"+name
lib.make_directory(folder)
stamp=root/"Saved"/"elegant-v4-ready.txt"
stamp.unlink(missing_ok=True)
clean=root/"Saved"/"ElegantClean"/"ElegantClean.fbx"
geometry=json.loads((clean.parent/"geometry.json").read_text(encoding="utf-8"))
if geometry["status"]!="ready":raise RuntimeError("Clean mesh not ready")
report={"source":str(clean),"geometry":geometry,"slots":[],"textures":{}}
# The original material name, not a guessed semantic name, identifies the atlas.
# Keep the raw slot metadata from the newly imported FBX for diagnostics.
def save_report():
    (root/"Saved"/"elegant-v4-report.json").write_text(json.dumps(report,indent=2),encoding="utf-8")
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
    texture_dir=Path(row["folder"])/"Textures"
    source=list(texture_dir.rglob("*"))
    maps={}
    for part in ("body","head","opacity"):
        matches=[p for p in source if p.is_file() and p.stem.lower().endswith("_"+part+"_color")]
        require(matches,f"No {part} color atlas in {texture_dir}")
        # Prefer the highest-resolution source atlas; never substitute a different part.
        matches.sort(key=lambda p:p.stat().st_size,reverse=True)
        maps[part]=matches[0]
        report["textures"][part]={"path":str(matches[0]),"bytes":matches[0].stat().st_size}
        if part=="opacity" and matches[0].suffix.lower()==".tga":
            with matches[0].open("rb") as stream:header=stream.read(18)
            require(len(header)==18 and header[16]==32,"Opacity atlas has no 32-bit RGBA source")
            report["textures"][part]["source_alpha_bits"]=header[17]&15
        save_report()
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
    materials={}
    for part,path in maps.items():
        key="M_Exact_"+part
        mat=lib.load_asset(folder+"/"+key) if lib.does_asset_exist(folder+"/"+key) else tools.create_asset(key,folder,unreal.Material,unreal.MaterialFactoryNew())
        require(mat,"Material creation failed")
        mel.delete_all_material_expressions(mat)
        tex=texture(path,"T_Exact_"+part)
        node=mel.create_material_expression(mat,unreal.MaterialExpressionTextureSample,-500,0)
        node.set_editor_property("texture",tex)
        require(mel.connect_material_property(node,"RGB",unreal.MaterialProperty.MP_BASE_COLOR) or mel.connect_material_property(node,"",unreal.MaterialProperty.MP_BASE_COLOR),"Base color connection failed")
        mat.set_editor_property("two_sided",part=="opacity")
        mat.set_editor_property("blend_mode",unreal.BlendMode.BLEND_MASKED if part=="opacity" else unreal.BlendMode.BLEND_OPAQUE)
        if part=="opacity":
            # Use explicit component mask on the sample's alpha output, so a
            # named output mismatch cannot silently leave the mask unbound.
            mat.set_editor_property("opacity_mask_clip_value",.45)
            require(mel.connect_material_property(node,"A",unreal.MaterialProperty.MP_OPACITY_MASK),"Missing opacity connection")
        else:
            npath=path.with_name(re.sub(r"_color$","_normal",path.stem,flags=re.I)+path.suffix)
            if npath.exists():
                nt=texture(npath,"N_Exact_"+part,True)
                n=mel.create_material_expression(mat,unreal.MaterialExpressionTextureSample,-500,480)
                n.set_editor_property("texture",nt)
                n.set_editor_property("sampler_type",unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
                require(mel.connect_material_property(n,"RGB",unreal.MaterialProperty.MP_NORMAL) or mel.connect_material_property(n,"",unreal.MaterialProperty.MP_NORMAL),"Normal connection failed")
        for prop,value,y in [(unreal.MaterialProperty.MP_ROUGHNESS,.75 if part=="opacity" else .62 if part=="head" else .81,180),(unreal.MaterialProperty.MP_SPECULAR,0.0 if part=="opacity" else .28,280)]:
            v=mel.create_material_expression(mat,unreal.MaterialExpressionConstant,-500,y)
            v.set_editor_property("r",value)
            require(mel.connect_material_property(v,"",prop),"Scalar connection failed")
        mel.recompile_material(mat)
        lib.save_loaded_asset(mat,False)
        materials[part]=mat
    slots=list(mesh.get_editor_property("materials"))
    seen=set()
    for i,slot in enumerate(slots):
        old=slot.get_editor_property("material_interface")
        labels=[str(slot.get_editor_property("material_slot_name"))]
        try:labels.append(str(slot.get_editor_property("imported_material_slot_name")))
        except Exception:pass
        if old:labels.append(old.get_name())
        label=" ".join(labels).lower()
        part=None
        for key in ("opacity","head","body"):
            if re.search(r"(?:^|[^a-z])"+key+r"(?:$|[^a-z])",label):
                part=key;break
        if not part and any(x in label for x in ("hair","eyelash")):part="opacity"
        if not part and "face" in label:part="head"
        report["slots"].append({"index":i,"original":labels,"part":part,"texture":str(maps[part]) if part else None})
        save_report()
        require(part,f"Unrecognized original material {labels}; refusing to apply random atlas")
        slot.set_editor_property("material_interface",materials[part])
        slots[i]=slot
        seen.add(part)
    require(seen==set(maps),"Expected body, head and opacity sections")
    mesh.set_editor_property("materials",slots)
    require(lib.save_loaded_asset(mesh,False),"Failed saving the repaired mesh")
    # Read the assigned material interfaces back, not just the temporary slot structs.
    for entry,slot in zip(report["slots"],mesh.get_editor_property("materials")):
        actual=slot.get_editor_property("material_interface")
        expected=materials[entry["part"]]
        require(actual and actual.get_path_name()==expected.get_path_name(),f"Slot {entry['index']} binding did not persist")
        entry["actual_material"]=actual.get_path_name()
    report["status"]="ready"
    save_report()
    stamp.write_text("ok",encoding="utf-8")
    unreal.log("Elegant V4: fresh mesh and all three exact atlas bindings saved")
except Exception as exc:
    report["status"]="failed"
    report["error"]=str(exc)
    save_report()
    raise
