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
    material = assets.load_asset(material_package) if assets.does_asset_exist(material_package) else (
        tools.create_asset("RealParkPavers", destination, unreal.Material, unreal.MaterialFactoryNew())
    )
    graph.delete_all_material_expressions(material)
    material.set_editor_property("used_with_instanced_static_meshes", True)

    position = graph.create_material_expression(material, unreal.MaterialExpressionWorldPosition, -710, 0)
    atlas = graph.create_material_expression(material, unreal.MaterialExpressionTextureObject, -710, 130)
    atlas.set_editor_property("texture", texture)
    tone = graph.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -710, 260)
    tone.set_editor_property("parameter_name", "Tint")
    tone.set_editor_property("default_value", unreal.LinearColor(1, 1, 1, 1))

    layout = graph.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -710, 390)
    layout.set_editor_property("parameter_name", "CircularPlaza")

    surface = graph.create_material_expression(material, unreal.MaterialExpressionCustom, -350, 0)
    surface.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    surface.set_editor_property("code", """
// Keep the physical running bond. Select a different intact stone for each slot.
float2 Q = World.xy / float2(40.0,20.0);
float Row = floor(Q.y);
float2 Layout = Q + float2(frac(Row * .5),0);
float2 GradX = ddx(Q), GradY = ddy(Q);
float2 PlanX = ddx(World.xy), PlanY = ddy(World.xy);
float Courses = 0.0;
float Band = 0.0;
if (CircularPlaza > .5)
{
    const float Tau = 6.283185307;
    float Radius = max(length(World.xy),1.0);
    float2 Out = World.xy / Radius;
    float2 Across = float2(-Out.y,Out.x);
    float Radial = (Radius - 635.0) / 24.0;
    Courses = floor(Radial);
    float MidRadius = max(12.0,635.0+(Courses+.5)*24.0);
    float Stones = max(4.0,round(Tau*MidRadius/43.0));
    float Turn = atan2(Out.y,Out.x) / Tau + .5;
    Layout = float2(Turn*Stones + frac(Courses*.5),Radial);
    float TangentWidth = Tau*Radius/Stones;
    GradX = float2(dot(PlanX,Across)/TangentWidth,dot(PlanX,Out)/24.0);
    GradY = float2(dot(PlanY,Across)/TangentWidth,dot(PlanY,Out)/24.0);
    // Adjacent stones use the same slot numbering across the angular seam.
    Layout.x -= floor(Layout.x/Stones)*Stones;
    Band = (Courses == 5 || Courses == 17 || Courses == 18 || Courses == 43 || Courses == 57);
}
float2 Id = floor(Layout);
float2 Inside = frac(Layout);
float3 Hash = frac(float3(Id.xyx) * float3(.1031,.1030,.0973));
Hash += dot(Hash, Hash.yzx + 33.33);
float3 Random = frac((Hash.xxy + Hash.yzz) * Hash.zyx);
float AtlasRow = floor(Random.x * 12.0);
float AtlasColumn = 1.0 + floor(Random.y * 4.0);
float2 AtlasUV = (float2(AtlasColumn + frac(AtlasRow*.5),AtlasRow) + Inside) / float2(6,12);

// Gradients from the continuous coordinates avoid blurred seams between atlas selections.
float3 Stone = Texture2DSampleGrad(Pavers,PaversSampler,AtlasUV,GradX/float2(6,12),GradY/float2(6,12)).rgb;
float Grey = dot(Stone,float3(.2126,.7152,.0722));
float2 Footprint = abs(GradX)+abs(GradY);
float Close = 1.0 - smoothstep(.33,1.28,max(Footprint.x,Footprint.y));
float Mortar = 0.0;
if (CircularPlaza > .5)
{
    float2 Edge = min(Inside,1-Inside);
    float2 Filter = clamp(Footprint*.5,.001,.25);
    float2 Joint = 1.0-smoothstep(float2(.011,.019)-Filter,float2(.016,.028)+Filter,Edge);
    Mortar = max(Joint.x,Joint.y)*Close;
}
float Wear = saturate(.48 + .24*sin(dot(World.xy,float2(.0017,.0011)) +
    sin(World.y*.0019)) + .19*sin(dot(World.xy,float2(-.0031,.0044))));
float3 Warm = lerp(float3(.91,.94,.98),float3(1.09,1.01,.92),Wear);
Stone = lerp(Grey.xxx,Stone,.74) * Warm * lerp(.87,1.10,Wear);
Stone *= 1.0 + (Random.z - .5) * .16 * Close;
float Roughness = lerp(.74,.91,Wear) + (Random.y-.5)*.055*Close;
Stone *= lerp(float3(1,1,1),float3(.58,.64,.66),Band);
Stone = lerp(Stone,Stone*.50+float3(.035,.030,.023),Mortar*.60);
return float4(Stone * Tint.rgb,lerp(Roughness,.95,Mortar));
""")
    inputs = []
    for label in ("World", "Pavers", "Tint", "CircularPlaza"):
        argument = unreal.CustomInput()
        argument.set_editor_property("input_name", label)
        inputs.append(argument)
    surface.set_editor_property("inputs", inputs)
    for label, src in (("World", position), ("Pavers", atlas), ("Tint", tone), ("CircularPlaza", layout)):
        assert graph.connect_material_expressions(src, "", surface, label)

    color = graph.create_material_expression(material, unreal.MaterialExpressionComponentMask, 10, 0)
    rough = graph.create_material_expression(material, unreal.MaterialExpressionComponentMask, 10, 160)
    for mask, rgb, alpha in ((color, True, False), (rough, False, True)):
        for channel in ("r", "g", "b"):
            mask.set_editor_property(channel, rgb)
        mask.set_editor_property("a", alpha)
        assert graph.connect_material_expressions(surface, "", mask, "")
    assert graph.connect_material_property(color, "", unreal.MaterialProperty.MP_BASE_COLOR)
    assert graph.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    graph.recompile_material(material)
    if not assets.save_loaded_asset(material, only_if_is_dirty=False):
        raise RuntimeError(f"Could not save {material_package}")
    unreal.log("CHILDLIKE REAL PARK MATERIALS READY")


