"""Create the first-person materials without modifying the customer atlas."""
from pathlib import Path
import unreal

root = Path(unreal.Paths.project_dir()).resolve()
folder = "/Game/GeneratedCustomers/ElegantV6"
lib = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()

def build(name, skin):
    path = folder + "/" + name
    mat = lib.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(
        name, folder, unreal.Material, unreal.MaterialFactoryNew())
    mel.delete_all_material_expressions(mat)
    mat.set_editor_property("two_sided", True)
    def node(kind, x, y):
        return mel.create_material_expression(mat, kind, x, y)
    def coords(index):
        uv = node(unreal.MaterialExpressionTextureCoordinate, -640, 115*index)
        uv.set_editor_property("coordinate_index", index)
        return uv
    if skin:
        atlas = node(unreal.MaterialExpressionTextureSample, -650, -210)
        atlas.set_editor_property("texture", lib.load_asset(folder + "/T_Source_body"))
        inputs = [("Albedo", atlas, "RGB"), ("RestXY", coords(1), ""), ("Fit", coords(2), "")]
    else:
        inputs = [("UV", coords(0), ""), ("Fit", coords(1), "")]
    shader = node(unreal.MaterialExpressionCustom, -300, -70)
    pins = []
    for label, _, _ in inputs:
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", label)
        pins.append(pin)
    shader.set_editor_property("inputs", pins)
    shader.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    shader.set_editor_property("code", (root/"scripts"/(name[2:]+".usf")).read_text(encoding="utf-8"))
    for label, source, output in inputs:
        if not mel.connect_material_expressions(source, output, shader, label):
            raise RuntimeError("Missing clerk material input " + label)
    prop = unreal.MaterialProperty
    if not mel.connect_material_property(shader, "", prop.MP_BASE_COLOR):
        raise RuntimeError("Missing base colour " + name)
    for i, (target, amount) in enumerate(((prop.MP_ROUGHNESS, .62 if skin else .87),
                                         (prop.MP_SPECULAR, .21 if skin else .105))):
        scalar = node(unreal.MaterialExpressionConstant, -260, 200+90*i)
        scalar.set_editor_property("r", amount)
        if not mel.connect_material_property(scalar, "", target):
            raise RuntimeError("Missing surface property " + name)
    mel.recompile_material(mat)
    if not lib.save_loaded_asset(mat, False):
        raise RuntimeError("Failed to save " + path)
    unreal.log("NightShift: installed " + name)

build("M_ClerkSkin", True)
build("M_ClerkSleeve", False)
