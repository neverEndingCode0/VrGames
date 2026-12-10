"""Build a mobile tree mesh from the CC0 Poly Haven Tree Small 02 glTF.

Run Blender headless with --python and pass the source folder and output folder
after --. The source folder must include the 1K leaf alpha image.
"""
import json
import math
from pathlib import Path
import sys

import bpy
import numpy as np


def data_array(source, document, accessor_index):
    accessor = document["accessors"][accessor_index]
    view = document["bufferViews"][accessor["bufferView"]]
    dtype = {5126: "<f4", 5125: "<u4", 5123: "<u2"}[accessor["componentType"]]
    components = {"SCALAR": 1, "VEC2": 2, "VEC3": 3}[accessor["type"]]
    offset = view.get("byteOffset", 0) + accessor.get("byteOffset", 0)
    return np.memmap(source, mode="r", dtype=dtype, offset=offset,
                     shape=(accessor["count"], components))


def to_blender(points):
    return points[:, (0, 2, 1)] * (1, -1, 1)


def create_mesh(name, vertices, triangles, coords, material):
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(vertices, [], triangles)
    uv = mesh.uv_layers.new(name="UVMap")
    loop_indices = np.zeros(len(mesh.loops), dtype=np.int32)
    mesh.loops.foreach_get("vertex_index", loop_indices)
    uv.data.foreach_set("uv", np.ascontiguousarray(coords[loop_indices], dtype=np.float32).ravel())
    mesh.materials.append(material)
    mesh.update()
    model = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(model)
    return model


def make_bark(name, primitive, source, document, ratio):
    positions = to_blender(data_array(source, document, primitive["attributes"]["POSITION"]))
    texcoord = np.array(data_array(source, document, primitive["attributes"]["TEXCOORD_0"]))
    texcoord[:, 1] = 1 - texcoord[:, 1]
    triangles = data_array(source, document, primitive["indices"]).reshape((-1, 3))
    model = create_mesh(name, positions.tolist(), triangles.tolist(), texcoord, bpy.data.materials.new(name))
    bpy.context.view_layer.objects.active = model
    reduce = model.modifiers.new(name="Bark triangles", type="DECIMATE")
    reduce.ratio = ratio
    bpy.ops.object.modifier_apply(modifier=reduce.name)
    model.data.polygons.foreach_set("use_smooth", np.ones(len(model.data.polygons), dtype=np.bool_))
    return model


