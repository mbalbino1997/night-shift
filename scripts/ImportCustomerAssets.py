"""Import six Microsoft Rocketbox FBX assets into deterministic local Unreal paths."""
import json
from pathlib import Path
import unreal

root = Path(unreal.Paths.project_dir()).resolve()
manifest = json.loads((root / "Saved" / "CustomerSources.json").read_text(encoding="utf-8-sig"))
lib = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
dest = "/Game/GeneratedCustomers"
lib.make_directory(dest)

def set_if(obj, name, value):
    try:
        obj.set_editor_property(name, value)
    except Exception as exc:
        unreal.log_warning(f"Optional FBX setting {name}: {exc}")

count = 0
for row in manifest:
    name = "SK_Customer_" + str(row["profile"])
    target = dest + "/" + name
    if lib.does_asset_exist(target) and isinstance(lib.load_asset(target), unreal.SkeletalMesh):
        count += 1
        continue
    stage = dest + "/Source_" + str(row["profile"])
    lib.make_directory(stage)
    opt = unreal.FbxImportUI()
    for key, value in {
        "automated_import_should_detect_type": False,
        "mesh_type_to_import": unreal.FBXImportType.FBXIT_SKELETAL_MESH,
        "import_as_skeletal": True,
        "import_mesh": True,
        "import_materials": True,
        "import_textures": True,
        "import_animations": False,
        "create_physics_asset": False,
    }.items():
        set_if(opt, key, value)
    data = opt.skeletal_mesh_import_data
    set_if(data, "import_mesh_lo_ds", True)
    set_if(data, "import_morph_targets", False)
    task = unreal.AssetImportTask()
    for key, value in {
        "filename": row["fbx"], "destination_path": stage,
        "destination_name": name, "automated": True, "replace_existing": True,
        "save": True, "options": opt,
    }.items():
        task.set_editor_property(key, value)
    # Force legacy FBX factory when available to preserve FBX-specific import options.
    try:
        task.set_editor_property("factory", unreal.FbxFactory())
    except Exception:
        pass
    tools.import_asset_tasks([task])
    candidates = []
    for path in task.get_editor_property("imported_object_paths"):
        obj = lib.load_asset(path)
        if isinstance(obj, unreal.SkeletalMesh):
            candidates.append(obj)
    if not candidates:
        for path in lib.list_assets(stage, recursive=True, include_folder=False):
            obj = lib.load_asset(path)
            if isinstance(obj, unreal.SkeletalMesh):
                candidates.append(obj)
    if not candidates:
        unreal.log_error("No skeletal mesh imported for " + row["name"])
        continue
    # Prefer the high-poly avatar if the source FBX was split into LOD assets.
    candidates.sort(key=lambda x: ("hipoly" in x.get_name().lower(), "lowpoly" not in x.get_name().lower(), len(x.get_name())), reverse=True)
    mesh = candidates[0]
    if not lib.rename_asset(mesh.get_path_name(), target):
        if not lib.does_asset_exist(target):
            unreal.log_error("Could not normalize character path " + target)
            continue
    lib.save_directory(stage, only_if_is_dirty=False, recursive=True)
    lib.save_asset(target, only_if_is_dirty=False)
    count += 1
    unreal.log("Night Shift: imported " + row["name"] + " -> " + target)
(root / "Saved" / "customers-ready.txt").write_text(str(count), encoding="utf-8")
if count != len(manifest):
    unreal.log_warning(f"Night Shift: imported {count}/{len(manifest)} customers; unavailable models use fallback.")