def make_lagoon_water(reflective=False):
    folder = "/Game/Materials/ParkWaterEffects"
    name = "LagoonReflection" if reflective else "LagoonWater"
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
    code = """
float2 P = World.xy * .01;
float Wind = sin(dot(P,float2(.16,.11)) + Seconds*.41);
float Drift = sin(dot(P,float2(-.28,.20)) - Seconds*.24);
float A = sin(dot(P,float2(2.15,3.84)) - Seconds*1.61 + 1.49*Wind);
float B = sin(dot(P,float2(-3.72,2.41)) - Seconds*1.07 + 1.35*Drift);
float C = sin(dot(P,float2(5.71,-5.32)) + Seconds*1.62 + .49*A);
float2 Slope = .037*A*float2(.41,.91) + .026*B*float2(-.81,.59) + .012*C*float2(.73,-.68);
float3 N = normalize(float3(Slope,1.0));
float3 V = normalize(View);
float3 Reflected = reflect(-V,N);
float Up = saturate(Reflected.z);
float Fresnel = .04 + .63*pow(1.0-saturate(dot(V,N)), 4.1);
float3 Body = float3(.026,.079,.064) * (1.0+.095*Wind+.061*Drift+.018*C);
float Haze = smoothstep(.0,.49,Up);
float3 Sky = lerp(float3(.29,.38,.42),float3(.112,.22,.34),Haze);
float Cloud = sin(dot(Reflected.xy,float2(3.2,7.6))) * sin(dot(Reflected.xy,float2(-9.1,2.9)));
Sky += .065 * smoothstep(.19,.81,Cloud) * Haze;
float3 HalfLight = normalize(V+normalize(float3(-.65,-.44,.62)));
float Glint = .075*pow(saturate(dot(N,HalfLight)),126.0);
float3 Color = lerp(Body,Sky,Fresnel) + Glint*float3(1,.89,.70);
"""
    if reflective:
        code += """
float Shallow = 1.0-smoothstep(.015,.93,ShoreDepth);
float BottomLight = .86+.11*Wind+.06*A*B;
float3 Shelf = float3(.081,.137,.095)*BottomLight;
Color += (Shelf-Body)*Shallow*(1-Fresnel);
Body = lerp(Body,Shelf,Shallow);
if (CaptureWeight > 0.001)
{
    float3 Ray = World - CaptureOrigin.xyz;
    float Depth = dot(Ray,CaptureForward.xyz);
    float2 Plane = float2(dot(Ray,CaptureRight.xyz),-dot(Ray,CaptureUp.xyz));
    float2 UV = .5 + Plane/max(Depth,1.0);
    UV += Slope * float2(.060,.096);
    float2 Margin = min(UV,1-UV);
    float InFrame = smoothstep(.013,.065,min(Margin.x,Margin.y)) * saturate(Depth*.05);
    float3 Scene = Texture2DSample(ReflectionTex,ReflectionTexSampler,saturate(UV)).rgb;
    float3 ReflectedColor = Scene*float3(.84,.93,.91) + float3(.009,.022,.019);
    Color = lerp(Color,lerp(Body,ReflectedColor,Fresnel),CaptureWeight * InFrame * .85);
}
"""
    water.set_editor_property("code", code + "return Color;")
    inputs = [
        ("World", unreal.MaterialExpressionWorldPosition),
        ("Seconds", unreal.MaterialExpressionTime),
        ("View", unreal.MaterialExpressionCameraVectorWS),
    ]
    if reflective:
        inputs.extend((label, unreal.MaterialExpressionVectorParameter)
                      for label in ("CaptureOrigin", "CaptureForward", "CaptureRight", "CaptureUp"))
        inputs.extend((("CaptureWeight", unreal.MaterialExpressionScalarParameter),
                       ("ReflectionTex", unreal.MaterialExpressionTextureObjectParameter),
                       ("ShoreDepth", unreal.MaterialExpressionVertexColor)))
    slots = []
    for label, _ in inputs:
        slot = unreal.CustomInput()
        slot.set_editor_property("input_name", label)
        slots.append(slot)
    water.set_editor_property("inputs", slots)
    for index, (label, kind) in enumerate(inputs):
        node = graph.create_material_expression(material, kind, -550, index * 138)
        if label.startswith("Capture") or label == "ReflectionTex":
            node.set_editor_property("parameter_name", label)
        if label == "ReflectionTex":
            node.texture = assets.load_asset("/Engine/EngineResources/DefaultTexture.DefaultTexture")
        assert graph.connect_material_expressions(node, "R" if label == "ShoreDepth" else "", water, label)
    assert graph.connect_material_property(water, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    graph.recompile_material(material)
    assert assets.save_loaded_asset(material, only_if_is_dirty=False)
    unreal.log("CHILDLIKE LAGOON WATER READY")


def make_bumper_materials(floor_only=False):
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

    def custom(mat, code, inputs, output=unreal.MaterialProperty.MP_BASE_COLOR):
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
        assert graph.connect_material_property(node, "", output)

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

    if not floor_only:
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
    coordinates = graph.create_material_expression(floor, unreal.MaterialExpressionTextureCoordinate, -605, 130)
    custom(floor, """
float2 P = World.xy*.01;
float2 PanelSize = float2(1.39,2.26);
float2 PanelUV = UV * 10.0;
PanelUV.y += .5 * fmod(floor(PanelUV.x),2.0);
float2 Local = frac(PanelUV);
float2 Edge = min(Local,1.0-Local) * PanelSize;
float Footprint = max(fwidth(P.x),fwidth(P.y));
float Joint = (1-smoothstep(.002,.006+Footprint,min(Edge.x,Edge.y)))
    * (1-smoothstep(.012,.06,Footprint));
float Panel = frac(sin(dot(floor(PanelUV),float2(65.31,13.17)))*423.735);
float2 Rivet = float2(abs(Edge.x-.022),abs(Edge.y-.023));
float Fastener = (1-smoothstep(.006,.011+Footprint,length(Rivet)))
    * (1-smoothstep(.010,.045,Footprint));
float Use = smoothstep(.1,.95,sin(P.x*.78+P.y*.49) * cos(P.y*.93-P.x*.35)*.5+.5);
float Brush = sin(P.x*23.0+P.y*2.0+sin(P.y*2.8)*1.7) * sin(P.y*8.6-P.x*.86);
float Trail = sin(P.x*4.1+P.y*9.0+sin(P.y*.82+P.x*.72)*3.4);
float Rubber = smoothstep(.60,.98,Trail) * Use;
float Detail = 1-smoothstep(.045,.19,Footprint);
float Value = .145 + .021*Panel + .035*Use + .015*Brush*Detail
    - .038*Rubber*Detail - .067*Joint + .077*Fastener;
return Value * float3(.92,.98,1.03);
""", [("World",world),("UV",coordinates)])
    viewer = graph.create_material_expression(floor, unreal.MaterialExpressionCameraPositionWS, -605, 295)
    center = graph.create_material_expression(floor, unreal.MaterialExpressionVectorParameter, -605, 430)
    center.set_editor_property("parameter_name", "ArenaCenter")
    custom(floor, """
// Project the six strip luminaires onto the floor's mirror plane and blur their edges.
float3 ToEye = (Viewer - World) * .01;
float2 FloorPoint = (World.xy - ArenaCenter.xy) * .01;
float2 Strike = FloorPoint - ToEye.xy * (4.16 / max(.18,ToEye.z));
float2 Lamp = float2(Strike.x > 0 ? 4.60 : -4.60, clamp(round(Strike.y / 8.02),-1,1)*8.02);
float2 Edge = abs(Strike-Lamp) - float2(1.09,.095);
float Blur = .13 + .026*length(ToEye.xy);
float Coverage = 1.0-smoothstep(-.025,Blur,max(Edge.x,Edge.y));
float Grazing = 1.0-saturate(ToEye.z/max(.1,length(ToEye)));
return float3(.19,.184,.159)*Coverage*(.45+.55*Grazing);
""", [("World",world),("Viewer",viewer),("ArenaCenter",center)], unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    save(floor,.46,.43)
    unreal.log("CHILDLIKE BUMPER MATERIALS READY")


def make_park_control_text():
    assets = unreal.EditorAssetLibrary
    name, folder = "ParkControlText", "/Game/Materials"
    if assets.does_asset_exist(f"{folder}/{name}"):
        return
    template = unreal.load_asset("/Engine/EngineMaterials/UnlitText.UnlitText")
    material = unreal.AssetToolsHelpers.get_asset_tools().duplicate_asset(name, folder, template)
    if not material or not assets.save_loaded_asset(material, only_if_is_dirty=False):
        raise RuntimeError("Could not save the unlit ride label material")


def make_meadow():
    assets = unreal.EditorAssetLibrary
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    graph = unreal.MaterialEditingLibrary
    folder = "/Game/Materials/ParkGround"
    source = Path(__file__).resolve().parents[1] / "Saved/Meadow"

    def texture(filename, suffix, normal=False):
        name = f"T_Meadow{suffix}"
        package = f"{folder}/{name}"
        if not assets.does_asset_exist(package):
            task = unreal.AssetImportTask()
            task.filename = str(source / filename)
            task.destination_path = folder
            task.destination_name = name
            task.automated = True
            tools.import_asset_tasks([task])
        result = assets.load_asset(package)
        if not result:
            raise RuntimeError(f"Could not import {filename}")
        if normal:
            result.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
            result.set_editor_property("flip_green_channel", True)
            result.set_editor_property("srgb", False)
        if not assets.save_loaded_asset(result, only_if_is_dirty=False):
            raise RuntimeError(f"Could not save {package}")
        return result

    name = "M_Meadow"
    package = f"{folder}/{name}"
    material = assets.load_asset(package) if assets.does_asset_exist(package) else tools.create_asset(
        name, folder, unreal.Material, unreal.MaterialFactoryNew()
    )
    graph.delete_all_material_expressions(material)
    material.set_editor_property("used_with_instanced_static_meshes", True)

    def node(kind, x, y):
        return graph.create_material_expression(material, kind, x, y)

    def wire(src, dst, slot):
        if not graph.connect_material_expressions(src, "", dst, slot):
            raise RuntimeError(f"Could not connect meadow {slot}")

    def custom(code, sources, x, y):
        result = node(unreal.MaterialExpressionCustom, x, y)
        result.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
        result.set_editor_property("code", code)
        inputs = []
        for label, _ in sources:
            item = unreal.CustomInput()
            item.set_editor_property("input_name", label)
            inputs.append(item)
        result.set_editor_property("inputs", inputs)
        for label, src in sources:
            wire(src, result, label)
        return result

    world = node(unreal.MaterialExpressionWorldPosition, -960, 0)
    view = node(unreal.MaterialExpressionCameraPositionWS, -960, -210)
    mask = node(unreal.MaterialExpressionComponentMask, -775, 0)
    mask.set_editor_property("r", True)
    mask.set_editor_property("g", True)
    wire(world, mask, "")
    uv = node(unreal.MaterialExpressionMultiply, -570, 0)
    uv.set_editor_property("const_b", 1.0 / 200)
    wire(mask, uv, "A")
    distance = node(unreal.MaterialExpressionDistance, -565, -210)
    wire(world, distance, "A")
    wire(view, distance, "B")
    tint = node(unreal.MaterialExpressionVectorParameter, -315, -340)
    tint.set_editor_property("parameter_name", "Tint")
    tint.set_editor_property("default_value", unreal.LinearColor(1, 1, 1, 1))
    diffuse = node(unreal.MaterialExpressionTextureSample, -315, -50)
    diffuse.texture = texture("LeafyDiffuse.jpg", "Diffuse")
    wire(uv, diffuse, "UVs")
    normal = node(unreal.MaterialExpressionTextureSample, -315, 220)
    normal.texture = texture("LeafyNormal.png", "Normal", normal=True)
    normal.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    wire(uv, normal, "UVs")

    vertex_color = node(unreal.MaterialExpressionVertexColor, -315, -520)
    forest_floor = node(unreal.MaterialExpressionScalarParameter, -315, -670)
    forest_floor.set_editor_property("parameter_name", "ForestFloor")

    color = custom("""
float2 WorldMeters = XY * .01;
float2 Field = WorldMeters + 3.8 * float2(
    sin(dot(WorldMeters,float2(.065,.119))),sin(dot(WorldMeters,float2(.143,-.074))));
float3 Patches = 0.0;
[unroll] for (int Band = 0; Band < 3; ++Band)
{
    float2 Grid = Field * (Band == 0 ? .027 : Band == 1 ? .086 : .22)
        + float2(13.3, 27.1) * Band;
    float2 Cell = floor(Grid);
    float2 F = frac(Grid);
    F = F*F*(3.0-2.0*F);
    float4 X = Cell.x + float4(0,1,0,1);
    float4 Y = Cell.y + float4(0,0,1,1);
    float4 H = frac(X*.1031+Y*.11369);
    H = frac((H*19.19+7.23)*H*(H+.71));
    Patches[Band] = lerp(lerp(H.x,H.y,F.x),lerp(H.z,H.w,F.x),F.y);
}
float Cover = smoothstep(.22,.74,dot(Patches,float3(.52,.33,.15)));
float DryTips = smoothstep(.57,.82,Patches.x*.40+Patches.y*.60);
float3 Meadow = lerp(float3(.049,.085,.027),float3(.136,.183,.054),Cover);
Meadow = lerp(Meadow,float3(.191,.191,.082),DryTips*.59);
// Weak, broken mowing passes on the well-drained parts of the lawn.
float PassPhase = dot(Field,float2(.35,.92));
float Pass = sin(PassPhase) * (1-smoothstep(.3,1.3,fwidth(PassPhase)));
Meadow *= 1+.06*Pass*smoothstep(.39,.70,Patches.x)*(1-DryTips*.8);
float TextureWeight = .09 + (1.0 - smoothstep(900,3100,Range)) * .64;
float3 Detail = Surface * float3(.56,.93,.51) * lerp(.82,1.16,Cover);
return lerp(Meadow,Detail,TextureWeight) * Tint.rgb * lerp(float3(1,1,1),GroundTint.rgb,ForestFloor);
""", [("XY", mask), ("Range", distance), ("Surface", diffuse), ("Tint", tint),
       ("GroundTint", vertex_color), ("ForestFloor", forest_floor)], 30, -120)
    relief = custom("""
float Proximity = 1.0 - smoothstep(450,1600,Range);
return normalize(lerp(float3(0,0,1),SurfaceNormal,Proximity*.75));
""", [("Range", distance), ("SurfaceNormal", normal)], 30, 250)
    roughness = node(unreal.MaterialExpressionConstant, 30, 435)
    roughness.set_editor_property("r", .89)
    for expression, prop in ((color, unreal.MaterialProperty.MP_BASE_COLOR),
                             (relief, unreal.MaterialProperty.MP_NORMAL),
                             (roughness, unreal.MaterialProperty.MP_ROUGHNESS)):
        if not graph.connect_material_property(expression, "", prop):
            raise RuntimeError(f"Could not connect meadow {prop}")
    graph.recompile_material(material)
    if not assets.save_loaded_asset(material, only_if_is_dirty=False):
        raise RuntimeError(f"Could not save {package}")
    unreal.log("CHILDLIKE MEADOW MATERIAL READY")


def make_parade_sky():
    assets = unreal.EditorAssetLibrary
    graph = unreal.MaterialEditingLibrary
    folder = "/Game/RealScenery/ParkHorizon"
    source = f"{folder}/M_ParkHorizon"
    destination = f"{folder}/M_ParadeSky"
    material = assets.load_asset(destination) if assets.does_asset_exist(destination) else (
        assets.duplicate_asset(source, destination)
    )
    if not material:
        raise RuntimeError("Could not duplicate the park sky")
    emissive = unreal.MaterialProperty.MP_EMISSIVE_COLOR
    original = graph.get_material_property_input_node(material, emissive)
    if not original:
        raise RuntimeError("The park sky is missing its emissive output")
    code = """
float Elevation = saturate(-View.z);
float DegreesFromHorizon = smoothstep(0.0,.42,Elevation);
float3 Original = DayColor.rgb;
float Brightness = dot(Original,float3(.2126,.7152,.0722));
float Horizon = exp(-Elevation*8.8);
float3 DuskColor = Original * lerp(float3(.57,.44,.55),float3(.28,.35,.61),DegreesFromHorizon);
DuskColor += Horizon * float3(.16,.071,.028) * (.47+.53*saturate(Brightness));
return lerp(Original,DuskColor,Dusk);
"""
    if isinstance(original, unreal.MaterialExpressionCustom) and original.get_editor_property("desc") == "Parade dusk":
        original.set_editor_property("code", code)
    else:
        filter_node = graph.create_material_expression(material, unreal.MaterialExpressionCustom, 620, 40)
        filter_node.set_editor_property("desc", "Parade dusk")
        filter_node.set_editor_property("code", code)
        filter_node.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
        dusk = graph.create_material_expression(material, unreal.MaterialExpressionScalarParameter, 250, 270)
        dusk.set_editor_property("parameter_name", "ParadeDusk")
        dusk.set_editor_property("default_value", 0)
        view = graph.create_material_expression(material, unreal.MaterialExpressionCameraVectorWS, 246, 155)
        sources = (("DayColor", original), ("View", view), ("Dusk", dusk))
        slots = []
        for label, _ in sources:
            slot = unreal.CustomInput()
            slot.set_editor_property("input_name", label)
            slots.append(slot)
        filter_node.set_editor_property("inputs", slots)
        for label, input_node in sources:
            assert graph.connect_material_expressions(input_node, "", filter_node, label)
        assert graph.connect_material_property(filter_node, "", emissive)
    graph.recompile_material(material)
    assert assets.save_loaded_asset(material, only_if_is_dirty=False)
    unreal.log("CHILDLIKE PARADE SKY READY")



def make_coaster_finish():
    assets = unreal.EditorAssetLibrary
    graph = unreal.MaterialEditingLibrary
    folder = "/Game/RealScenery/CoasterTrain"
    name = "M_CoasterFinish"
    mat = assets.load_asset(f"{folder}/{name}") if assets.does_asset_exist(f"{folder}/{name}") else (
        unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.Material,
                                                                unreal.MaterialFactoryNew())
    )
    graph.delete_all_material_expressions(mat)

    def node(kind, x, y, **properties):
        result = graph.create_material_expression(mat, kind, x, y)
        for key, value in properties.items():
            result.set_editor_property(key, value)
        return result

    def connect(source, target, slot):
        assert graph.connect_material_expressions(source, "", target, slot)

    position_space = unreal.MaterialPositionTransformSource
    world = node(unreal.MaterialExpressionWorldPosition, -990, 0)
    local = node(unreal.MaterialExpressionTransformPosition, -740, 0,
                 transform_source_type=position_space.TRANSFORMPOSSOURCE_WORLD,
                 transform_type=position_space.TRANSFORMPOSSOURCE_LOCAL)
    connect(world, local, "")
    tint = node(unreal.MaterialExpressionVectorParameter, -740, 160, parameter_name="Tint",
                default_value=unreal.LinearColor(.025, .105, .113, 1))
    scalar_type = unreal.MaterialExpressionScalarParameter
    rough = node(scalar_type, -740, 300, parameter_name="Roughness", default_value=.48)
    strength = node(scalar_type, -740, 430, parameter_name="Grain", default_value=.06)
    metal = node(scalar_type, -220, 470, parameter_name="Metallic", default_value=0.)
    specular = node(scalar_type, -220, 590, parameter_name="Specular", default_value=.30)

    # Position is attached to the rigid mesh. The detail moves with the vehicle and safety bars.
    # Filter the small-scale grain out as it becomes sub-pixel on a headset.
    details = node(unreal.MaterialExpressionCustom, -435, 0, code="""
float3 P = Local;
float3 Freq = float3(3.7,4.6,3.9);
float3 Width = fwidth(P) * Freq;
float Fade = 1.0 - smoothstep(.65,2.35,max(Width.x,max(Width.y,Width.z)));
float Pebble = sin(dot(P,float3(3.2,1.8,2.1))) * sin(dot(P,float3(-1.2,4.1,2.9)));
float Brushing = sin(dot(P,float3(.87,5.7,.42))+sin(P.z*.55))*0.42;
float Texture = (Pebble + Brushing) * Fade;
float Cloud = sin(dot(P,float3(.055,.082,.046))) * sin(dot(P,float3(.18,-.071,.023)));
float Albedo = 1.0 + Grain * (Texture*.50 + Cloud*.33);
float Spread = saturate(Roughness + Grain*(Texture*.19 + Cloud*.13));
return float2(Albedo,Spread);
""", output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT2)
    inputs = []
    for label in ("Local", "Roughness", "Grain"):
        argument = unreal.CustomInput()
        argument.set_editor_property("input_name", label)
        inputs.append(argument)
    details.set_editor_property("inputs", inputs)
    for label, source in (("Local", local), ("Roughness", rough), ("Grain", strength)):
        connect(source, details, label)

    color_detail = node(unreal.MaterialExpressionComponentMask, -110, 0, r=True, g=False)
    rough_detail = node(unreal.MaterialExpressionComponentMask, -110, 280, r=False, g=True)
    multiply = node(unreal.MaterialExpressionMultiply, 140, 0)
    connect(details, color_detail, "")
    connect(details, rough_detail, "")
    connect(color_detail, multiply, "A")
    connect(tint, multiply, "B")
    for source, slot in (
        (multiply, unreal.MaterialProperty.MP_BASE_COLOR),
        (rough_detail, unreal.MaterialProperty.MP_ROUGHNESS),
        (metal, unreal.MaterialProperty.MP_METALLIC),
        (specular, unreal.MaterialProperty.MP_SPECULAR),
    ):
        assert graph.connect_material_property(source, "", slot)
    graph.recompile_material(mat)
    assert assets.save_loaded_asset(mat, only_if_is_dirty=False)
    unreal.log("CHILDLIKE COASTER FINISH READY")



def make_flume_surface():
    assets = unreal.EditorAssetLibrary
    graph = unreal.MaterialEditingLibrary
    folder = "/Game/Materials/ParkWaterEffects"
    name = "M_FlumeSurface"
    path = f"{folder}/{name}"
    material = assets.load_asset(path) if assets.does_asset_exist(path) else (
        unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.Material,
                                                                unreal.MaterialFactoryNew())
    )
    graph.delete_all_material_expressions(material)
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)

    water = graph.create_material_expression(material, unreal.MaterialExpressionCustom, -220, 0)
    water.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    water.set_editor_property("code", """
// The channel UV carries along-stream distance and width in metres.
float2 P = UV - float2(Seconds * Flow,0);
float2 W = World.xy*.01;
float Eddies = sin(dot(W,float2(.37,-.29)) + sin(dot(W,float2(.21,.54))) + Seconds*.37);
float Drift = sin(dot(P,float2(2.8,3.7)) + 1.22*Eddies);
float2 R = P + float2(.18*Eddies,.12*Drift);
float Footprint = max(length(ddx(UV)),length(ddy(UV)));
float Fine = 1.0 - smoothstep(.026,.27,Footprint);
float A = sin(dot(R,float2(8.2,5.6)) + Drift*1.9);
float B = sin(dot(R,float2(-4.8,13.6)) - Eddies*2.4);
float C = sin(dot(R,float2(12.1,27.3)) - Seconds*.82 + Drift);
float2 Slope = float2(.54,.84)*(.021*A) + float2(-.36,.93)*(.018*B)
    + float2(.40,.91)*Fine*(.022*C);
float3 N = normalize(Bedding.xyz + float3(Slope*(.70+Agitation),0));
float3 V = normalize(CameraDir);
float3 Reflection = reflect(-V,N);
float Grazing = pow(1.0-saturate(dot(V,N)),4.4);
float DistanceToBank = min(UV.y,WidthMeters-UV.y);
float BankShade = 1-smoothstep(0,.27,DistanceToBank);
float3 Deep = lerp(float3(.014,.037,.031),float3(.024,.074,.061),1-BankShade);
Deep *= (1.+.073*Drift+.047*A);
float3 Sky = lerp(float3(.17,.23,.25),float3(.25,.35,.43),smoothstep(.05,.72,Reflection.z));
// Vary the reflected sky and keep it dim beside the opaque concrete walls.
float Dapple = sin(dot(Reflection.xy,float2(41.2,-32.7)) + dot(W,float2(.7,.37)));
float Flecks = .5 + .5*sin(dot(R,float2(18.1,33.7)) + 1.6*Eddies);
Sky *= (1-.38*BankShade) * (1+.16*Dapple+.085*Fine*(Flecks-.5));
float3 HalfSun = normalize(V+normalize(float3(-.65,-.44,.62)));
float Sun = pow(saturate(dot(N,HalfSun)),61.0) * (.035 + .024*Fine*(.5+.5*C));
float Whitewater = smoothstep(.60,.96,sin(dot(R,float2(6.3,19.9)) + 2.3*Drift));
float Fast = smoothstep(.43,.92,Agitation);
float BrokenFoam = Whitewater * Fast * (.45+.55*B) * Fine;
float BankFoam = BankShade * smoothstep(.27,.73,Drift*A) * (.016+.045*Fast);
return lerp(Deep,Sky,.047+.52*Grazing) + Sun*float3(.89,.92,.97)
    + float3(.13,.16,.15)*BrokenFoam + float3(1.0,1.04,1.02)*BankFoam;
""")
    inputs = (
        ("UV", unreal.MaterialExpressionTextureCoordinate, None),
        ("World", unreal.MaterialExpressionWorldPosition, None),
        ("Seconds", unreal.MaterialExpressionTime, None),
        ("CameraDir", unreal.MaterialExpressionCameraVectorWS, None),
        ("Flow", unreal.MaterialExpressionScalarParameter, .2),
        ("WidthMeters", unreal.MaterialExpressionScalarParameter, 2.78),
        ("Agitation", unreal.MaterialExpressionScalarParameter, .2),
        ("Bedding", unreal.MaterialExpressionVectorParameter, unreal.LinearColor(0,0,1,1)),
    )
    slots = []
    for label, _, _ in inputs:
        slot = unreal.CustomInput()
        slot.set_editor_property("input_name", label)
        slots.append(slot)
    water.set_editor_property("inputs", slots)
    for index, (label, kind, parameter) in enumerate(inputs):
        source = graph.create_material_expression(material, kind, -590, index*108)
        if parameter is not None:
            source.set_editor_property("parameter_name", label)
            source.set_editor_property("default_value", parameter)
        assert graph.connect_material_expressions(source, "", water, label)
    assert graph.connect_material_property(water, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    graph.recompile_material(material)
    assert assets.save_loaded_asset(material, only_if_is_dirty=False)
    unreal.log("CHILDLIKE FLUME WATER READY")



def make_flume_spray():
    assets = unreal.EditorAssetLibrary
    graph = unreal.MaterialEditingLibrary
    folder = "/Game/Materials/ParkWaterEffects"
    name = "M_FlumeSpray"
    package = f"{folder}/{name}"
    material = assets.load_asset(package) if assets.does_asset_exist(package) else (
        unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.Material,
                                                                unreal.MaterialFactoryNew())
    )
    graph.delete_all_material_expressions(material)
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property("two_sided", True)

    uv = graph.create_material_expression(material, unreal.MaterialExpressionTextureCoordinate, -620, -80)
    shader = graph.create_material_expression(material, unreal.MaterialExpressionCustom, -160, 0)
    shader.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    labels = ("UV", "Strength", "Sheet", "Variation")
    inputs = []
    for label in labels:
        slot = unreal.CustomInput()
        slot.set_editor_property("input_name", label)
        inputs.append(slot)
    shader.set_editor_property("inputs", inputs)
    assert graph.connect_material_expressions(uv, "", shader, "UV")
    color = graph.create_material_expression(material, unreal.MaterialExpressionVertexColor, -620, 85)
    for label, channel in zip(labels[1:], "RGB"):
        assert graph.connect_material_expressions(color, channel, shader, label)
    shader.set_editor_property("code", """
float2 P = UV * 2.0 - 1.0;
float Tail = lerp(.66,1.10,smoothstep(-.86,.58,P.x));
float Radius = length(float2((P.x-.09)*1.12, P.y*Tail));
float Body = 1.0 - smoothstep(.42,.95,Radius);
float Glint = 1.0 - smoothstep(.13,.57,length((P-float2(.24,-.31))*float2(1,1.63)));
float Rim = smoothstep(.52,.74,Radius) * (1.0-smoothstep(.75,.98,Radius));
float Bead = Body * (.14+.44*Glint) + Rim * (.08+.26*Glint);
float3 ClearWater = lerp(float3(.36,.54,.58), float3(.86,.96,.99), saturate(Glint + .23*Rim));
float Border = 1.0-smoothstep(.80,1.0,max(abs(P.x),abs(P.y)));
if (Sheet < .5)
{
    return float4(ClearWater,Strength*Border*Bead);
}

// Uneven, elongated cells break each sheet into rivulets and detached shreds.
float Shift = Variation * 6.283185;
float Drift = sin(P.x*5.6+Shift)*.075;
float2 Flow = float2(P.x,P.y-Drift);
float2 Grid = Flow*float2(3.3,9.7)+float2(19.2,31.7)*Variation;
float2 Cell = floor(Grid);
float2 T = frac(Grid);
T = T*T*(3.0-2.0*T);
float4 Offset = float4(0,.1031,.11369,.21679);
float4 Seeds = frac(dot(Cell,float2(.1031,.11369))+Offset);
Seeds = frac(Seeds*(10.37+Seeds*(5.13+Seeds*6.73)));
float Broad = lerp(lerp(Seeds.x,Seeds.y,T.x),lerp(Seeds.z,Seeds.w,T.x),T.y);
Grid = float2(Flow.x+.12*Flow.y,Flow.y-.21*Flow.x)*float2(9.5,27.0)
    + float2(30.3,7.4)*Variation;
Cell = floor(Grid);
T = frac(Grid);
T = T*T*(3.0-2.0*T);
Seeds = frac(dot(Cell,float2(.1031,.11369))+Offset+.381);
Seeds = frac(Seeds*(10.37+Seeds*(5.13+Seeds*6.73)));
float Fine = lerp(lerp(Seeds.x,Seeds.y,T.x),lerp(Seeds.z,Seeds.w,T.x),T.y);
float Fray = Broad*.46+Fine*.54;
float Width = (.77-.27*P.x) * (1.0-smoothstep(.62,1.0,abs(P.x)));
float Edge = clamp(Width+.39*(Fray-.48),.035,1.0);
float Curtain = 1.0-smoothstep(Edge*.42,Edge,abs(Flow.y));
float Shreds = smoothstep(.29,.84,Fray);
float Bright = smoothstep(.42,.90,Fine) * smoothstep(.21,.67,Broad);
float Fragment = Curtain * (.042+.34*Shreds+.12*Bright);
float3 Foam = lerp(float3(.52,.68,.71),float3(.96,1.0,1.0),saturate(Shreds*.75+Bright*.47));
return float4(Foam,Strength*Border*Fragment);
""")
    for channel, target in (("RGB", unreal.MaterialProperty.MP_EMISSIVE_COLOR),
                            ("A", unreal.MaterialProperty.MP_OPACITY)):
        mask = graph.create_material_expression(material, unreal.MaterialExpressionComponentMask, 120, 0)
        for part in "RGBA":
            mask.set_editor_property(part.lower(), part in channel)
        assert graph.connect_material_expressions(shader, "", mask, "")
        assert graph.connect_material_property(mask, "", target)
    graph.recompile_material(material)
    assert assets.save_loaded_asset(material, only_if_is_dirty=False)
    unreal.log("CHILDLIKE FLUME SPRAY READY")


