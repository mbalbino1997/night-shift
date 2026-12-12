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
    if any(x in s for x in ("hair","eyelash","alpha","transparent")): return "hair"
    if any(x in s for x in ("head","face","skinhead")): return "head"
    if "eye" in s: return "eye"
    return "body"
def usable(p):
    n=p.stem.lower()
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
        if not mel.connect_material_property(node,"RGB",unreal.MaterialProperty.MP_BASE_COLOR):mel.connect_material_property(node,"",unreal.MaterialProperty.MP_BASE_COLOR)
        rough=mel.create_material_expression(mat,unreal.MaterialExpressionConstant,-500,200)
        rough.set_editor_property("r",.79 if k=="body" else .66 if k=="head" else .45 if k=="hair" else .24)
        mel.connect_material_property(rough,"",unreal.MaterialProperty.MP_ROUGHNESS)
        spec=mel.create_material_expression(mat,unreal.MaterialExpressionConstant,-500,300)
        spec.set_editor_property("r",.26 if k=="head" else .32 if k=="body" else .18 if k=="hair" else .42)
        mel.connect_material_property(spec,"",unreal.MaterialProperty.MP_SPECULAR)
        if k=="hair":
            try:
                mat.set_editor_property("blend_mode",unreal.BlendMode.BLEND_MASKED)
                mel.connect_material_property(node,"A",unreal.MaterialProperty.MP_OPACITY_MASK)
            except Exception:
                pass
        mel.recompile_material(mat)
        lib.save_loaded_asset(mat,False)
        slot.set_editor_property("material_interface",mat)
        slots[j]=slot
        unreal.log(f"Profile {i}: {label} -> {p.name}")
    mesh.set_editor_property("materials",slots)
    lib.save_loaded_asset(mesh,False)
    done+=1
if done!=3: raise RuntimeError(f"Repaired {done}/3 active customers")
(root/"Saved"/"customer-materials-v5.txt").write_text("ok",encoding="utf-8")
