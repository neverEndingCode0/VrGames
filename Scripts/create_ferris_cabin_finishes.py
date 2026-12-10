"""Build the passenger cabin's floor and seat materials in Unreal."""
import unreal as ue


FOLDER = "/Game/Materials"
ASSETS = ue.EditorAssetLibrary
GRAPH = ue.MaterialEditingLibrary


def build(name, code, roughness):
    path = f"{FOLDER}/{name}"
    material = ASSETS.load_asset(path) if ASSETS.does_asset_exist(path) else (
        ue.AssetToolsHelpers.get_asset_tools().create_asset(name, FOLDER, ue.Material, ue.MaterialFactoryNew())
    )
    GRAPH.delete_all_material_expressions(material)
    material.set_editor_property("used_with_instanced_static_meshes", True)
    detail = GRAPH.create_material_expression(material, ue.MaterialExpressionCustom, -242, 0)
    detail.set_editor_property("output_type", ue.CustomMaterialOutputType.CMOT_FLOAT3)
    detail.set_editor_property("code", code)
    coordinates = GRAPH.create_material_expression(material, ue.MaterialExpressionTextureCoordinate, -550, -90)
    tint = GRAPH.create_material_expression(material, ue.MaterialExpressionVectorParameter, -550, 50)
    tint.set_editor_property("parameter_name", "Tint")
    tint.set_editor_property("default_value", ue.LinearColor.WHITE)
    inputs = []
    for label in ("SurfacePoint", "Tint"):
        slot = ue.CustomInput()
        slot.set_editor_property("input_name", label)
        inputs.append(slot)
    detail.set_editor_property("inputs", inputs)
    assert GRAPH.connect_material_expressions(coordinates, "", detail, "SurfacePoint")
    assert GRAPH.connect_material_expressions(tint, "", detail, "Tint")
    matte = GRAPH.create_material_expression(material, ue.MaterialExpressionConstant, -240, 155)
    matte.set_editor_property("r", roughness)
    assert GRAPH.connect_material_property(matte, "", ue.MaterialProperty.MP_ROUGHNESS)
    assert GRAPH.connect_material_property(detail, "", ue.MaterialProperty.MP_BASE_COLOR)
    GRAPH.recompile_material(material)
    assert ASSETS.save_loaded_asset(material, only_if_is_dirty=False)
    ue.log(f"CHILDLIKE FERRIS CABIN FINISH {name} READY")


build("FerrisCabinFloor", """
    float2 Local = SurfacePoint.xy*100;
    float2 P = Local * float2(1.23,.98);
    float Row = floor(P.y);
    P.x += fmod(abs(Row),2) * .5;
    float2 Stud = frac(P) - .5;
    float Footprint = max(fwidth(P.x), fwidth(P.y));
    float Radial = length(Stud);
    float Crown = 1 - smoothstep(.24,.33,Radial);
    float Rim = smoothstep(.21,.31,Radial) * (1-smoothstep(.34,.40,Radial));
    float Relief = (Crown*.23-Rim*.22+Stud.y*Crown*.34)*(1-smoothstep(.3,.95,Footprint));
    float2 Chip = floor(Local*1.37);
    float Speckle = frac(sin(dot(Chip,float2(84.11,47.23)))*17951.3);
    float Grain = .15*(Speckle-.44)*(1-smoothstep(.06,.45,Footprint));
    float Scuff = smoothstep(.44,.96,cos(Local.x*.22)*sin(Local.y*.12));
    return Tint.rgb*(.87+Relief+Grain+.10*Scuff);
""", .82)

build("FerrisCabinFabric", """
    float2 P = SurfacePoint.xy * float2(212,184);
    float Vis = 1 - smoothstep(.33,1.05,max(fwidth(P.x),fwidth(P.y)));
    float2 Thread = abs(frac(P)-.5)*2;
    float Over = fmod(abs(floor(P.x)+floor(P.y)),2);
    float Strand = 1-smoothstep(.13,.84,lerp(Thread.x,Thread.y,Over));
    float Slub = sin(dot(P,float2(.053,-.074))) * cos(dot(P,float2(.093,.071)));
    return Tint.rgb*(.86 + .14*Strand*Vis + .047*Slub);
""", .82)
