"""Create the Workshop PBR materials using Unreal Editor Python."""
import math
import os
from pathlib import Path
from shutil import copyfile
import random
import re
import struct
import wave
import zlib

import unreal


def write_wood(path):
    size = 512
    rng = random.Random(19)
    rows = bytearray()
    for y in range(size):
        rows.append(0)
        for x in range(size):
            u = x * math.tau / size
            v = y * math.tau / size
            grain = v + 0.032 * math.sin(u + 2 * v) + 0.017 * math.sin(3 * u - v)
            streak = 4.5 * math.sin(13 * grain + math.sin(4 * v))
            streak += 3.0 * math.sin(31 * grain + 0.9 * math.sin(2 * u - 4 * v))
            streak += 2.2 * math.sin(87 * grain + 1.1 * math.sin(u - v))
            pores = max(0, math.sin(143 * grain + 1.4 * math.sin(5 * u + 3 * v))) ** 8
            value = round(225 + streak - 2.3 * pores + rng.uniform(-1.2, 1.2))
            rows.extend((value + 2, value, value - 1))

    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))

    path.write_bytes(
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", struct.pack(">IIBBBBB", size, size, 8, 2, 0, 0, 0))
        + chunk(b"IDAT", zlib.compress(rows, 9))
        + chunk(b"IEND", b"")
    )


def make_material(name, texture=None):
    library = unreal.MaterialEditingLibrary
    package = f"/Game/Materials/{name}"
    if unreal.EditorAssetLibrary.does_asset_exist(package):
        material = unreal.EditorAssetLibrary.load_asset(package)
        if material.get_editor_property("used_with_instanced_static_meshes"):
            return
    else:
        assets = unreal.AssetToolsHelpers.get_asset_tools()
        material = assets.create_asset(name, "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
        build_surface_graph(material, texture)

    library.set_base_material_usage(material, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
    if not material.get_editor_property("used_with_instanced_static_meshes"):
        raise RuntimeError(f"Could not enable instancing for {package}")
    library.recompile_material(material)
    if not unreal.EditorAssetLibrary.save_loaded_asset(material, only_if_is_dirty=False):
        raise RuntimeError(f"Could not save {package}")


def build_surface_graph(material, texture):
    library = unreal.MaterialEditingLibrary
    color = library.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -550, -80)
    color.set_editor_property("parameter_name", "Tint")
    color.set_editor_property("default_value", unreal.LinearColor(1, 1, 1, 1))

    if texture:
        sample = library.create_material_expression(material, unreal.MaterialExpressionTextureSample, -550, -250)
        sample.set_editor_property("texture", texture)
        multiply = library.create_material_expression(material, unreal.MaterialExpressionMultiply, -285, -140)
        library.connect_material_expressions(sample, "RGB", multiply, "A")
        library.connect_material_expressions(color, "", multiply, "B")
        color = multiply

    library.connect_material_property(color, "", unreal.MaterialProperty.MP_BASE_COLOR)
    for index, (parameter, value, output) in enumerate((
        ("Roughness", 0.48, unreal.MaterialProperty.MP_ROUGHNESS),
        ("Metallic", 0.0, unreal.MaterialProperty.MP_METALLIC),
    )):
        node = library.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -320, 30 + 90 * index)
        node.set_editor_property("parameter_name", parameter)
        node.set_editor_property("default_value", value)
        library.connect_material_property(node, "", output)


