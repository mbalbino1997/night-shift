"""Import native Rocketbox FBX motion onto each avatar skeleton, export local rotation samples."""
import json, math
from pathlib import Path
import unreal
root=Path(unreal.Paths.project_dir()).resolve()
lib=unreal.EditorAssetLibrary
tools=unreal.AssetToolsHelpers.get_asset_tools()
api=unreal.AnimationLibrary
out=root/"Saved"/"ElegantMotionV6"
out.mkdir(exist_ok=True)
manifest=json.loads((root/"Saved"/"MotionSources.json").read_text(encoding="utf-8-sig"))
manifest=[r for r in manifest if r["profile"]==2]
if len(manifest)!=2:raise RuntimeError("Two businessman motion sources required")
success=0
for row in manifest:
    try:
        profile,kind=row["profile"],row["kind"]
        mesh=lib.load_asset("/Game/GeneratedCustomers/ElegantV6/SK_ElegantV6")
        if not mesh: raise RuntimeError("Missing target avatar")
        folder=f"/Game/GeneratedCustomers/ElegantV6/Motion_{kind}"
        lib.make_directory(folder)
        name="A_"+kind
        path=folder+"/"+name
        anim=lib.load_asset(path) if lib.does_asset_exist(path) else None
        if not isinstance(anim,unreal.AnimSequence):
            ui=unreal.FbxImportUI()
            for k,v in {"automated_import_should_detect_type":False,"mesh_type_to_import":unreal.FBXImportType.FBXIT_ANIMATION,"import_mesh":False,"import_animations":True,"import_materials":False,"import_textures":False,"skeleton":mesh.get_editor_property("skeleton")}.items():
                ui.set_editor_property(k,v)
            task=unreal.AssetImportTask()
            for k,v in {"filename":row["fbx"],"destination_path":folder,"destination_name":name,"automated":True,"replace_existing":True,"save":True,"options":ui}.items():task.set_editor_property(k,v)
            try: task.set_editor_property("factory",unreal.FbxFactory())
            except Exception: pass
            tools.import_asset_tasks([task])
            for p in task.get_editor_property("imported_object_paths"):
                obj=lib.load_asset(p)
                if isinstance(obj,unreal.AnimSequence):anim=obj;break
        if not isinstance(anim,unreal.AnimSequence):raise RuntimeError("No compatible animation sequence")
        if anim.get_editor_property("skeleton")!=mesh.get_editor_property("skeleton"):raise RuntimeError("Imported motion uses a different skeleton")
        names=[str(n) for n in api.get_animation_track_names(anim)]
        def body(n):
            key=n.lower().replace(" ","").replace("_","").replace("-","")
            return any(key.endswith(x) for x in ("spine","spine1","spine2","neck","head","pelvis","lclavicle","rclavicle","lupperarm","rupperarm","lforearm","rforearm","lhand","rhand","lthigh","rthigh","lcalf","rcalf","lfoot","rfoot","ltoe0","rtoe0"))
        names=[n for n in names if body(n)]
        if len(names)<14:raise RuntimeError(f"Only {len(names)} matched body tracks")
        duration=api.get_sequence_length(anim)
        if duration<.25:raise RuntimeError("Clip too short")
        frames=min(240,max(12,math.ceil(duration*30)))
        lines=[str(frames),"|".join(names)]
        for i in range(frames):
            t=duration*i/frames
            poses=api.get_bone_poses_for_time(anim,names,t,False,mesh)
            if len(poses)!=len(names):raise RuntimeError("Pose track count mismatch")
            values=[]
            for pose in poses:
                q=pose.rotation
                values.extend((q.x,q.y,q.z,q.w))
            if not all(math.isfinite(x) for x in values):raise RuntimeError("Invalid quaternion")
            lines.append(",".join(f"{x:.7g}" for x in values))
        (out/f"{profile}_{kind}.txt").write_text("\n".join(lines),encoding="utf-8")
        unreal.log(f"NightShift native motion: {profile} {kind}, {frames} frames, {len(names)} tracks, source {row['source']}")
        success+=1
    except Exception as exc:
        unreal.log_error(f"Motion import {row}: {exc}")
if success!=len(manifest):raise RuntimeError(f"Native motion imported {success}/{len(manifest)}")
(root/"Saved"/"elegant-motion-v6.txt").write_text(str(success),encoding="utf-8")