def make_ferris_glass():
    assets = unreal.EditorAssetLibrary
    graph = unreal.MaterialEditingLibrary
    folder = "/Game/Materials"
    name = "M_FerrisGlass"
    path = f"{folder}/{name}"
    material = assets.load_asset(path) if assets.does_asset_exist(path) else (
        unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.Material,
                                                                unreal.MaterialFactoryNew())
    )
    graph.delete_all_material_expressions(material)
    material.set_editor_property("used_with_instanced_static_meshes", True)
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    fresnel = graph.create_material_expression(material, unreal.MaterialExpressionFresnel, -560, 0)
    fresnel.set_editor_property("exponent", 4.0)
    fresnel.set_editor_property("base_reflect_fraction", .024)
    camera = graph.create_material_expression(material, unreal.MaterialExpressionCameraVectorWS, -560, 175)
    glass = graph.create_material_expression(material, unreal.MaterialExpressionCustom, -246, 0)
    glass.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    glass.set_editor_property("code", """
// The centre remains clear. The sky is visible most strongly at oblique angles.
float Sky = smoothstep(-.14,.45,View.z);
float3 Reflection = lerp(float3(.16,.24,.27),float3(.33,.46,.58),Sky);
float Opacity = .013 + .19*Fresnel;
return float4(Reflection,Opacity);
""")
    inputs = []
    for label in ("Fresnel", "View"):
        item = unreal.CustomInput()
        item.set_editor_property("input_name", label)
        inputs.append(item)
    glass.set_editor_property("inputs", inputs)
    for label, source in (("Fresnel", fresnel), ("View", camera)):
        assert graph.connect_material_expressions(source, "", glass, label)
    for rgb, prop in ((True, unreal.MaterialProperty.MP_EMISSIVE_COLOR),
                      (False, unreal.MaterialProperty.MP_OPACITY)):
        mask = graph.create_material_expression(material, unreal.MaterialExpressionComponentMask,
                                                33, 0 if rgb else 135)
        for channel in ("r", "g", "b"):
            mask.set_editor_property(channel, rgb)
        mask.set_editor_property("a", not rgb)
        assert graph.connect_material_expressions(glass, "", mask, "")
        assert graph.connect_material_property(mask, "", prop)
    graph.recompile_material(material)
    assert assets.save_loaded_asset(material, only_if_is_dirty=False)
    unreal.log("CHILDLIKE FERRIS GLASS READY")