def make_hand_material():
    name = "HandSurface"
    if unreal.EditorAssetLibrary.does_asset_exist(f"/Game/Materials/{name}"):
        return

    library = unreal.MaterialEditingLibrary
    material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        name, "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew()
    )
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    library.set_material_usage(material, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH)

    color = library.create_material_expression(material, unreal.MaterialExpressionConstant3Vector, -400, -90)
    color.set_editor_property("constant", unreal.LinearColor(0.14, 0.65, 0.84, 1.0))
    library.connect_material_property(color, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    rim = library.create_material_expression(material, unreal.MaterialExpressionFresnel, -400, 90)
    rim.set_editor_property("exponent", 2.0)
    rim.set_editor_property("base_reflect_fraction", 0.3)
    opacity = library.create_material_expression(material, unreal.MaterialExpressionMultiply, -170, 90)
    opacity.set_editor_property("const_b", 0.65)
    library.connect_material_expressions(rim, "", opacity, "A")
    library.connect_material_property(opacity, "", unreal.MaterialProperty.MP_OPACITY)

    library.recompile_material(material)
    if not unreal.EditorAssetLibrary.save_loaded_asset(material, only_if_is_dirty=False):
        raise RuntimeError("Could not save the translucent hand material")


def make_interface_material():
    name = "InterfaceSurface"
    if unreal.EditorAssetLibrary.does_asset_exist(f"/Game/Materials/{name}"):
        return
    material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        name, "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew()
    )
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    library = unreal.MaterialEditingLibrary
    tint = library.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -230, 0)
    tint.set_editor_property("parameter_name", "Tint")
    library.connect_material_property(tint, "RGB", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    library.recompile_material(material)
    if not unreal.EditorAssetLibrary.save_loaded_asset(material, only_if_is_dirty=False):
        raise RuntimeError("Could not save the unlit interface material")


def make_room_fade_material():
    name = "RoomBoundaryFade"
    if unreal.EditorAssetLibrary.does_asset_exist(f"/Game/Materials/{name}"):
        return
    material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        name, "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew()
    )
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property("disable_depth_test", True)
    material.set_editor_property("two_sided", True)
    library = unreal.MaterialEditingLibrary
    opacity = library.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -230, 0)
    opacity.set_editor_property("parameter_name", "FadeOpacity")
    library.connect_material_property(opacity, "", unreal.MaterialProperty.MP_OPACITY)
    library.recompile_material(material)
    if not unreal.EditorAssetLibrary.save_loaded_asset(material, only_if_is_dirty=False):
        raise RuntimeError("Could not save the room boundary material")


def make_chinese_font(regenerate=False):
    name = "WorkshopChinese"
    package = f"/Game/Fonts/{name}"
    assets = unreal.EditorAssetLibrary
    if assets.does_asset_exist(package) and not regenerate:
        return

    import ctypes

    engine_fonts = Path(unreal.Paths.engine_content_dir()).resolve() / "Slate/Fonts"
    font_path = engine_fonts / "DroidSansFallback.ttf"
    if os.name == "nt":
        add_font = ctypes.windll.gdi32.AddFontResourceExW
        add_font.argtypes = [ctypes.c_wchar_p, ctypes.c_uint, ctypes.c_void_p]
        # FR_PRIVATE limits registration to the editor process.
        if not add_font(str(font_path), 0x10, None):
            raise RuntimeError(f"Could not register {font_path}")
    else:
        path = font_path.as_posix().encode("utf-8")
        core = ctypes.CDLL("/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation")
        core.CFURLCreateFromFileSystemRepresentation.argtypes = [ctypes.c_void_p, ctypes.c_char_p, ctypes.c_long, ctypes.c_bool]
        core.CFURLCreateFromFileSystemRepresentation.restype = ctypes.c_void_p
        core.CFRelease.argtypes = [ctypes.c_void_p]
        core.CFRelease.restype = None
        font_url = core.CFURLCreateFromFileSystemRepresentation(None, path, len(path), False)
        text = ctypes.CDLL("/System/Library/Frameworks/CoreText.framework/CoreText")
        text.CTFontManagerRegisterFontsForURL.argtypes = [ctypes.c_void_p, ctypes.c_uint32, ctypes.c_void_p]
        text.CTFontManagerRegisterFontsForURL.restype = ctypes.c_bool
        try:
            # Scope 1 limits registration to the current editor process.
            text.CTFontManagerRegisterFontsForURL(font_url, 1, None)
        finally:
            core.CFRelease(font_url)

    source_dir = Path(unreal.Paths.project_dir()).resolve() / "Source/ChildlikeFun"
    characters = set()
    for source in source_dir.glob("*.cpp"):
        characters.update(re.findall(r"[\u3000-\u303f\u4e00-\u9fff\uff00-\uffef·…×]", source.read_text(encoding="utf-8-sig")))

    factory = unreal.TrueTypeFontFactory()
    options = factory.get_editor_property("import_options")
    data = options.get_editor_property("data")
    for property_name, value in {
        "font_name": "Droid Sans Fallback", "height": 46.0,
        "chars": "".join(chr(code) for code in range(32, 127)) + "".join(sorted(characters)),
        "texture_page_width": 1024, "texture_page_max_height": 1024, "include_ascii_range": True,
        "use_distance_field_alpha": True, "distance_field_scale_factor": 4,
    }.items():
        data.set_editor_property(property_name, value)
    options.set_editor_property("data", data)

    if regenerate and assets.does_asset_exist(package) and not assets.delete_asset(package):
        raise RuntimeError(f"Could not replace {package}")
    font = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, "/Game/Fonts", unreal.Font, factory)
    if not font or not assets.save_loaded_asset(font, only_if_is_dirty=False):
        raise RuntimeError("Could not save the Chinese text font")
    unreal.log(f"CHILDLIKE CHINESE FONT READY ({len(characters)} characters plus ASCII)")


