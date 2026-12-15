"""Rebuild avatar materials using source diffuse textures, avoiding legacy black FBX factors."""
import json,re
from pathlib import Path
import unreal
root=Path(unreal.Paths.project_dir()).resolve()
lib=unreal.EditorAssetLibrary
tools=unreal.AssetToolsHelpers.get_asset_tools()
mel=unreal.MaterialEditingLibrary
manifest=json.loads((root/"Saved"/"CustomerSources.json").read_text(encoding="utf-8-sig"))
def clean(s): return re.sub(r"[^a-z0-9]","",str(s).lower())
def kind(s):
    s=clean(s)
    if any(x in s for x in ("hair","eyelash","alpha","transparent","opacity")): return "hair"
    if any(x in s for x in ("head","face","skinhead")): return "head"
    if "eye" in s: return "eye"
    return "body"
def usable(p):
    n=p.stem.lower()
    # The Rocketbox opacity atlas is a COLOR texture with embedded alpha,
    # not a standalone opacity mask. Preserve it in the candidate set.
    if n.endswith("_opacity_color"):
        return p.suffix.lower() in (".tga",".png",".tif",".tiff")
    return p.suffix.lower() in (".tga",".png",".jpg",".jpeg",".bmp",".tif",".tiff") and not any(x in n for x in ("normal","_nrm","_norm","bump","specular","_spec","_spc","roughness","_rough","opacity","_mask","gloss","_n.","_s.")) and not re.search(r"_(n|s|a|o|b)$",n)