def make_park_woodland():
    assets = unreal.EditorAssetLibrary
    graph = unreal.MaterialEditingLibrary
    folder = "/Game/RealScenery/Foliage"
    name = "M_WoodlandCanopy"
    path = f"{folder}/{name}"
    material = assets.load_asset(path) if assets.does_asset_exist(path) else (
        unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.Material,
                                                                unreal.MaterialFactoryNew())
    )
    graph.delete_all_material_expressions(material)
    color = graph.create_material_expression(material, unreal.MaterialExpressionVertexColor, -510, 0)
    world = graph.create_material_expression(material, unreal.MaterialExpressionWorldPosition, -510, 180)
    leaves = graph.create_material_expression(material, unreal.MaterialExpressionCustom, -230, 0)
    leaves.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    leaves.set_editor_property("code", """
float3 P = World / 64.0;
float3 Spread = fwidth(P);
float Footprint = max(Spread.x,max(Spread.y,Spread.z));
float FineCoverage = 1.0 - smoothstep(.24,.88,Footprint);
float BroadCoverage = 1.0 - smoothstep(.9,2.6,Footprint);
float Fine = cos(dot(P,float3(1.93,2.17,1.46))) * sin(dot(P,float3(-3.12,1.51,2.69)));
float3 Warp = sin(P.yzx*float3(.41,.55,.62));
float Leaves = sin(dot(P+Warp,float3(.62,.57,.69))) * cos(dot(P-Warp,float3(-.31,.82,.38)));
float BranchShade = smoothstep(-.82,.13,Leaves);
float Contrast = lerp(.83,1.13,BranchShade)-1.0;
return Canopy * (1.0 + Foliage*(.11*FineCoverage*Fine + BroadCoverage*Contrast));
""")
    slots = []
    for label in ("Canopy", "Foliage", "World"):
        slot = unreal.CustomInput()
        slot.set_editor_property("input_name", label)
        slots.append(slot)
    leaves.set_editor_property("inputs", slots)
    assert graph.connect_material_expressions(color, "", leaves, "Canopy")
    assert graph.connect_material_expressions(color, "A", leaves, "Foliage")
    assert graph.connect_material_expressions(world, "", leaves, "World")
    assert graph.connect_material_property(leaves, "", unreal.MaterialProperty.MP_BASE_COLOR)
    matte = graph.create_material_expression(material, unreal.MaterialExpressionConstant, 60, 180)
    matte.set_editor_property("r", .93)
    assert graph.connect_material_property(matte, "", unreal.MaterialProperty.MP_ROUGHNESS)
    graph.recompile_material(material)
    assert assets.save_loaded_asset(material, only_if_is_dirty=False)
    unreal.log("CHILDLIKE WOODLAND MATERIAL READY")