def make_builder_materials():
    library = unreal.MaterialEditingLibrary
    for name, color, body_opacity, rim_opacity in (
        ("BuildPreview", (0.23, 0.91, 0.68), 0.23, 0.40),
        ("MarbleGlass", (0.33, 0.76, 0.95), 0.15, 0.60),
    ):
        if unreal.EditorAssetLibrary.does_asset_exist(f"/Game/Materials/{name}"):
            continue
        material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            name, "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew()
        )
        material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
        material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
        tint = library.create_material_expression(material, unreal.MaterialExpressionConstant3Vector, -460, -130)
        tint.set_editor_property("constant", unreal.LinearColor(*color, 1.0))
        fresnel = library.create_material_expression(material, unreal.MaterialExpressionFresnel, -460, 120)
        fresnel.set_editor_property("exponent", 3.0)
        edge = library.create_material_expression(material, unreal.MaterialExpressionMultiply, -260, 120)
        edge.set_editor_property("const_b", rim_opacity)
        opacity = library.create_material_expression(material, unreal.MaterialExpressionAdd, -90, 120)
        opacity.set_editor_property("const_b", body_opacity)
        library.connect_material_expressions(fresnel, "", edge, "A")
        library.connect_material_expressions(edge, "", opacity, "A")
        library.connect_material_property(tint, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
        library.connect_material_property(opacity, "", unreal.MaterialProperty.MP_OPACITY)
        library.recompile_material(material)
        if not unreal.EditorAssetLibrary.save_loaded_asset(material, only_if_is_dirty=False):
            raise RuntimeError(f"Could not save {name}")


def make_showcase_materials():
    library = unreal.MaterialEditingLibrary
    assets = unreal.AssetToolsHelpers.get_asset_tools()
    content = "/Game/Materials"
    sources = Path(__file__).resolve().parents[1] / "Saved" / "ShowcaseMaterialSources"

    def material_for(name):
        package = f"{content}/{name}"
        if unreal.EditorAssetLibrary.does_asset_exist(package):
            material = unreal.EditorAssetLibrary.load_asset(package)
            library.delete_all_material_expressions(material)
            return material
        return assets.create_asset(name, content, unreal.Material, unreal.MaterialFactoryNew())

    def save(material):
        library.recompile_material(material)
        if not unreal.EditorAssetLibrary.save_loaded_asset(material, only_if_is_dirty=False):
            raise RuntimeError(f"Could not save {material.get_name()}")

    def connect(source, output, target, input_name):
        if not library.connect_material_expressions(source, output, target, input_name):
            raise RuntimeError(f"Could not connect {source.get_name()}.{output} to {target.get_name()}.{input_name}")

    def connect_property(source, output, property_name):
        if not library.connect_material_property(source, output, property_name):
            raise RuntimeError(f"Could not connect {source.get_name()} to {property_name}")

    formats = (
        ("Color", unreal.TextureCompressionSettings.TC_DEFAULT, unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, True),
        ("Normal", unreal.TextureCompressionSettings.TC_NORMALMAP, unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, False),
        ("Roughness", unreal.TextureCompressionSettings.TC_MASKS, unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, False),
    )
    for name, source, gain, bump in (
        ("WorkshopWalnut", "wood_table_001", 1.46, 0.66),
        ("WorkshopOak", "wood_floor", 1.06, 0.60),
        ("WorkshopPlaster", "Plaster001", 1.08, 0.28),
    ):
        textures = []
        for channel, compression, sampler, srgb in formats:
            target = f"T_{name}_{channel}"
            package = f"{content}/{target}"
            texture = unreal.EditorAssetLibrary.load_asset(package) if unreal.EditorAssetLibrary.does_asset_exist(package) else None
            if not texture:
                filename = sources / f"{source}_{channel}.jpg"
                if not filename.is_file():
                    unreal.log_warning(f"Skipping {name}: no {filename.name} in {sources}")
                    break
                import_path = sources / "Import" / f"{target}.jpg"
                import_path.parent.mkdir(exist_ok=True)
                copyfile(filename, import_path)
                task = unreal.AssetImportTask()
                task.set_editor_property("filename", str(import_path.resolve()))
                task.set_editor_property("destination_path", content)
                task.set_editor_property("destination_name", target)
                task.set_editor_property("automated", True)
                assets.import_asset_tasks([task])
                texture = unreal.EditorAssetLibrary.load_asset(package)
                if not texture:
                    raise RuntimeError(f"Texture import failed for {filename.name}")
            texture.set_editor_property("compression_settings", compression)
            texture.set_editor_property("srgb", srgb)
            unreal.EditorAssetLibrary.save_loaded_asset(texture, only_if_is_dirty=False)
            textures.append((texture, sampler))
        if len(textures) != len(formats):
            continue

        material = material_for(name)
        make = lambda node, x, y: library.create_material_expression(material, node, x, y)
        tint = make(unreal.MaterialExpressionVectorParameter, -630, -280)
        tint.set_editor_property("parameter_name", "Tint")
        tint.set_editor_property("default_value", unreal.LinearColor(1, 1, 1, 1))
        roughness = make(unreal.MaterialExpressionScalarParameter, -630, 270)
        roughness.set_editor_property("parameter_name", "Roughness")
        roughness.set_editor_property("default_value", 1.0)
        tiling = make(unreal.MaterialExpressionScalarParameter, -880, -90)
        tiling.set_editor_property("parameter_name", "Tiling")
        tiling.set_editor_property("default_value", 1.0)
        uv = make(unreal.MaterialExpressionTextureCoordinate, -880, 20)
        tiled_uv = make(unreal.MaterialExpressionMultiply, -690, 20)
        connect(uv, "", tiled_uv, "A")
        connect(tiling, "", tiled_uv, "B")
        for (texture, sampler), offset, input_pin, setting, output in zip(
            textures,
            (-220, 30, 290),
            ("RGB", "RGB", "R"),
            (tint, None, roughness),
            (unreal.MaterialProperty.MP_BASE_COLOR, unreal.MaterialProperty.MP_NORMAL,
             unreal.MaterialProperty.MP_ROUGHNESS),
        ):
            sample = make(unreal.MaterialExpressionTextureSample, -430, offset)
            sample.set_editor_property("texture", texture)
            sample.set_editor_property("sampler_type", sampler)
            connect(tiled_uv, "", sample, "")
            if output == unreal.MaterialProperty.MP_NORMAL:
                flat = make(unreal.MaterialExpressionConstant3Vector, -430, -60)
                flat.set_editor_property("constant", unreal.LinearColor(0, 0, 1, 1))
                strength = make(unreal.MaterialExpressionLinearInterpolate, -100, offset)
                strength.set_editor_property("const_alpha", bump)
                connect(flat, "", strength, "A")
                connect(sample, input_pin, strength, "B")
                connect_property(strength, "", output)
            else:
                result = make(unreal.MaterialExpressionMultiply, -100, offset)
                connect(sample, input_pin, result, "A")
                connect(setting, "", result, "B")
                if output == unreal.MaterialProperty.MP_BASE_COLOR:
                    exposure = make(unreal.MaterialExpressionMultiply, 90, offset)
                    exposure.set_editor_property("const_b", gain)
                    connect(result, "", exposure, "A")
                    result = exposure
                connect_property(result, "", output)
        save(material)

    # LDR OpenXR uses a view-dependent surface sheen and translucent rim for the glass.
    glass = material_for("WorkshopGlass")
    glass.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    glass.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    optical = library.create_material_expression(glass, unreal.MaterialExpressionCustom, -320, 0)
    optical.set_editor_property("description", "Glass rim and two reflected highlights")
    optical.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    inputs = []
    for name in ("SurfaceNormal", "ViewRay"):
        argument = unreal.CustomInput()
        argument.set_editor_property("input_name", name)
        inputs.append(argument)
    optical.set_editor_property("inputs", inputs)
    optical.set_editor_property("code", """
float3 N = normalize(SurfaceNormal);
float3 V = normalize(ViewRay);
float3 R = reflect(-V, N);
float edge = pow(1.0 - saturate(dot(N, V)), 2.5);
float key = pow(saturate(dot(R, float3(-0.694, -0.297, 0.656))), 38.0);
float fill = pow(saturate(dot(R, float3(-0.438, 0.824, 0.359))), 19.0);
float3 tint = lerp(float3(0.035, 0.115, 0.103), float3(0.330, 0.721, 0.660), edge);
float3 light = key * float3(1.0, 0.974, 0.880) + fill * float3(0.234, 0.445, 0.522);
return float4(saturate(tint + light), saturate(0.105 + edge * 0.66 + key * 0.73 + fill * 0.36));
""")
    for node, name, y in ((unreal.MaterialExpressionPixelNormalWS, "SurfaceNormal", -90),
                          (unreal.MaterialExpressionCameraVectorWS, "ViewRay", 110)):
        expression = library.create_material_expression(glass, node, -610, y)
        connect(expression, "", optical, name)
    for channels, prop, y in (
        (("r", "g", "b"), unreal.MaterialProperty.MP_EMISSIVE_COLOR, -90),
        (("a",), unreal.MaterialProperty.MP_OPACITY, 110),
    ):
        mask = library.create_material_expression(glass, unreal.MaterialExpressionComponentMask, -10, y)
        for channel in "rgba":
            mask.set_editor_property(channel, channel in channels)
        connect(optical, "", mask, "")
        connect_property(mask, "", prop)
    save(glass)

    lacquer = material_for("WorkshopDominoLacquer")
    library.set_base_material_usage(lacquer, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
    color = library.create_material_expression(lacquer, unreal.MaterialExpressionVectorParameter, -450, -130)
    color.set_editor_property("parameter_name", "LacquerColor")
    color.set_editor_property("default_value", unreal.LinearColor(0.68, 0.42, 0.07, 1))
    connect_property(color, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
    sheen = library.create_material_expression(lacquer, unreal.MaterialExpressionConstant, -260, 30)
    sheen.set_editor_property("r", 0.31)
    connect_property(sheen, "", unreal.MaterialProperty.MP_ROUGHNESS)
    fill = library.create_material_expression(lacquer, unreal.MaterialExpressionMultiply, -250, 150)
    fill.set_editor_property("const_b", 0.10)
    connect(color, "RGB", fill, "A")
    connect_property(fill, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    save(lacquer)

    for label, rgb in (
        ("Coral", (196, 61, 51)),
        ("Blue", (46, 105, 146)),
        ("Teal", (33, 153, 135)),
        ("Plum", (140, 92, 150)),
        ("Amber", (235, 169, 65)),
        ("Ivory", (238, 228, 207)),
    ):
        name = f"WorkshopDomino{label}"
        package = f"{content}/{name}"
        if unreal.EditorAssetLibrary.does_asset_exist(package):
            colorway = unreal.EditorAssetLibrary.load_asset(package)
        else:
            colorway = assets.create_asset(name, content, unreal.MaterialInstanceConstant,
                                           unreal.MaterialInstanceConstantFactoryNew())
        library.set_material_instance_parent(colorway, lacquer)
        linear = tuple(((channel / 255.0 + 0.055) / 1.055) ** 2.4 for channel in rgb)
        library.set_material_instance_vector_parameter_value(colorway, "LacquerColor", unreal.LinearColor(*linear, 1))
        library.update_material_instance(colorway)
        if not unreal.EditorAssetLibrary.save_loaded_asset(colorway, only_if_is_dirty=False):
            raise RuntimeError(f"Could not save {name}")

    unreal.log("CHILDLIKE SHOWCASE MATERIALS READY")


def make_feedback_audio():
    rate = 24000
    tones = {
        "Touch": ((0, 320.0, 0.12, 0.72),),
        "Progress": ((0, 659.25, 0.17, 0.65), (0.06, 880.0, 0.17, 0.55)),
        "Clear": ((0, 523.25, 0.32, 0.70), (0.10, 659.25, 0.32, 0.56), (0.20, 783.99, 0.44, 0.65)),
        "Miss": ((0, 293.66, 0.19, 0.64), (0.11, 220.0, 0.23, 0.50)),
        "Bell": ((0, 934.0, 0.84, 0.82), (0, 1683.0, 0.51, 0.55), (0, 3156.0, 0.14, 0.27)),
    }
    directory = Path(unreal.Paths.project_saved_dir()).resolve() / "FeedbackAudio"
    directory.mkdir(parents=True, exist_ok=True)
    for name, notes in tones.items():
        if unreal.EditorAssetLibrary.does_asset_exist(f"/Game/Audio/{name}"):
            continue
        samples = [0.0] * math.ceil(rate * max(start + duration for start, _, duration, _ in notes))
        for start, hz, duration, level in notes:
            for index in range(int(duration * rate)):
                t = index / rate
                angle = math.tau * hz * t
                envelope = min(t / 0.006, 1.0) * math.exp(-5.2 * t / duration)
                body = math.sin(angle) + 0.20 * math.sin(2.76 * angle) + 0.09 * math.sin(4.14 * angle)
                samples[round(start * rate) + index] += 0.21 * level * body * envelope
        path = directory / f"{name}.wav"
        with wave.open(str(path), "wb") as output:
            output.setparams((1, 2, rate, 0, "NONE", "not compressed"))
            output.writeframes(struct.pack(f"<{len(samples)}h", *(round(value * 32767) for value in samples)))

        task = unreal.AssetImportTask()
        task.set_editor_property("filename", str(path))
        task.set_editor_property("destination_path", "/Game/Audio")
        task.set_editor_property("automated", True)
        task.set_editor_property("save", True)
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
        if not unreal.EditorAssetLibrary.does_asset_exist(f"/Game/Audio/{name}"):
            raise RuntimeError(f"Could not import {name} feedback sound")


def make_xr_input():
    directory = "/Game/Input"
    editor_assets = unreal.EditorAssetLibrary
    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    context_path = f"{directory}/IMC_Toys"
    context = (editor_assets.load_asset(context_path) if editor_assets.does_asset_exist(context_path)
               else asset_tools.create_asset(
                   "IMC_Toys", directory, unreal.InputMappingContext, unreal.InputMappingContext_Factory()
               ))
    context.set_editor_property("context_description", "Tabletop toys")
    for retired in ("ReverseTurn", "NextFace", "Scramble", "Throttle", "Steering"):
        package = f"{directory}/IA_{retired}"
        if editor_assets.does_asset_exist(package):
            context.unmap_all_keys_from_action(editor_assets.load_asset(package))
    for name, keys, analog, threshold in (
        ("GrabToy", ["PICO_Right_Grip_Axis", "PICO_Right_A_Click"], True, 0.55),
        ("HandConfirmToy", ["PICOHI_Right_Pinch_Axis"], True, 0.65),
        ("PlayToy", ["PICO_Right_Trigger_Axis"], True, 0.5),
        ("LeftPinch", ["PICO_Left_Trigger_Axis"], True, 0.5),
        ("ResetToy", ["PICO_Right_B_Click"], False, None),
        ("RaceSteer", ["PICO_Right_Thumbstick_X", "Gamepad_LeftX"], True, None),
    ):
        asset_name = f"IA_{name}"
        package = f"{directory}/{asset_name}"
        action = (editor_assets.load_asset(package) if editor_assets.does_asset_exist(package)
                  else asset_tools.create_asset(asset_name, directory, unreal.InputAction, unreal.InputAction_Factory()))
        action.set_editor_property("action_description", name)
        action.set_editor_property(
            "value_type", unreal.InputActionValueType.AXIS1D if analog else unreal.InputActionValueType.BOOLEAN
        )
        if threshold is not None and not action.get_editor_property("triggers"):
            trigger = unreal.InputTriggerDown(outer=action)
            trigger.set_editor_property("actuation_threshold", threshold)
            action.set_editor_property("triggers", [trigger])
        context.unmap_all_keys_from_action(action)
        for key_name in keys:
            key = unreal.Key()
            key.set_editor_property("key_name", key_name)
            context.map_key(action, key)
        if not editor_assets.save_loaded_asset(action, only_if_is_dirty=False):
            raise RuntimeError(f"Could not save {name} input action")
    if not editor_assets.save_loaded_asset(context, only_if_is_dirty=False):
        raise RuntimeError("Could not save PICO input mappings")


def main():
    arguments = unreal.SystemLibrary.get_command_line().split()
    if "-ChildlikeInputOnly" in arguments:
        make_xr_input()
        unreal.log("CHILDLIKE INPUT READY")
        return
    if "-ChildlikeTrialAssets" in arguments:
        make_interface_material()
        make_feedback_audio()
        unreal.log("CHILDLIKE TRIAL ASSETS READY")
        return
    if "-ChildlikeChineseFont" in arguments:
        make_chinese_font(regenerate=True)
        return
    if "-ChildlikeRoomFade" in arguments:
        make_room_fade_material()
        return
    if "-ChildlikeBuilderAssets" in arguments:
        make_builder_materials()
        make_chinese_font(regenerate=True)
        return
    if "-ChildlikeShowcaseAssets" in arguments:
        make_showcase_materials()
        make_chinese_font(regenerate=True)
        return

    path = Path(unreal.Paths.project_saved_dir()).resolve() / "WoodGrain.png"
    path.parent.mkdir(parents=True, exist_ok=True)
    write_wood(path)
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", str(path))
    task.set_editor_property("destination_path", "/Game/Materials")
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", True)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    texture = unreal.EditorAssetLibrary.load_asset("/Game/Materials/WoodGrain")
    if not texture:
        raise RuntimeError("Wood texture import failed")
    make_material("ToySurface")
    make_material("WoodSurface", texture)
    make_hand_material()
    make_interface_material()
    make_room_fade_material()
    make_feedback_audio()
    make_chinese_font()
    make_builder_materials()
    make_xr_input()

    unreal.log("CHILDLIKE ASSETS READY")


main()
