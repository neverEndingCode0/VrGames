"""Build the roller coaster lift chain material with the Unreal Python commandlet."""
import unreal as ue

folder = "/Game/Materials"
name = "CoasterLiftChain"
path = f"{folder}/{name}"
assets = ue.EditorAssetLibrary
graph = ue.MaterialEditingLibrary
material = assets.load_asset(path) if assets.does_asset_exist(path) else (
    ue.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, ue.Material, ue.MaterialFactoryNew())
)
graph.delete_all_material_expressions(material)
node = graph.create_material_expression(material, ue.MaterialExpressionCustom, -260, 0)
node.set_editor_property("output_type", ue.CustomMaterialOutputType.CMOT_FLOAT3)
node.set_editor_property("code", """
// X measures chain travel in metres, Y across the trough.
float Along = UV.x - Seconds * Speed;
float Link = abs(frac(Along / .23) - .5) * 2.0;
float Edge = abs(UV.y - .5) * 2.0;
float Plate = (1-smoothstep(.75,.90,Link)) * smoothstep(.30,.43,Edge);
float Pin = (1-smoothstep(.12,.25,Link)) * (1-smoothstep(.85,.97,Edge));
return lerp(float3(.035,.037,.034),float3(.34,.29,.19),saturate(Plate*.77+Pin*.78));
""")
inputs = []
for label in ("UV", "Seconds", "Speed"):
    entry = ue.CustomInput()
    entry.set_editor_property("input_name", label)
    inputs.append(entry)
node.set_editor_property("inputs", inputs)
for i, (label, typ) in enumerate((
    ("UV", ue.MaterialExpressionTextureCoordinate),
    ("Seconds", ue.MaterialExpressionTime),
    ("Speed", ue.MaterialExpressionScalarParameter),
)):
    source = graph.create_material_expression(material, typ, -600, i*152)
    if label == "Speed":
        source.set_editor_property("parameter_name", label)
        source.set_editor_property("default_value", 6.45)
    assert graph.connect_material_expressions(source, "", node, label)
assert graph.connect_material_property(node, "", ue.MaterialProperty.MP_BASE_COLOR)
roughness = graph.create_material_expression(material, ue.MaterialExpressionConstant, -260, 280)
roughness.set_editor_property("r", .54)
assert graph.connect_material_property(roughness, "", ue.MaterialProperty.MP_ROUGHNESS)
graph.recompile_material(material)
assert assets.save_loaded_asset(material, only_if_is_dirty=False)
ue.log("CHILDLIKE COASTER LIFT MATERIAL READY")
