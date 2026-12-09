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


def make_lagoon_water():
    folder = "/Game/Materials/ParkWaterEffects"
    name = "LagoonWater"
    path = f"{folder}/{name}"
    assets = unreal.EditorAssetLibrary
    graph = unreal.MaterialEditingLibrary
    material = assets.load_asset(path) if assets.does_asset_exist(path) else (
        unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            name, folder, unreal.Material, unreal.MaterialFactoryNew()
        )
    )
    graph.delete_all_material_expressions(material)
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    water = graph.create_material_expression(material, unreal.MaterialExpressionCustom, -210, 0)
    water.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    water.set_editor_property("code", """
float2 P = World.xy * .01;
float Gust = sin(dot(P,float2(.19,.23)) + Seconds*.43);
float A = sin(dot(P,float2(.88,1.73)) - Seconds*1.13 + .85*Gust);
float B = sin(dot(P,float2(-2.71,.93)) - Seconds*.81 + .45*A);
float C = sin(dot(P,float2(3.11,-3.37)) + Seconds*1.52);
float2 Slope = .065*A*float2(.44,.89) + .033*B*float2(-.94,.34) + .022*C*float2(.68,-.73);
float3 N = normalize(float3(Slope,1.0));
float3 V = normalize(View);
float Up = saturate(reflect(-V,N).z);
float Fresnel = .02 + .76*pow(1.0-saturate(dot(V,N)), 4.0);
float3 Body = float3(.034,.083,.065) * (.98 + .045*Gust + .029*A);
float3 Sky = lerp(float3(.39,.48,.52), float3(.24,.36,.49), sqrt(Up));
float3 HalfLight = normalize(V + normalize(float3(-.65,-.44,.62)));
float Glint = .31*pow(saturate(dot(N,HalfLight)), 70.0);
return lerp(Body,Sky,Fresnel) + Glint*float3(1.0,.87,.66);
""")
    inputs = [
        ("World", unreal.MaterialExpressionWorldPosition),
        ("Seconds", unreal.MaterialExpressionTime),
        ("View", unreal.MaterialExpressionCameraVectorWS),
    ]
    slots = []
    for label, _ in inputs:
        slot = unreal.CustomInput()
        slot.set_editor_property("input_name", label)
        slots.append(slot)
    water.set_editor_property("inputs", slots)
    for index, (label, kind) in enumerate(inputs):
        node = graph.create_material_expression(material, kind, -550, index * 138)
        assert graph.connect_material_expressions(node, "", water, label)
    assert graph.connect_material_property(water, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    graph.recompile_material(material)
    assert assets.save_loaded_asset(material, only_if_is_dirty=False)
    unreal.log("CHILDLIKE LAGOON WATER READY")


def make_bumper_materials():
    assets = unreal.EditorAssetLibrary
    graph = unreal.MaterialEditingLibrary
    factory = unreal.AssetToolsHelpers.get_asset_tools()
    folder = "/Game/Materials"

    def material(name):
        path = f"{folder}/{name}"
        result = assets.load_asset(path) if assets.does_asset_exist(path) else (
            factory.create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())
        )
        graph.delete_all_material_expressions(result)
        return result

    def custom(mat, code, inputs):
        node = graph.create_material_expression(mat, unreal.MaterialExpressionCustom, -190, 0)
        node.set_editor_property("code", code)
        node.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
        arguments = []
        for name, _ in inputs:
            argument = unreal.CustomInput()
            argument.set_editor_property("input_name", name)
            arguments.append(argument)
        node.set_editor_property("inputs", arguments)
        for name, source in inputs:
            assert graph.connect_material_expressions(source, "", node, name)
        assert graph.connect_material_property(node, "", unreal.MaterialProperty.MP_BASE_COLOR)

    def save(mat, roughness, metallic):
        for index, (prop, value) in enumerate((
            (unreal.MaterialProperty.MP_ROUGHNESS, roughness),
            (unreal.MaterialProperty.MP_METALLIC, metallic)
        )):
            constant = graph.create_material_expression(mat, unreal.MaterialExpressionConstant, 30, 160+index*100)
            constant.set_editor_property("r", value)
            assert graph.connect_material_property(constant, "", prop)
        graph.recompile_material(mat)
        assert assets.save_loaded_asset(mat, only_if_is_dirty=False)

    car = material("ParkBumperCarPaint")
    body = graph.create_material_expression(car, unreal.MaterialExpressionTextureSample, -566, -100)
    body.texture = assets.load_asset("/Game/RealScenery/BumperCar/BumperCar/Textures/BumperCar_basecolor")
    paint = graph.create_material_expression(car, unreal.MaterialExpressionVectorParameter, -566, 156)
    paint.set_editor_property("parameter_name", "Paint")
    paint.set_editor_property("default_value", unreal.LinearColor(.83,.38,.045,1))
    custom(car, """
float Yellow = smoothstep(.06,.25,Source.g-Source.b) * smoothstep(.09,.25,Source.r-Source.b);
float Highlight = smoothstep(.47,.93,Source.g);
float Lighting = lerp(.31,1.03,saturate(Source.g*1.55));
float3 Lacquer = Paint.rgb*Lighting + Highlight*float3(.11,.105,.088);
return lerp(Source,Lacquer,Yellow*.92);
""", [("Source",body),("Paint",paint)])
    save(car,.39,.21)

    floor = material("ParkBumperFloor")
    world = graph.create_material_expression(floor, unreal.MaterialExpressionWorldPosition, -605, 0)
    custom(floor, """
float2 P = World.xy*.01;
float2 Panels = P / float2(1.35,2.25);
float2 Local = frac(Panels);
float2 Edge = min(Local,1.0-Local);
float Seam = smoothstep(.004,.017,min(Edge.x,Edge.y));
float Panel = frac(sin(dot(floor(Panels),float2(65.31,13.17)))*423.735);
float Scour = sin(P.x*24.1+sin(P.y*1.6)*4.8) * sin(P.y*13.2+P.x*6.1);
float Arc = sin(length((P + float2(0.6,-1.1))*float2(1,.77))*20.3);
float Value = (.102 + Panel*.021 + Scour*.013 + .013*Arc) * lerp(.47,1.0,Seam);
return Value * float3(.87,.95,1.01);
""", [("World",world)])
    save(floor,.57,.46)
    unreal.log("CHILDLIKE BUMPER MATERIALS READY")


make_paving()
make_lagoon_water()
make_bumper_materials()
for name in ("ToySurface", "WorkshopOak", "InterfaceSurface"):
    enable_park_instancing(unreal.EditorAssetLibrary.load_asset(f"/Game/Materials/{name}"))