done=0
for row in manifest:
    i=row["profile"]
    if i not in (0,2,3): continue
    mesh=lib.load_asset(f"/Game/GeneratedCustomers/SK_Customer_{i}")
    if not mesh: continue
    directory=Path(row["folder"])/"Textures"
    source=sorted(p for p in directory.rglob("*") if p.is_file() and usable(p))
    if not source:
        unreal.log_error(f"No original diffuse textures for profile {i}")
        continue
    folder=f"/Game/GeneratedCustomers/Repaired_{i}"
    lib.make_directory(folder)
    texs=[]
    for p in source:
        name="T_"+re.sub(r"[^A-Za-z0-9_]","_",p.stem)
        target=folder+"/"+name
        tex=lib.load_asset(target) if lib.does_asset_exist(target) else None
        if not tex:
            t=unreal.AssetImportTask()
            for k,v in {"filename":str(p),"destination_path":folder,"destination_name":name,"automated":True,"replace_existing":True,"save":True}.items():t.set_editor_property(k,v)
            tools.import_asset_tasks([t])
            for objpath in t.get_editor_property("imported_object_paths"):
                obj=lib.load_asset(objpath)
                if isinstance(obj,unreal.Texture2D):tex=obj;break
        if isinstance(tex,unreal.Texture2D):texs.append((p,tex))
    if not texs: continue
    def load_normal(path):
        name="N_"+re.sub(r"[^A-Za-z0-9_]","_",path.stem)
        target=folder+"/"+name
        obj=lib.load_asset(target) if lib.does_asset_exist(target) else None
        if not obj:
            task=unreal.AssetImportTask()
            for key,val in {"filename":str(path),"destination_path":folder,"destination_name":name,"automated":True,"replace_existing":True,"save":True}.items():task.set_editor_property(key,val)
            tools.import_asset_tasks([task])
            for objpath in task.get_editor_property("imported_object_paths"):
                candidate=lib.load_asset(objpath)
                if isinstance(candidate,unreal.Texture2D):obj=candidate;break
        if isinstance(obj,unreal.Texture2D):
            obj.set_editor_property("compression_settings",unreal.TextureCompressionSettings.TC_NORMALMAP)
            obj.set_editor_property("srgb",False)
            lib.save_loaded_asset(obj,False)
            return obj
        return None
    slots=list(mesh.get_editor_property("materials"))
    for j,slot in enumerate(slots):
        old=slot.get_editor_property("material_interface")
        label=str(slot.get_editor_property("material_slot_name"))
        try:
            label+=" "+str(slot.get_editor_property("imported_material_slot_name"))
        except Exception:
            pass
        if old and not old.get_name().startswith("M_Slot_"): label+=" "+old.get_name()
        k=kind(label)
        def score(t):
            name=t[0].stem.lower()
            return (100 if kind(name)==k else 0)+(30 if re.search(r"diff|albedo|color|_d$",name) else 0)+(15 if clean(name) in clean(label) else 0)
        p,tex=max(texs,key=score)
        if i==2 or k=="hair":
            # Rocketbox's opacity atlas contains hair strands and lashes, with
            # their actual alpha in the TGA. Never substitute face/body RGB
            # for this atlas (it creates coloured polygon patches on hair).
            part={"hair":"opacity","head":"head","eye":"head","body":"body"}[k]
            exact=[(path,obj) for path,obj in texs if path.stem.lower().endswith("_"+part+"_color")]
            if exact:
                p,tex=max(exact,key=score)
            elif k=="hair":
                alternatives=[(path,obj) for path,obj in texs if kind(path.stem)=="hair" and "color" in path.stem.lower()]
                if alternatives:p,tex=max(alternatives,key=score)
                else:
                    unreal.log_error(f"Elegant customer: no opacity color atlas for {label}")
                    raise RuntimeError("Missing hair opacity color atlas; not replacing with skin or clothing")
            tex.set_editor_property("srgb",True)
            if k=="hair":
                tex.set_editor_property("compression_settings",unreal.TextureCompressionSettings.TC_DEFAULT)
                tex.set_editor_property("compression_no_alpha",False)
            lib.save_loaded_asset(tex,False)
        if kind(p.stem)!=k and k in ("head","hair","eye"):
            unreal.log_warning(f"Profile {i}: no exact {k} map for {label}; using best available texture")
        name=f"M_Slot_{j}"
        mat=lib.load_asset(folder+"/"+name) if lib.does_asset_exist(folder+"/"+name) else tools.create_asset(name,folder,unreal.Material,unreal.MaterialFactoryNew())
        mel.delete_all_material_expressions(mat)
        # Standard lit diffuse; no imported black multiplier and no metallic skin.
        mat.set_editor_property("two_sided",True)
        try:
            mat.set_editor_property("used_with_skeletal_mesh",True)
        except Exception:
            pass
        node=mel.create_material_expression(mat,unreal.MaterialExpressionTextureSample,-500,0)
        node.set_editor_property("texture",tex)
        if i==3 and k in ("head","hair") and p.stem.lower().startswith("f018_"):
            tint=mel.create_material_expression(mat,unreal.MaterialExpressionCustom,-260,0)
            pins=[]
            for pin_name in ("Diffuse","AtlasUV","BlackTears"):
                pin=unreal.CustomInput()
                pin.set_editor_property("input_name",pin_name)
                pins.append(pin)
            tint.set_editor_property("inputs",pins)
            tint.set_editor_property("output_type",unreal.CustomMaterialOutputType.CMOT_FLOAT3)
            code=(root/"scripts"/"Regular.usf").read_text(encoding="utf-8")
            tint.set_editor_property("code",("const bool HairLayer=true;\n" if k=="hair" else "const bool HairLayer=false;\n")+code)
            uv=mel.create_material_expression(mat,unreal.MaterialExpressionTextureCoordinate,-520,-180)
            tears=mel.create_material_expression(mat,unreal.MaterialExpressionScalarParameter,-520,-320)
            tears.set_editor_property("parameter_name","BlackTears")
            if not mel.connect_material_expressions(tears,"",tint,"BlackTears"):
                raise RuntimeError("Could not connect the regular's tear animation")
            if not (mel.connect_material_expressions(node,"RGB",tint,"Diffuse") and mel.connect_material_expressions(uv,"",tint,"AtlasUV") and mel.connect_material_property(tint,"",unreal.MaterialProperty.MP_BASE_COLOR)):
                raise RuntimeError("Could not connect the regular's skin and hair shader")
        elif i==0 and k in ("head","eye") and p.stem.lower().startswith("m006_head"):
            effect=mel.create_material_expression(mat,unreal.MaterialExpressionCustom,-190,10)
            uv=mel.create_material_expression(mat,unreal.MaterialExpressionTextureCoordinate,-520,-180)
            amount=mel.create_material_expression(mat,unreal.MaterialExpressionScalarParameter,-520,-320)
            amount.set_editor_property("parameter_name","Possession")
            inputs=[("Skin",node,"RGB"),("Atlas",uv,""),("Amount",amount,"")]
            pins=[]
            for pin_name,_,_ in inputs:
                pin=unreal.CustomInput()
                pin.set_editor_property("input_name",pin_name)
                pins.append(pin)
            effect.set_editor_property("inputs",pins)
            effect.set_editor_property("output_type",unreal.CustomMaterialOutputType.CMOT_FLOAT3)
            effect.set_editor_property("code",(root/"scripts"/"Feed.usf").read_text(encoding="utf-8"))
            for pin_name,source_node,output in inputs:
                if not mel.connect_material_expressions(source_node,output,effect,pin_name):
                    raise RuntimeError("Cannot connect feed material "+pin_name)
            if not mel.connect_material_property(effect,"",unreal.MaterialProperty.MP_BASE_COLOR):
                raise RuntimeError("Cannot attach feed material")
            unreal.log("NightShift: installed CCTV effect on "+name)
        elif not mel.connect_material_property(node,"RGB",unreal.MaterialProperty.MP_BASE_COLOR):mel.connect_material_property(node,"",unreal.MaterialProperty.MP_BASE_COLOR)
        rough=mel.create_material_expression(mat,unreal.MaterialExpressionConstant,-500,200)
        rough.set_editor_property("r",.79 if k=="body" else .66 if k=="head" else .45 if k=="hair" else .24)
        mel.connect_material_property(rough,"",unreal.MaterialProperty.MP_ROUGHNESS)
        spec=mel.create_material_expression(mat,unreal.MaterialExpressionConstant,-500,300)
        spec.set_editor_property("r",.26 if k=="head" else .32 if k=="body" else .18 if k=="hair" else .42)
        mel.connect_material_property(spec,"",unreal.MaterialProperty.MP_SPECULAR)
        if k!="hair":
            # Pair the exact diffuse atlas with its own normal map, not a
            # normal map from a different body part or avatar.
            normal_path=p.with_name(re.sub(r"_color$", "_normal",p.stem,flags=re.I)+p.suffix)
            if normal_path!=p and normal_path.exists():
                normal_tex=load_normal(normal_path)
                if normal_tex:
                    normal=mel.create_material_expression(mat,unreal.MaterialExpressionTextureSample,-500,460)
                    normal.set_editor_property("texture",normal_tex)
                    normal.set_editor_property("sampler_type",unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
                    mel.connect_material_property(normal,"RGB",unreal.MaterialProperty.MP_NORMAL)
            mat.set_editor_property("blend_mode",unreal.BlendMode.BLEND_OPAQUE)
        if k=="hair":
            mat.set_editor_property("blend_mode",unreal.BlendMode.BLEND_MASKED)
            mat.set_editor_property("opacity_mask_clip_value",.42)
            rough.set_editor_property("r",.72)
            spec.set_editor_property("r",.10)
            if not mel.connect_material_property(node,"A",unreal.MaterialProperty.MP_OPACITY_MASK):
                raise RuntimeError("Opacity mask connection failed")
        mel.recompile_material(mat)
        lib.save_loaded_asset(mat,False)
        slot.set_editor_property("material_interface",mat)
        slots[j]=slot
        unreal.log(f"Profile {i}: {label} -> {p.name}")
    mesh.set_editor_property("materials",slots)
    lib.save_loaded_asset(mesh,False)
    done+=1
if done!=3: raise RuntimeError(f"Repaired {done}/3 active customers")
(root/"Saved"/"customer-materials-v13.txt").write_text("ok",encoding="utf-8")