def make_pendulum_boarding_hardware():
    folder = "/Game/Materials"
    name = "PendulumBoardingHardware"
    assets = unreal.EditorAssetLibrary
    graph = unreal.MaterialEditingLibrary
    package = f"{folder}/{name}"
    material = assets.load_asset(package) if assets.does_asset_exist(package) else (
        unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())
    )
    graph.delete_all_material_expressions(material)
    uv = graph.create_material_expression(material, unreal.MaterialExpressionTextureCoordinate, -520, -110)
    tint = graph.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -520, 20)
    tint.set_editor_property("parameter_name", "Tint")
    grip = graph.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -520, 155)
    grip.set_editor_property("parameter_name", "Grip")
    surface = graph.create_material_expression(material, unreal.MaterialExpressionCustom, -220, 0)
    surface.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    surface.set_editor_property("code", """
float2 Grid = UV * float2(58.0,46.0);
Grid.x += frac(floor(Grid.y)*.5);
float2 Cell = frac(Grid)-.5;
float Pixel = max(fwidth(Grid.x),fwidth(Grid.y));
float Stud = 1-smoothstep(.19,.36,length(Cell));
float Relief = Stud*(.16+Cell.y*.45);
float Grain = sin(dot(UV,float2(59.7,42.9)))*cos(dot(UV,float2(31.5,92.1)));
return Tint.rgb*(.91+.055*Grain+Grip*(Relief-.05)*(1-smoothstep(.22,.97,Pixel)));
""")
    inputs = []
    for label in ("UV", "Tint", "Grip"):
        item = unreal.CustomInput()
        item.set_editor_property("input_name", label)
        inputs.append(item)
    surface.set_editor_property("inputs", inputs)
    for label, source in (("UV", uv), ("Tint", tint), ("Grip", grip)):
        assert graph.connect_material_expressions(source, "", surface, label)
    # Keep moving rails legible where the mobile renderer supplies little indirect light.
    fill = graph.create_material_expression(material, unreal.MaterialExpressionMultiply, 35, 160)
    fill.set_editor_property("const_b", .24)
    assert graph.connect_material_expressions(surface, "", fill, "A")
    rough = graph.create_material_expression(material, unreal.MaterialExpressionConstant, -220, 230)
    rough.set_editor_property("r", .79)
    for expression, prop in ((surface, unreal.MaterialProperty.MP_BASE_COLOR),
                             (fill, unreal.MaterialProperty.MP_EMISSIVE_COLOR),
                             (rough, unreal.MaterialProperty.MP_ROUGHNESS)):
        assert graph.connect_material_property(expression, "", prop)
    graph.recompile_material(material)
    assert assets.save_loaded_asset(material, only_if_is_dirty=False)
    unreal.log("CHILDLIKE PENDULUM BOARDING HARDWARE READY")


