"""Build a two-sided, distance-filtered contact grid for the dodgem pavilion."""
import unreal as ue

folder = "/Game/Materials"
name = "BumperContactGrid"
path = f"{folder}/{name}"
assets = ue.EditorAssetLibrary
graph = ue.MaterialEditingLibrary
material = assets.load_asset(path) if assets.does_asset_exist(path) else (
    ue.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, ue.Material, ue.MaterialFactoryNew())
)
graph.delete_all_material_expressions(material)
material.set_editor_property("blend_mode", ue.BlendMode.BLEND_MASKED)
material.set_editor_property("two_sided", True)
node = graph.create_material_expression(material, ue.MaterialExpressionCustom, -275, 0)
node.set_editor_property("output_type", ue.CustomMaterialOutputType.CMOT_FLOAT1)
node.set_editor_property("code", """
// Coordinates are metres in the panel. Remove wires when they become subpixel.
float2 Grid = UV / .24;
float2 Dist = abs(frac(Grid + .5) - .5);
float2 Footprint = max(fwidth(Grid), .001);
float2 Filament = (1 - smoothstep(.025, .026 + Footprint*.45, Dist))
    * (1 - smoothstep(.14, .39, Footprint));
return max(Filament.x, Filament.y);
""")
uv_input = ue.CustomInput()
uv_input.set_editor_property("input_name", "UV")
node.set_editor_property("inputs", [uv_input])
uv = graph.create_material_expression(material, ue.MaterialExpressionTextureCoordinate, -620, 0)
assert graph.connect_material_expressions(uv, "", node, "UV")
assert graph.connect_material_property(node, "", ue.MaterialProperty.MP_OPACITY_MASK)
paint = graph.create_material_expression(material, ue.MaterialExpressionConstant3Vector, -270, 200)
paint.set_editor_property("constant", ue.LinearColor(.082, .094, .092, 1))
assert graph.connect_material_property(paint, "", ue.MaterialProperty.MP_BASE_COLOR)
roughness = graph.create_material_expression(material, ue.MaterialExpressionConstant, -270, 390)
roughness.set_editor_property("r", .64)
assert graph.connect_material_property(roughness, "", ue.MaterialProperty.MP_ROUGHNESS)
graph.recompile_material(material)
assert assets.save_loaded_asset(material, only_if_is_dirty=False)
ue.log("CHILDLIKE BUMPER CONTACT GRID READY")
