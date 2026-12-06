"""Create the empty level that hosts the runtime park geometry."""
import unreal


PACKAGE = "/Game/Maps/OutdoorPark"

MATERIAL = "/Game/Materials/OutdoorParkPaint"
if not unreal.EditorAssetLibrary.does_asset_exist(MATERIAL):
    paint = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        "OutdoorParkPaint", "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew()
    )
    editor = unreal.MaterialEditingLibrary
    tint = editor.create_material_expression(paint, unreal.MaterialExpressionVectorParameter, -440, 0)
    tint.set_editor_property("parameter_name", "Tint")
    tint.set_editor_property("default_value", unreal.LinearColor(0.65, 0.57, 0.45, 1))
    roughness = editor.create_material_expression(paint, unreal.MaterialExpressionScalarParameter, -400, 190)
    roughness.set_editor_property("parameter_name", "Roughness")
    roughness.set_editor_property("default_value", 0.65)
    fill = editor.create_material_expression(paint, unreal.MaterialExpressionMultiply, -210, -130)
    fill.set_editor_property("const_b", 0.115)
    editor.connect_material_expressions(tint, "RGB", fill, "A")
    editor.connect_material_property(fill, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    editor.connect_material_property(tint, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
    editor.connect_material_property(roughness, "", unreal.MaterialProperty.MP_ROUGHNESS)
    editor.recompile_material(paint)
    if not unreal.EditorAssetLibrary.save_loaded_asset(paint):
        raise RuntimeError(f"Could not save {MATERIAL}")

if unreal.EditorAssetLibrary.does_asset_exist(PACKAGE):
    unreal.log("CHILDLIKE OUTDOOR PARK MAP READY")
else:
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if not levels.new_level(PACKAGE, is_partitioned_world=False):
        raise RuntimeError(f"Could not create {PACKAGE}")
    if not levels.save_current_level():
        raise RuntimeError(f"Could not save {PACKAGE}")
    unreal.log("CHILDLIKE OUTDOOR PARK MAP READY")
