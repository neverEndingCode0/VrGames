"""Bake repeatable texture tiles with host Python, then import them with Unreal Python."""
from pathlib import Path

PROJECT = Path(__file__).resolve().parents[1]
BAKES = PROJECT / "Saved/SceneFinishTiles"
FINISHES = ("Linen", "Turf", "BrushedSteel", "Enamel")


def bake():
    import numpy as np
    from PIL import Image

    BAKES.mkdir(parents=True, exist_ok=True)
    size = 512
    y, x = np.indices((size, size))
    rng = np.random.default_rng(432)
    grain = rng.random((size, size))
    tau = 2 * np.pi
    # The yarn taking the upper crossing alternates in both directions.
    warp = np.cos(tau * x / 8)
    weft = np.cos(tau * y / 8)
    upper = (x // 8 + y // 8) % 2
    linen = np.maximum(warp * (0.78 + 0.22 * upper), weft * (1 - 0.22 * upper))
    # Periodic, layered noise keeps the lawn continuous across adjacent park meshes.
    turf = np.zeros_like(grain)
    for frequency, amplitude in ((4, 0.44), (16, 0.3), (64, 0.26)):
        grid = rng.random((frequency, frequency))
        u, v = x * frequency / size, y * frequency / size
        i, j = u.astype(int), v.astype(int)
        a, b = u - i, v - j
        a, b = a*a*(3-2*a), b*b*(3-2*b)
        turf += amplitude * ((1-b)*((1-a)*grid[j,i] + a*grid[j,(i+1)%frequency])
                             + b*((1-a)*grid[(j+1)%frequency,i] + a*grid[(j+1)%frequency,(i+1)%frequency]))
    brush = 0.58 * rng.random((size, 1)) + 0.28 * grain + 0.14 * np.sin(tau * (y / 32 + x / size))
    for name, height, value, rough in (
        ("Linen", linen * 0.95, 0.76 + 0.13 * linen + 0.07 * grain, 0.88 + 0.08 * grain),
        ("Turf", turf * 2 + grain * 0.32, 0.35 + 0.63 * turf + 0.10 * grain, 0.82 + 0.15 * grain),
        ("Enamel", grain * 0.15, 0.94 + 0.05 * grain, 0.39 + 0.10 * grain),
        ("BrushedSteel", brush * 0.34, 0.78 + 0.19 * brush, 0.32 + 0.30 * brush),
    ):
        dx = (np.roll(height, 1, axis=1) - np.roll(height, -1, axis=1)) / 2
        dy = (np.roll(height, 1, axis=0) - np.roll(height, -1, axis=0)) / 2
        normal = np.stack((dx, dy, np.ones_like(dx)), axis=-1)
        normal /= np.linalg.norm(normal, axis=-1, keepdims=True)
        packed = np.stack((value, rough, np.zeros_like(value)), axis=-1)
        for suffix, pixels in (("Response", packed), ("Normal", normal * 0.5 + 0.5)):
            Image.fromarray((np.clip(pixels, 0, 1) * 255).astype("uint8")).save(BAKES / f"{name}{suffix}.png")


def import_finishes(ue):
    directory = "/Game/Materials"
    tools = ue.AssetToolsHelpers.get_asset_tools()
    graph = ue.MaterialEditingLibrary
    assets = ue.EditorAssetLibrary
    for name in FINISHES:
        if "-OnlyEnamel" in ue.SystemLibrary.get_command_line() and name != "Enamel":
            continue
        material = assets.load_asset(f"{directory}/Park{name}") if assets.does_asset_exist(f"{directory}/Park{name}") else None
        if not material:
            material = tools.create_asset(f"Park{name}", directory, ue.Material, ue.MaterialFactoryNew())
        graph.delete_all_material_expressions(material)
        material.set_editor_property("used_with_instanced_static_meshes", True)
        def node(kind, x, y):
            return graph.create_material_expression(material, kind, x, y)

        def wire(source, pin, dest, slot):
            if not graph.connect_material_expressions(source, pin, dest, slot):
                raise RuntimeError(f"Could not connect {name} {slot}")

        if name == "Turf":
            position = node(ue.MaterialExpressionWorldPosition, -880, 0)
            uv = node(ue.MaterialExpressionComponentMask, -690, 0)
            uv.set_editor_property("r", True)
            uv.set_editor_property("g", True)
            wire(position, "", uv, "")
        else:
            uv = node(ue.MaterialExpressionTextureCoordinate, -690, 0)
        scale = node(ue.MaterialExpressionScalarParameter, -690, 160)
        scale.set_editor_property("parameter_name", "Tiling")
        scale.set_editor_property("default_value", 1/210 if name == "Turf" else 2)
        coords = node(ue.MaterialExpressionMultiply, -480, 0)
        wire(uv, "", coords, "A")
        wire(scale, "", coords, "B")
        for suffix in ("Response", "Normal"):
            filename = BAKES / f"{name}{suffix}.png"
            if not filename.is_file():
                raise RuntimeError(f"Bake the texture tiles first: {filename}")
            task = ue.AssetImportTask()
            task.filename = str(filename)
            task.destination_path = directory
            task.destination_name = f"T_{name}{suffix}"
            task.automated = True
            task.replace_existing = True
            tools.import_asset_tasks([task])
            texture = assets.load_asset(f"{directory}/{task.destination_name}")
            is_normal = suffix == "Normal"
            texture.set_editor_property("compression_settings", ue.TextureCompressionSettings.TC_NORMALMAP if is_normal else ue.TextureCompressionSettings.TC_MASKS)
            texture.set_editor_property("srgb", False)
            assets.save_loaded_asset(texture, only_if_is_dirty=False)
            sampler = node(ue.MaterialExpressionTextureSample, -250, 200 if is_normal else -100)
            sampler.texture = texture
            sampler.set_editor_property("sampler_type", ue.MaterialSamplerType.SAMPLERTYPE_NORMAL if is_normal else ue.MaterialSamplerType.SAMPLERTYPE_MASKS)
            wire(coords, "", sampler, "UVs")
            if is_normal:
                graph.connect_material_property(sampler, "RGB", ue.MaterialProperty.MP_NORMAL)
            else:
                tint = node(ue.MaterialExpressionVectorParameter, -250, -320)
                tint.set_editor_property("parameter_name", "Tint")
                tint.set_editor_property("default_value", ue.LinearColor(1, 1, 1, 1))
                color = node(ue.MaterialExpressionMultiply, 0, -200)
                wire(tint, "", color, "A")
                wire(sampler, "R", color, "B")
                graph.connect_material_property(color, "", ue.MaterialProperty.MP_BASE_COLOR)
                if name == "Enamel":
                    # Retain diffuse paint color under the mobile LDR renderer's unlit shadows.
                    fill = node(ue.MaterialExpressionMultiply, 180, -280)
                    fill.set_editor_property("const_b", 0.30)
                    wire(color, "", fill, "A")
                    graph.connect_material_property(fill, "", ue.MaterialProperty.MP_EMISSIVE_COLOR)
                graph.connect_material_property(sampler, "G", ue.MaterialProperty.MP_ROUGHNESS)
        metal = node(ue.MaterialExpressionConstant, 0, 360)
        metal.set_editor_property("r", 0.82 if name == "BrushedSteel" else 0)
        graph.connect_material_property(metal, "", ue.MaterialProperty.MP_METALLIC)
        graph.recompile_material(material)
        if not assets.save_loaded_asset(material, only_if_is_dirty=False):
            raise RuntimeError(f"Could not save {name}")


if __name__ == "__main__":
    try:
        import unreal
    except ImportError:
        bake()
    else:
        import_finishes(unreal)
