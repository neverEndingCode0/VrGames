"""Import the mobile broadleaf mesh and its texture-backed Unreal materials."""
from pathlib import Path
import sys

import unreal

sys.path.insert(0, str(Path(__file__).resolve().parent))
from import_coaster_train import import_ride_mesh


def import_texture(path, destination, name):
    task = unreal.AssetImportTask()
    task.filename = str(path)
    task.destination_path = destination
    task.destination_name = name
    task.automated = True
    task.replace_existing = True
    task.save = True
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    texture = unreal.EditorAssetLibrary.load_asset(f"{destination}/{name}")
    if not isinstance(texture, unreal.Texture2D):
        raise RuntimeError(f"Could not import {path}")
    return texture


def tree_material(texture, destination, name, masked=False):
    library = unreal.MaterialEditingLibrary
    assets = unreal.EditorAssetLibrary
    path = f"{destination}/{name}"
    material = assets.load_asset(path) if assets.does_asset_exist(path) else None
    if not material:
        material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            name, destination, unreal.Material, unreal.MaterialFactoryNew())
    library.delete_all_material_expressions(material)
    material.set_editor_property("two_sided", masked)
    material.set_editor_property("used_with_instanced_static_meshes", True)
    if masked:
        material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
        material.set_editor_property("opacity_mask_clip_value", .42)

    sample = library.create_material_expression(material, unreal.MaterialExpressionTextureSample, -490, -70)
    sample.set_editor_property("texture", texture)
    color = sample
    color_output = "RGB"
    if masked:
        tint = library.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -490, -215)
        tint.set_editor_property("parameter_name", "Tint")
        tint.set_editor_property("default_value", unreal.LinearColor(1, 1, 1, 1))
        color = library.create_material_expression(material, unreal.MaterialExpressionMultiply, -235, -65)
        assert library.connect_material_expressions(sample, "RGB", color, "A")
        assert library.connect_material_expressions(tint, "", color, "B")
        color_output = ""
    assert library.connect_material_property(color, color_output, unreal.MaterialProperty.MP_BASE_COLOR)
    roughness = library.create_material_expression(material, unreal.MaterialExpressionConstant, -450, 140)
    roughness.set_editor_property("r", .84 if masked else .91)
    library.connect_material_property(roughness, "", unreal.MaterialProperty.MP_ROUGHNESS)
    if masked:
        library.connect_material_property(sample, "A", unreal.MaterialProperty.MP_OPACITY_MASK)
        fill = library.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -470, -285)
        fill.set_editor_property("parameter_name", "CanopyFill")
        fill.set_editor_property("default_value", .18)
        backlight = library.create_material_expression(material, unreal.MaterialExpressionMultiply, -230, -120)
        assert library.connect_material_expressions(color, color_output, backlight, "A")
        assert library.connect_material_expressions(fill, "", backlight, "B")
        library.connect_material_property(backlight, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    library.recompile_material(material)
    if not assets.save_loaded_asset(material):
        raise RuntimeError(f"Could not save {path}")
    return material


def update_lods(mesh):
    options = unreal.StaticMeshReductionOptions()
    options.set_editor_property("auto_compute_lod_screen_size", False)
    levels = []
    for triangles, screen_size in ((1.0, 1.0), (.52, .24), (.24, .09), (.11, .035)):
        lod = unreal.StaticMeshReductionSettings()
        lod.set_editor_property("percent_triangles", triangles)
        lod.set_editor_property("screen_size", screen_size)
        levels.append(lod)
    options.set_editor_property("reduction_settings", levels)
    editor = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    if editor.set_lods(mesh, options) != len(levels):
        raise RuntimeError("Could not create the broadleaf detail levels")
    if len(mesh.static_materials) != 3 or not unreal.EditorAssetLibrary.save_loaded_asset(mesh):
        raise RuntimeError("Could not save the broadleaf mesh with its three material slots")
    unreal.log(f"CHILDLIKE BROADLEAF LOD VERTICES {[editor.get_number_verts(mesh, i) for i in range(len(levels))]}")
    unreal.log("CHILDLIKE PARK BROADLEAF READY")


def main():
    project = Path(unreal.Paths.project_dir())
    folder = project / "Saved" / "ParkTreeFinish"
    source = project / "Saved" / "RealSceneSources" / "tree_small_02" / "textures"
    destination = "/Game/RealScenery/Foliage"
    files = {"Trunk": source / "tree_small_02_diff_1k.jpg",
             "Branches": source / "tree_small_02_branch_diff_1k.jpg",
             "Leaves": folder / "BroadleafTwigs.png"}
    mesh = import_ride_mesh(folder, destination, "ParkBroadleaf")
    materials = mesh.get_editor_property("static_materials")
    for index, slot in enumerate(materials):
        name = str(slot.get_editor_property("material_slot_name"))
        if name not in files:
            raise RuntimeError(f"Unrecognized tree material slot {name}")
        texture = import_texture(files[name], destination, f"T_Broadleaf{name}")
        mesh.set_material(index, tree_material(texture, destination, f"M_Broadleaf{name}", name == "Leaves"))
    update_lods(mesh)


if __name__ == "__main__":
    arguments = unreal.SystemLibrary.get_command_line().split()
    if "-ChildlikeTintableTreeLeaves" in arguments:
        destination = "/Game/RealScenery/Foliage"
        texture = unreal.EditorAssetLibrary.load_asset(f"{destination}/T_BroadleafLeaves")
        if not isinstance(texture, unreal.Texture2D):
            raise RuntimeError("Import the broadleaf atlas before updating its material")
        tree_material(texture, destination, "M_BroadleafLeaves", True)
        unreal.log("CHILDLIKE TINTABLE TREE LEAVES READY")
    elif "-ChildlikeUpdateTreeLODs" in arguments:
        mesh = unreal.EditorAssetLibrary.load_asset("/Game/RealScenery/Foliage/ParkBroadleaf")
        if not isinstance(mesh, unreal.StaticMesh):
            raise RuntimeError("Import ParkBroadleaf before updating its detail levels")
        update_lods(mesh)
    else:
        main()