def sprite_grid(source, png):
    size = 512
    rgb = bpy.data.images.load(str(source / "textures/tree_small_02_leaves_diff_1k.jpg"))
    alpha = bpy.data.images.load(str(source / "textures/tree_small_02_leaves_alpha_1k.png"))
    alpha.colorspace_settings.name = "Non-Color"
    color = np.array(rgb.pixels[:], dtype=np.float32).reshape((1024, 1024, 4))
    mask = np.array(alpha.pixels[:], dtype=np.float32).reshape((1024, 1024, 4))
    # The original atlas stores whole leaf and twig patches. Crop twelve
    # individual leaf silhouettes clear of adjoining patches.
    boxes = [(39,33,133,91),(144,34,225,75),(18,119,129,180),
             (137,110,235,160),(26,201,136,271),(30,287,119,344),
             (129,251,258,328),(47,380,134,448),(158,363,264,427),
             (356,99,432,152),(435,111,534,185),(448,229,545,282)]
    crops = []
    for x0, y0, x1, y1 in boxes:
        x0, y0, x1, y1 = [round(v * 1024 / 640) for v in (x0, y0, x1, y1)]
        patch = color[1024-y1:1024-y0, x0:x1].copy()
        patch[:, :, 3] = mask[1024-y1:1024-y0, x0:x1, 0]
        # Fade the outer rows so a neighboring leaf cropped by the rectangle leaves no straight edge.
        edge = np.minimum.outer(np.minimum(np.arange(patch.shape[0]), np.arange(patch.shape[0])[::-1]),
                                np.minimum(np.arange(patch.shape[1]), np.arange(patch.shape[1])[::-1]))
        patch[:, :, 3] *= np.clip(edge / 3, 0, 1)
        crops.append(patch)

    rng = np.random.default_rng(7810)
    atlas = np.zeros((size, size, 4), dtype=np.float32)
    yy, xx = np.mgrid[:256, :256]
    for variant in range(4):
        tile = np.zeros((256, 256, 4), dtype=np.float32)
        for leaf in range(28):
            angle = leaf * 2.399963 + variant + rng.uniform(-.36, .36)
            radius = 92 * math.sqrt((leaf + .4) / 28)
            midx = 128 + math.cos(angle) * radius
            midy = 128 + math.sin(angle) * radius * .86
            turn = angle + rng.uniform(-1.15, 1.15)
            patch = crops[(leaf * 7 + variant * 3) % len(crops)]
            patch_height, patch_width = patch.shape[:2]
            span = rng.uniform(38, 70)
            px = (math.cos(turn)*(xx-midx) + math.sin(turn)*(yy-midy))*patch_width/span + patch_width*.5
            py = (-math.sin(turn)*(xx-midx) + math.cos(turn)*(yy-midy))*patch_height/(span*.61) + patch_height*.5
            inside = (px >= 0) & (px < patch_width) & (py >= 0) & (py < patch_height)
            stamp = np.zeros_like(tile)
            stamp[inside] = patch[py[inside].astype(int), px[inside].astype(int)]
            stamp[:, :, :3] *= rng.uniform(.76, 1.16)
            weight = stamp[:, :, 3:4]
            tile[:, :, :3] = stamp[:, :, :3]*weight + tile[:, :, :3]*(1-weight)
            tile[:, :, 3:4] = weight + tile[:, :, 3:4]*(1-weight)
        tile[:, :, :3] /= np.maximum(tile[:, :, 3:4], 1e-6)
        tile[:, :, :3] = np.where(tile[:, :, 3:4] > .01, tile[:, :, :3], (.10, .21, .07))
        x = (variant % 2) * 256
        y = (variant // 2) * 256
        atlas[y:y+256,x:x+256] = tile
    image = bpy.data.images.new("Broadleaf twigs", width=size, height=size, alpha=True)
    image.pixels.foreach_set(atlas.ravel())
    image.filepath_raw = str(png)
    image.file_format = "PNG"
    image.save()


def make_canopy(positions):
    points = to_blender(positions[::8])
    cell_size = .25
    cells = np.floor(points / cell_size).astype(np.int32)
    _, ix, counts = np.unique(cells, axis=0, return_inverse=True, return_counts=True)
    centers = np.stack([np.bincount(ix, weights=points[:, i]) / counts for i in range(3)], axis=-1)
    rng = np.random.default_rng(5242)
    valid = np.flatnonzero(counts >= 3)
    # Weighted sampling retains the crown silhouette while reserving cards for the sparse branch tips.
    density = np.sqrt(counts[valid])
    count = min(248, len(valid))
    chosen = rng.choice(valid, count, replace=False, p=density / density.sum())
    xyz, faces, uv = [], [], []
    up = np.array([0, 0, 1.0])
    for index, center in enumerate(centers[chosen]):
        for view in range(3):
            angle = view * math.pi / 3 + index * 2.399963
            along = np.array([math.cos(angle), math.sin(angle), 0.0])
            side = np.cross(up, along)
            tilt = rng.uniform(-.47, .47)
            upright = up*math.cos(tilt) + side*math.sin(tilt)
            spread = rng.uniform(.245, .355)
            if counts[chosen[index]] < 20:
                spread *= .86
            pivot = center + rng.uniform(-.08, .08, 3)
            start = len(xyz)
            for horizontal, vertical in ((-1,-1),(1,-1),(1,1),(-1,1)):
                xyz.append(pivot + spread*(horizontal*along + vertical*.84*upright))
            faces.extend(((start,start+1,start+2),(start,start+2,start+3)))
            col = ((index + view) % 2) * .5
            row = ((index + view) % 4 // 2) * .5
            uv.extend(((col+.001,row+.001),(col+.499,row+.001),
                       (col+.499,row+.499),(col+.001,row+.499)))
    return create_mesh("Leaves", np.array(xyz).tolist(), faces, np.array(uv), bpy.data.materials.new("Leaves"))


def main(source, output):
    document = json.loads((source / "tree_small_02.gltf").read_text())
    binary = source / "tree_small_02.bin"
    branches, leaves, trunk = document["meshes"][0]["primitives"]
    output.mkdir(parents=True, exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bough = make_bark("Branches", branches, binary, document, .024)
    stem = make_bark("Trunk", trunk, binary, document, .078)
    canopy = make_canopy(data_array(binary, document, leaves["attributes"]["POSITION"]))
    # Join so slot ordering is predictable and all three sections share the trunk pivot.
    bpy.ops.object.select_all(action="DESELECT")
    for part in (stem, bough, canopy):
        part.select_set(True)
    bpy.context.view_layer.objects.active = stem
    bpy.ops.object.join()
    stem.name = "ParkBroadleaf"
    for v in stem.data.vertices:
        v.co *= 1.09
    bpy.ops.export_scene.fbx(filepath=str(output / "ParkBroadleaf.fbx"), use_selection=True,
                            axis_forward="-Y", axis_up="Z", add_leaf_bones=False, mesh_smooth_type="FACE")
    sprite_grid(source, output / "BroadleafTwigs.png")
    stem.data.calc_loop_triangles()
    print(f"CHILDLIKE TREE {len(stem.data.loop_triangles)} triangles; source height 4.53m")


if __name__ == "__main__":
    if "--" in sys.argv:
        main(*(Path(arg) for arg in sys.argv[sys.argv.index("--")+1:]))
