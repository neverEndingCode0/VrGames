"""Import the revised carousel geometry with a lacquered paint material."""
import sys
from pathlib import Path

import unreal

sys.path.insert(0, str(Path(__file__).resolve().parent))
from import_coaster_train import import_ride_mesh


def carousel_paint(destination):
    assets = unreal.EditorAssetLibrary
    graph = unreal.MaterialEditingLibrary
    name = "M_CarouselPaint"
    texture = assets.load_asset(f"{destination}/CarouselHorse/Textures/CarouselHorse_basecolor")
    if not texture:
        raise RuntimeError("The original carousel paint texture is unavailable.")
    material = assets.load_asset(f"{destination}/{name}") if assets.does_asset_exist(f"{destination}/{name}") else (
        unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, destination, unreal.Material,
                                                               unreal.MaterialFactoryNew())
    )
    graph.delete_all_material_expressions(material)
    color = graph.create_material_expression(material, unreal.MaterialExpressionTextureSample, -620, 0)
    color.set_editor_property("texture", texture)
    uv = graph.create_material_expression(material, unreal.MaterialExpressionTextureCoordinate, -620, 340)
    finish = graph.create_material_expression(material, unreal.MaterialExpressionCustom, -290, 220)
    finish.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    finish.set_editor_property("code", """
float Value = dot(Paint.rgb,float3(.2126,.7152,.0722));
float Lacquer = smoothstep(.035,.49,Value);
float2 Strokes = float2(dot(UV,float2(1800.0,720.0)),dot(UV,float2(-430.0,1550.0)));
float Grain = sin(Strokes.x)*sin(Strokes.y);
float2 PixelWidth = fwidth(Strokes);
float Detail = 1.0-smoothstep(.55,2.5,max(PixelWidth.x,PixelWidth.y));
return lerp(.54,.36,Lacquer)+.028*Grain*Detail;
""")
    slots = []
    for label in ("Paint", "UV"):
        slot = unreal.CustomInput()
        slot.set_editor_property("input_name", label)
        slots.append(slot)
    finish.set_editor_property("inputs", slots)
    assert graph.connect_material_expressions(color, "RGB", finish, "Paint")
    assert graph.connect_material_expressions(uv, "", finish, "UV")
    assert graph.connect_material_property(color, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
    assert graph.connect_material_property(finish, "", unreal.MaterialProperty.MP_ROUGHNESS)
    graph.recompile_material(material)
    if not assets.save_loaded_asset(material, only_if_is_dirty=False):
        raise RuntimeError("Could not save the carousel paint material.")
    return material


folder = Path(unreal.Paths.project_dir()) / "Saved" / "CarouselFinish"
destination = "/Game/RealScenery/CarouselHorse"
mount = import_ride_mesh(folder, destination, "CarouselMount")
mount.set_material(0, carousel_paint(destination))
if not unreal.EditorAssetLibrary.save_loaded_asset(mount):
    raise RuntimeError("Could not save the painted carousel horse.")
unreal.log("CHILDLIKE CAROUSEL MOUNT AND PAINT READY")
