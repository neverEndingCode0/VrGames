"""Build the mobile fountain materials. Run with the Unreal Python commandlet."""

import unreal as ue


ASSETS = ue.EditorAssetLibrary
GRAPH = ue.MaterialEditingLibrary
FOLDER = "/Game/Materials/ParkWaterEffects"


def build(name, code, layout, two_sided=False, translucent=True):
    path = FOLDER + "/" + name
    material = ASSETS.load_asset(path) if ASSETS.does_asset_exist(path) else (
        ue.AssetToolsHelpers.get_asset_tools().create_asset(
            name, FOLDER, ue.Material, ue.MaterialFactoryNew()
        )
    )
    GRAPH.delete_all_material_expressions(material)
    material.set_editor_property("blend_mode", ue.BlendMode.BLEND_TRANSLUCENT if translucent else ue.BlendMode.BLEND_OPAQUE)
    material.set_editor_property("shading_model", ue.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property("two_sided", two_sided)

    node = GRAPH.create_material_expression(material, ue.MaterialExpressionCustom, -260, 0)
    node.set_editor_property("code", code)
    node.set_editor_property("output_type", ue.CustomMaterialOutputType.CMOT_FLOAT4)
    args = []
    for input_name, _, _ in layout:
        arg = ue.CustomInput()
        arg.set_editor_property("input_name", input_name)
        args.append(arg)
    node.set_editor_property("inputs", args)
    for i, (input_name, typ, output) in enumerate(layout):
        source = GRAPH.create_material_expression(material, typ, -590, i * 160)
        assert GRAPH.connect_material_expressions(source, output, node, input_name)

    outputs = [("RGB", ue.MaterialProperty.MP_EMISSIVE_COLOR)]
    if translucent:
        outputs.append(("A", ue.MaterialProperty.MP_OPACITY))
    for data, prop in outputs:
        mask = GRAPH.create_material_expression(material, ue.MaterialExpressionComponentMask, 0, 0)
        for channel in "RGBA":
            mask.set_editor_property(channel.lower(), channel in data)
        assert GRAPH.connect_material_expressions(node, "", mask, "")
        assert GRAPH.connect_material_property(mask, "", prop)

    GRAPH.recompile_material(material)
    assert ASSETS.save_loaded_asset(material, only_if_is_dirty=False)


base = [
    ("UV", ue.MaterialExpressionTextureCoordinate, ""),
    ("Seconds", ue.MaterialExpressionTime, ""),
    ("Phase", ue.MaterialExpressionVertexColor, "R"),
]

build("FountainStream", """
float Along = UV.x;
float Around = UV.y * 6.2831853;
float Flow = Along * 81.0 - Seconds * 43.0 + Phase * 57.0;
float Threads = .5 + .5 * sin(Around * 3.0 + Along * 36.0 - Seconds * 7.0 + Phase * 2.0);
float Glints = .5 + .5 * sin(Flow + Threads * 2.8);
float Breakup = sin(Flow * .82 + 2.6 * sin(Flow * .31 + Around * 3.0));
float Descending = smoothstep(.47, .95, Along);
float Presence = lerp(1.0, .11 + .89 * smoothstep(-.65, .45, Breakup), Descending);
float Sparkle = pow(Glints, 5.0) * (.45 + .55 * Threads);
float Opacity = (.19 + .09 * Threads + .20 * Sparkle) * Presence;
float3 Scatter = lerp(float3(.36,.52,.53), float3(.80,.92,.98), .32 + .68 * Sparkle);
return float4(Scatter, Opacity);
""", base)

build("FountainWake", """
float2 P = (UV - .5) * 2.0;
float Radius = length(P);
float AngleVariation = .06 * sin(P.x * 14.0 + P.y * 12.0 + Seconds * 2.1);
float Cycle = frac(Radius * 4.2 + AngleVariation - Seconds * 1.21 + Phase);
float Ridges = 1.0 - smoothstep(.018, .10, abs(Cycle - .37));
float Center = 1.0 - smoothstep(.02, .29, Radius);
float Turbulence = .58 + .42 * sin(P.x * 42.0 + Seconds * 15.0) * sin(P.y * 49.0 - Seconds * 17.5);
float Fade = 1.0 - smoothstep(.19, 1.0, Radius);
float Alpha = Fade * (Ridges * .16 + Center * Turbulence * .56);
return float4(lerp(float3(.60,.77,.78), float3(.87,.94,.93), Center), Alpha);
""", base, two_sided=True)

build("FountainPool", """
// UV uses world XY in metres. Analytic slopes keep the highlights tied to the waves.
float2 A = float2(11.4, 6.8);
float2 B = float2(-7.7, 16.5);
float2 C = float2(20.0, -10.6);
float Warp = sin(dot(UV, float2(1.9, -2.1)) + Seconds * .54);
float WaveA = dot(UV, A) - Seconds * 2.25 + .94 * Warp;
float WaveB = dot(UV, B) + Seconds * 2.90 + 1.3 * sin(dot(UV, float2(2.8, 1.3)) - Seconds * .71);
float WaveC = dot(UV, C) - Seconds * 3.54 + sin(WaveA * .4);
float2 Slope = .0034 * A * cos(WaveA) + .0021 * B * cos(WaveB) + .0010 * C * cos(WaveC);
float3 N = normalize(float3(-Slope, 1.0));
float3 Eye = normalize(CameraDir);
float3 Reflection = reflect(-Eye, N);
float Fresnel = .045 + .39 * pow(1.0 - saturate(dot(N, Eye)), 4.0);
float3 Sky = lerp(float3(.12,.155,.17), float3(.32,.40,.48), saturate(Reflection.z * 2.5));
float Grain = .5 + .26 * sin(WaveA + .70 * sin(WaveB)) + .24 * sin(WaveC - WaveB);
float3 Water = lerp(float3(.023,.060,.053), float3(.035,.081,.070), Grain);
float Glint = pow(saturate(dot(Reflection, normalize(float3(-.46,-.47,.75)))), 98.0);
return float4(lerp(Water, Sky, Fresnel) + float3(.37,.34,.25) * Glint, 1);
""", base[:2] + [("CameraDir", ue.MaterialExpressionCameraVectorWS, "")], translucent=False)

ue.log("PARK FOUNTAIN MATERIALS READY")