def make_pirate_weathered_copper():
    folder = "/Game/Materials"
    name = "PirateWeatheredCopper"
    assets = unreal.EditorAssetLibrary
    graph = unreal.MaterialEditingLibrary
    package = f"{folder}/{name}"
    material = assets.load_asset(package) if assets.does_asset_exist(package) else (
        unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())
    )
    graph.delete_all_material_expressions(material)
    uv = graph.create_material_expression(material, unreal.MaterialExpressionTextureCoordinate, -520, -110)
    tint = graph.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -520, 30)
    tint.set_editor_property("parameter_name", "Tint")
    tint.set_editor_property("default_value", unreal.LinearColor(1, 1, 1, 1))
    patina = graph.create_material_expression(material, unreal.MaterialExpressionCustom, -220, 0)
    patina.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    patina.set_editor_property("code", """
float Drift = sin(UV.x*14.2 + 1.8*sin(UV.y*5.6));
float Finger = sin(UV.x*46.7 + sin(UV.y*8.5+Drift))*.5+.5;
float Oxide = smoothstep(.34,.86,.52+.29*Drift+.19*Finger);
float2 GrainPoint = UV * float2(140,370);
float Grain = sin(GrainPoint.x)*sin(GrainPoint.y);
Grain *= 1-smoothstep(.48,1.45,max(fwidth(GrainPoint.x),fwidth(GrainPoint.y)));
float3 Copper = Tint.rgb*(.58+.23*Finger+.06*Grain);
return lerp(Copper,float3(.09,.125,.095),Oxide*.64);
""")
    inputs = []
    for name in ("UV", "Tint"):
        input_value = unreal.CustomInput()
        input_value.set_editor_property("input_name", name)
        inputs.append(input_value)
    patina.set_editor_property("inputs", inputs)
    for label, source in (("UV",uv),("Tint",tint)):
        assert graph.connect_material_expressions(source, "", patina, label)
    assert graph.connect_material_property(patina, "", unreal.MaterialProperty.MP_BASE_COLOR)
    for prop, value, y in ((unreal.MaterialProperty.MP_METALLIC,.42,160),
                           (unreal.MaterialProperty.MP_ROUGHNESS,.66,260)):
        parameter = graph.create_material_expression(material, unreal.MaterialExpressionConstant, -190, y)
        parameter.set_editor_property("r", value)
        assert graph.connect_material_property(parameter, "", prop)
    graph.recompile_material(material)
    assert assets.save_loaded_asset(material, only_if_is_dirty=False)
    unreal.log("CHILDLIKE PIRATE WEATHERED COPPER READY")


