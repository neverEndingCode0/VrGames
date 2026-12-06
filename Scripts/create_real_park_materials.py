"""Import the real park's surface artwork and build its world-space materials."""
from pathlib import Path

import unreal


def enable_park_instancing(material):
    if material.get_editor_property("used_with_instanced_static_meshes"):
        return
    material.set_editor_property("used_with_instanced_static_meshes", True)
    unreal.MaterialEditingLibrary.recompile_material(material)
    if not unreal.EditorAssetLibrary.save_loaded_asset(material):
        raise RuntimeError(f"Could not save {material.get_path_name()}")


def make_paving():
    source = Path(unreal.Paths.project_dir()).resolve() / "Design/RealPark/Textures/park-pavers.png"
    destination = "/Game/Materials"
    texture_package = f"{destination}/T_RealParkPavers"
    material_package = f"{destination}/RealParkPavers"
    assets = unreal.EditorAssetLibrary
    if assets.does_asset_exist(material_package):
        enable_park_instancing(assets.load_asset(material_package))
        unreal.log("CHILDLIKE REAL PARK MATERIALS READY")
        return
    if not source.is_file():
        raise RuntimeError(f"Missing paving artwork: {source}")

    tools = unreal.AssetToolsHelpers.get_asset_tools()
    if not assets.does_asset_exist(texture_package):
        task = unreal.AssetImportTask()
        task.filename = str(source)
        task.destination_path = destination
        task.destination_name = "T_RealParkPavers"
        task.automated = True
        task.save = True
        tools.import_asset_tasks([task])
    texture = assets.load_asset(texture_package)
    if not texture:
        raise RuntimeError(f"Could not import {texture_package}")

    graph = unreal.MaterialEditingLibrary
    material = tools.create_asset("RealParkPavers", destination, unreal.Material, unreal.MaterialFactoryNew())
    material.set_editor_property("used_with_instanced_static_meshes", True)
    position = graph.create_material_expression(material, unreal.MaterialExpressionWorldPosition, -720, 0)
    mask = graph.create_material_expression(material, unreal.MaterialExpressionComponentMask, -555, 0)
    mask.set_editor_property("r", True)
    mask.set_editor_property("g", True)
    uv = graph.create_material_expression(material, unreal.MaterialExpressionMultiply, -390, 0)
    uv.set_editor_property("const_b", 1 / 240.0)
    sample = graph.create_material_expression(material, unreal.MaterialExpressionTextureSample, -225, 0)
    sample.texture = texture
    tone = graph.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -220, 242)
    tone.set_editor_property("parameter_name", "Tint")
    tone.set_editor_property("default_value", unreal.LinearColor(1, 1, 1, 1))
    tinted = graph.create_material_expression(material, unreal.MaterialExpressionMultiply, -36, 40)
    rough = graph.create_material_expression(material, unreal.MaterialExpressionConstant, -36, 275)
    rough.set_editor_property("r", 0.82)
    links = (
        (position, "", mask, ""),
        (mask, "", uv, "A"),
        (uv, "", sample, "UVs"),
        (sample, "", tinted, "A"),
        (tone, "", tinted, "B"),
    )
    for src, output, dest, slot in links:
        if not graph.connect_material_expressions(src, output, dest, slot):
            raise RuntimeError(f"Could not wire {dest.get_class().get_name()}.{slot}")
    graph.connect_material_property(tinted, "", unreal.MaterialProperty.MP_BASE_COLOR)
    graph.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    graph.recompile_material(material)
    if not assets.save_loaded_asset(material):
        raise RuntimeError(f"Could not save {material_package}")
    unreal.log("CHILDLIKE REAL PARK MATERIALS READY")


make_paving()
for name in ("ToySurface", "WorkshopOak", "InterfaceSurface"):
    enable_park_instancing(unreal.EditorAssetLibrary.load_asset(f"/Game/Materials/{name}"))
