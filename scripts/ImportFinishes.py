"""Build the world-aligned finishes. No texture packs or external image tools required."""
from pathlib import Path
import unreal

root = Path(unreal.Paths.project_dir()).resolve()
lib = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
prop = unreal.MaterialProperty
folder = "/Game/GeneratedDecor"
tools = unreal.AssetToolsHelpers.get_asset_tools()
lib.make_directory(folder)
shader = (root / "scripts" / "StoreFinish.usf").read_text(encoding="utf-8")
normal = """
float2 p=World.xy;
float2 f=frac(p/50.+.5)-.5;
float2 dist=abs(f)*50.;
float2 bevel=sign(f)*(1.-smoothstep(.15,.64,dist))*smoothstep(.02,.2,dist);
float2 waviness=float2(sin(p.x*.31+cos(.12*p.y)),cos(p.y*.33+sin(.22*p.x)));
float fade=1.-smoothstep(.3,1.1,length(fwidth(p)));
return normalize(float3(.102*bevel*fade+.008*waviness,1.));
"""
def make(name, surface):
    key = "M_" + name
    asset = folder + "/" + key
    mat = lib.load_asset(asset) if lib.does_asset_exist(asset) else tools.create_asset(
        key, folder, unreal.Material, unreal.MaterialFactoryNew())
    mel.delete_all_material_expressions(mat)
    def create(kind, x, y):
        return mel.create_material_expression(mat, kind, x, y)
    def link(node, target):
        if not mel.connect_material_property(node, "", target):
            raise RuntimeError("Cannot connect " + str(target))
    world = create(unreal.MaterialExpressionWorldPosition, -850, 0)
    def custom(code, size, y):
        node = create(unreal.MaterialExpressionCustom, -600, y)
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", "World")
        node.set_editor_property("inputs", [pin])
        node.set_editor_property("output_type", size)
        node.set_editor_property("code", code)
        if not mel.connect_material_expressions(world, "", node, "World"):
            raise RuntimeError("Missing world coordinates")
        return node
    packed = custom("const int SurfaceID=%d;\n" % surface + shader,
                    unreal.CustomMaterialOutputType.CMOT_FLOAT4, 0)
    for k, target in enumerate((prop.MP_BASE_COLOR, prop.MP_ROUGHNESS)):
        mask = create(unreal.MaterialExpressionComponentMask, -280, k * 160)
        for channel in "rgba":
            mask.set_editor_property(channel, (channel == "a") == (k == 1))
        if not mel.connect_material_expressions(packed, "", mask, ""):
            raise RuntimeError("Cannot split finish channels")
        link(mask, target)
    if name == "tile":
        link(custom(normal, unreal.CustomMaterialOutputType.CMOT_FLOAT3, 340), prop.MP_NORMAL)
    if name == "brushed":
        metal = create(unreal.MaterialExpressionConstant, -260, 320)
        metal.set_editor_property("r", .55)
        link(metal, prop.MP_METALLIC)
    mel.recompile_material(mat)
    if not lib.save_loaded_asset(mat, False):
        raise RuntimeError("Failed to save " + asset)

for index, title in enumerate(("tile", "plaster", "dado", "ceiling", "brushed", "laminate", "louver")):
    make(title, index)
(root / "Saved" / "finishes.ready").write_text("ok", encoding="utf-8")
