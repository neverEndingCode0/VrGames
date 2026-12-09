"""Build the mobile fountain materials. Run with the Unreal Python commandlet."""

import unreal as ue


ASSETS = ue.EditorAssetLibrary
GRAPH = ue.MaterialEditingLibrary
FOLDER = "/Game/Materials/ParkWaterEffects"


def build(name, code, layout, two_sided=False):
    path = FOLDER + "/" + name
    material = ASSETS.load_asset(path) if ASSETS.does_asset_exist(path) else (
        ue.AssetToolsHelpers.get_asset_tools().create_asset(
            name, FOLDER, ue.Material, ue.MaterialFactoryNew()
        )
    )
    GRAPH.delete_all_material_expressions(material)
    material.set_editor_property("blend_mode", ue.BlendMode.BLEND_TRANSLUCENT)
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

    for data, prop in (("RGB", ue.MaterialProperty.MP_EMISSIVE_COLOR),
                       ("A", ue.MaterialProperty.MP_OPACITY)):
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
float Animation = Along * 52.0 - Seconds * 39.0 + Phase * 23.0;
float Breakup = sin(Animation + 1.15 * sin(Along * 83.0 - Seconds * 21.0 + Phase * 9.0));
float Threads = .5 + .5 * sin(Around * 3.0 + Along * 25.0 - Seconds * 5.0);
float Scattering = .5 + .5 * sin(Animation - Around * 4.0);
float Core = lerp(.41, .26, smoothstep(.37, 1.0, Along));
float Opacity = Core + Threads * .10 + Scattering * .21;
Opacity *= lerp(1.0, smoothstep(-.82, .35, Breakup), smoothstep(.30,.99,Along) * .70);
float Glint = pow(Scattering, 4.0) * (.32 + .58 * Threads);
return float4(lerp(float3(.31,.58,.64), float3(.83,.95,1.02), saturate(.51 + Glint)), Opacity);
""", base)

build("FountainWake", """
float2 P = (UV - .5) * 2.0;
float Radius = length(P);
float Cycle = frac(Radius * 3.4 - Seconds * 1.37 + Phase);
float Ridges = 1.0 - smoothstep(.035, .145, abs(Cycle - .37));
float Center = 1.0 - smoothstep(.035, .37, Radius);
float Turbulence = .67 + .33 * sin(P.x * 42.0 + Seconds * 15.0) * sin(P.y * 49.0 - Seconds * 17.5);
float Fade = 1.0 - smoothstep(.30, 1.0, Radius);
float Alpha = Fade * (Ridges * .22 + Center * Turbulence * .52);
return float4(lerp(float3(.62,.85,.89), float3(.91,1.0,1.0), Center), Alpha);
""", base, two_sided=True)

ue.log("PARK FOUNTAIN MATERIALS READY")
