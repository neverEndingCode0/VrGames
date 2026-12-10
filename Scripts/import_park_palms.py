"""Import two fan palm variants and build mobile levels of detail."""
from pathlib import Path
import sys

import unreal

sys.path.insert(0, str(Path(__file__).resolve().parent))
from import_coaster_train import import_ride_mesh


def palm_material(destination, slot):
    editing = unreal.MaterialEditingLibrary
    assets = unreal.EditorAssetLibrary
    name = f"M_ParkPalm{slot}"
    path = f"{destination}/{name}"
    material = assets.load_asset(path) if assets.does_asset_exist(path) else None
    if not material:
        material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            name, destination, unreal.Material, unreal.MaterialFactoryNew())
    editing.delete_all_material_expressions(material)

    leaves = slot == "Fronds"
    material.set_editor_property("two_sided", leaves)
    material.set_editor_property("used_with_instanced_static_meshes", True)
    paint = editing.create_material_expression(material, unreal.MaterialExpressionVertexColor, -600, -90)
    base = paint
    if not leaves:
        uv = editing.create_material_expression(material, unreal.MaterialExpressionTextureCoordinate, -600, 95)
        base = editing.create_material_expression(material, unreal.MaterialExpressionCustom, -340, -90)
        base.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
        inputs = []
        for name in ("Paint", "UV"):
            parameter = unreal.CustomInput()
            parameter.set_editor_property("input_name", name)
            inputs.append(parameter)
        base.set_editor_property("inputs", inputs)
        base.set_editor_property("code", """
            float scar = 1 - smoothstep(.035, .125, abs(frac(UV.y * 7.2 + .16 * sin(UV.x * 37)) - .5));
            float fiber = .95 + .05 * sin(UV.x * 265 + sin(UV.y * 14));
            return Paint.rgb * fiber * (1 - .23 * scar);
        """)
        assert editing.connect_material_expressions(paint, "", base, "Paint")
        editing.connect_material_expressions(uv, "", base, "UV")
    assert editing.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)
    roughness = editing.create_material_expression(material, unreal.MaterialExpressionConstant, -420, 180)
    roughness.set_editor_property("r", .72 if leaves else .91)
    editing.connect_material_property(roughness, "", unreal.MaterialProperty.MP_ROUGHNESS)
    if leaves:
        backlight = editing.create_material_expression(material, unreal.MaterialExpressionMultiply, -290, -70)
        backlight.set_editor_property("const_b", .13)
        assert editing.connect_material_expressions(paint, "", backlight, "A")
        editing.connect_material_property(backlight, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    editing.recompile_material(material)
    if not assets.save_loaded_asset(material):
        raise RuntimeError(f"Could not save {path}")
    return material


def main():
    folder = Path(unreal.Paths.project_dir()) / "Saved" / "ParkPalmFinish"
    destination = "/Game/RealScenery/Palms"
    materials = {slot: palm_material(destination, slot) for slot in ("Trunk", "Fronds")}

    options = unreal.StaticMeshReductionOptions()
    options.set_editor_property("auto_compute_lod_screen_size", False)
    levels = []
    for triangles, screen_size in ((1., 1.), (.50, .24), (.22, .095)):
        lod = unreal.StaticMeshReductionSettings()
        lod.set_editor_property("percent_triangles", triangles)
        lod.set_editor_property("screen_size", screen_size)
        levels.append(lod)
    options.set_editor_property("reduction_settings", levels)
    editor = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    for variant in ("LayeredFanPalm1", "LayeredFanPalm2"):
        mesh = import_ride_mesh(folder, destination, variant)
        slots = [str(slot.get_editor_property("material_slot_name")) for slot in mesh.static_materials]
        if set(slots) != materials.keys():
            raise RuntimeError(f"Unexpected palm material slots in {variant}: {slots}")
        for index, slot in enumerate(slots):
            mesh.set_material(index, materials[slot])
        if editor.set_lods(mesh, options) != len(levels) or not unreal.EditorAssetLibrary.save_loaded_asset(mesh):
            raise RuntimeError(f"Could not save {variant} with its LODs")
        unreal.log(f"CHILDLIKE PARK PALM READY {variant}")


if __name__ == "__main__":
    main()
