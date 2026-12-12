"""Offline Blender preprocessing of the original Rocketbox avatar.
Keep only the highest-detail skinned mesh and its armature, not four overlapping
LOD meshes. Preserve vertex weights, UVs and original material names.
"""
import bpy,json,sys
sys.path.insert(0,str(__import__("pathlib").Path(__file__).parent))
from ElegantAtlas import pack
from pathlib import Path
args=sys.argv[sys.argv.index("--")+1:]
root=Path(args[0])
out=root/"Saved"/"ElegantClean"
out.mkdir(parents=True,exist_ok=True)
report_path=out/"geometry.json"
report={}
try:
    row=next(r for r in json.loads((root/"Saved"/"CustomerSources.json").read_text(encoding="utf-8-sig")) if r["profile"]==2)
    original=Path(row["fbx"])
    facial=sorted(original.parent.glob("*facial*.fbx"))
    source=facial[0] if facial else original
    report["source"]=str(source)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=str(source),automatic_bone_orientation=False,use_anim=False)
    meshes=[o for o in bpy.context.scene.objects if o.type=="MESH"]
    report["source_meshes"]=[{"name":o.name,"vertices":len(o.data.vertices),"triangles":sum(len(p.vertices)-2 for p in o.data.polygons)} for o in meshes]
    skinned=[o for o in meshes if any(m.type=="ARMATURE" and m.object for m in o.modifiers)]
    if not skinned:raise RuntimeError("No skinned geometry in source FBX")
    high=[o for o in skinned if "hipoly" in o.name.lower()]
    keep=max(high or skinned,key=lambda o:len(o.data.vertices))
    rig=next(m.object for m in keep.modifiers if m.type=="ARMATURE" and m.object)
    # The source comes with high/mid/low/ultralow versions. Export ONE.
    # A missing separate hair mesh would be caught by the material check below.
    for o in meshes:
        if o!=keep:bpy.data.objects.remove(o,do_unlink=True)
    for o in (rig,keep):
        o.animation_data_clear()
    for b in rig.pose.bones:b.matrix_basis.identity()
    rig.data.pose_position="REST"
    bpy.context.view_layer.update()
    report["selected_mesh"]=keep.name
    report["selected_vertices"]=len(keep.data.vertices)
    report["materials"]=[s.material.name if s.material else "" for s in keep.material_slots]
    report["bones"]=[b.name for b in rig.data.bones]
    report["finger_bones"]=[b.name for b in rig.data.bones if "finger" in b.name.lower()]
    report["face_bones"]=[b.name for b in rig.data.bones if any(k in b.name.lower() for k in ("blink","eyelid","eye","cheek","brow"))]
    if not all(any(part in n.lower() for n in report["materials"]) for part in ("body","head","opacity")):
        raise RuntimeError("Selected high-detail mesh lacks original body/head/opacity material slots")
    pack(keep,Path(row["folder"])/"Textures",out,report,bpy)
    bpy.ops.object.select_all(action="DESELECT")
    keep.select_set(True);rig.select_set(True)
    bpy.context.view_layer.objects.active=rig
    # Export bind pose only, with the original joint names and UVs.
    bpy.ops.export_scene.fbx(filepath=str(out/"ElegantClean.fbx"),use_selection=True,
        object_types={"ARMATURE","MESH"},add_leaf_bones=False,bake_anim=False,
        use_mesh_modifiers=False,axis_forward="-Y",axis_up="Z",
        path_mode="AUTO")
    report["status"]="ready"
except Exception as exc:
    report["status"]="failed";report["error"]=str(exc)
    raise
finally:
    report_path.write_text(json.dumps(report,indent=2),encoding="utf-8")
