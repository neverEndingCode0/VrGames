"""Build the loading station's sheet-metal and grip-strip finishes."""
import unreal as ue


ASSETS = ue.EditorAssetLibrary
GRAPH = ue.MaterialEditingLibrary
FOLDER = "/Game/Materials"


def build(name, code, metal, roughness, bounce=0):
    path = f"{FOLDER}/{name}"
    material = ASSETS.load_asset(path) if ASSETS.does_asset_exist(path) else (
        ue.AssetToolsHelpers.get_asset_tools().create_asset(name, FOLDER, ue.Material, ue.MaterialFactoryNew())
    )
    GRAPH.delete_all_material_expressions(material)
    material.set_editor_property("used_with_instanced_static_meshes", True)
    shader = GRAPH.create_material_expression(material, ue.MaterialExpressionCustom, -260, 0)
    shader.set_editor_property("code", code)
    shader.set_editor_property("output_type", ue.CustomMaterialOutputType.CMOT_FLOAT3)
    inputs = []
    for label in ("World", "Tint"):
        slot = ue.CustomInput()
        slot.set_editor_property("input_name", label)
        inputs.append(slot)
    shader.set_editor_property("inputs", inputs)
    position = GRAPH.create_material_expression(material, ue.MaterialExpressionWorldPosition, -535, -50)
    tint = GRAPH.create_material_expression(material, ue.MaterialExpressionVectorParameter, -535, 100)
    tint.set_editor_property("parameter_name", "Tint")
    tint.set_editor_property("default_value", ue.LinearColor.WHITE)
    assert GRAPH.connect_material_expressions(position, "", shader, "World")
    assert GRAPH.connect_material_expressions(tint, "", shader, "Tint")
    assert GRAPH.connect_material_property(shader, "", ue.MaterialProperty.MP_BASE_COLOR)
    for y, value, prop in ((140, metal, ue.MaterialProperty.MP_METALLIC),
                           (280, roughness, ue.MaterialProperty.MP_ROUGHNESS)):
        node = GRAPH.create_material_expression(material, ue.MaterialExpressionConstant, -240, y)
        node.set_editor_property("r", value)
        assert GRAPH.connect_material_property(node, "", prop)
    if bounce:
        reflected = GRAPH.create_material_expression(material, ue.MaterialExpressionMultiply, 30, 80)
        reflected.set_editor_property("const_b", bounce)
        assert GRAPH.connect_material_expressions(shader, "", reflected, "A")
        assert GRAPH.connect_material_property(reflected, "", ue.MaterialProperty.MP_EMISSIVE_COLOR)
    GRAPH.recompile_material(material)
    assert ASSETS.save_loaded_asset(material, only_if_is_dirty=False)
    ue.log(f"CHILDLIKE COASTER STATION FINISH {name} READY")


build("CoasterSoffit", """
    float2 P = World.xy;
    float W = max(fwidth(P.x), .05);
    float Rib = abs(frac(P.x / 16.5) - .5) * 16.5;
    float Lip = 1 - smoothstep(.5, 2.8 + W, Rib);
    float Groove = 1 - smoothstep(.35, 1.1 + W, abs(Rib - 2.6));
    float Sheet = .5 + .5 * sin(floor(P.x / 66.) * 5.37);
    float Streak = sin(P.x * .317 + sin(P.y * .029));
    float Oxide = smoothstep(.12, .85, sin(P.y * .045 + P.x * .015) * sin(P.x * .12));
    float RibVisibility = 1 - smoothstep(2., 6., W);
    return Tint.rgb * ((.88 + .11 * Sheet + .055 * Streak - .14 * Oxide)
                       + RibVisibility * (.23 * Lip - .21 * Groove));
""", .08, .69, bounce=.12)

build("CoasterGripEdge", """
    float2 P = World.xy;
    float Chevron = abs(frac(P.x / 5.4 + abs(frac(P.y / 5.6) - .5)) - .5);
    float Detail = (1 - smoothstep(.18, .43, Chevron))
        * (1 - smoothstep(.8, 3.0, max(fwidth(P.x), fwidth(P.y))));
    float Speckle = frac(sin(dot(floor(P * .66), float2(19.63, 69.71))) * 43758.2);
    float Abrasion = smoothstep(.10,.80, sin(P.x*.028 + P.y*.018) * sin(P.x*.061));
    return Tint.rgb * (.82 + .12 * Detail + .12 * Abrasion + .09 * Speckle);
""", .14, .76)
