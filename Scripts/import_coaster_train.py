"""Import the Blender-baked body and restraint with their common rail-space origin."""
from pathlib import Path

import unreal


def import_ride_mesh(folder, destination, name):
    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    task = unreal.AssetImportTask()
    task.filename = str(folder / f"{name}.fbx")
    task.destination_path = destination
    task.destination_name = name
    task.automated = True
    task.replace_existing = True
    task.save = True

    options = unreal.FbxImportUI()
    options.automated_import_should_detect_type = False
    options.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
    options.import_mesh = True
    options.import_materials = False
    options.import_textures = False
    mesh_options = options.static_mesh_import_data
    mesh_options.combine_meshes = True
    mesh_options.auto_generate_collision = False
    mesh_options.generate_lightmap_u_vs = False
    mesh_options.normal_import_method = unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS
    task.options = options
    asset_tools.import_asset_tasks([task])

    mesh = unreal.EditorAssetLibrary.load_asset(f"{destination}/{name}")
    if not mesh:
        raise RuntimeError(f"Unreal did not import {name}: {task.get_editor_property('imported_object_paths')}")
    bounds = mesh.get_bounds()
    slots = [str(slot.get_editor_property("material_slot_name")) for slot in mesh.static_materials]
    unreal.log(f"CHILDLIKE RIDE MESH {name} {bounds.origin} {bounds.box_extent} {slots}")
    return mesh


def main():
    folder = Path(unreal.Paths.project_dir()) / "Saved" / "CoasterTrain"
    for name in ("CoasterTrainBody", "CoasterRestraint"):
        import_ride_mesh(folder, "/Game/RealScenery/CoasterTrain", name)


if __name__ == "__main__":
    main()