arguments = unreal.SystemLibrary.get_command_line().split()
if "-ChildlikePirateWeatheredCopper" in arguments:
    make_pirate_weathered_copper()
elif "-ChildlikePendulumBoardingHardware" in arguments:
    make_pendulum_boarding_hardware()
elif "-ChildlikeParkMeadow" in arguments:
    make_meadow()
elif "-ChildlikeParkWoodland" in arguments:
    make_park_woodland()
elif "-ChildlikeFerrisGlass" in arguments:
    make_ferris_glass()
elif "-ChildlikeFlumeSpray" in arguments:
    make_flume_spray()
elif "-ChildlikeFlumeWater" in arguments:
    make_flume_surface()
elif "-ChildlikeParkPaving" in arguments:
    make_paving()
elif "-ChildlikeBumperFloor" in arguments:
    make_bumper_materials(floor_only=True)
elif "-ChildlikeParkControlText" in arguments:
    make_park_control_text()
elif "-ChildlikeCoasterFinish" in arguments:
    make_coaster_finish()
elif "-ChildlikeParadeSky" in arguments:
    make_parade_sky()
elif "-ChildlikeLagoonOnly" in arguments:
    make_lagoon_water()
    make_lagoon_water(reflective=True)
elif "-ChildlikeLakeMargins" in arguments:
    make_lagoon_water(reflective=True)
else:
    make_paving()
    make_lagoon_water()
    make_lagoon_water(reflective=True)
    make_bumper_materials()
    make_park_control_text()
    for name in ("ToySurface", "WorkshopOak", "InterfaceSurface"):
        enable_park_instancing(unreal.EditorAssetLibrary.load_asset(f"/Game/Materials/{name}"))
