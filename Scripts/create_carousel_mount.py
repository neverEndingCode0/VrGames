"""Refit the painted carousel horse and soften its carved mane and tail."""
from collections import defaultdict
import sys
from pathlib import Path

import bpy
from mathutils import Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
from create_coaster_train import export


def ramp(low, high, value):
    ratio = max(0.0, min(1.0, (value-low)/(high-low)))
    return ratio*ratio*(3-2*ratio)


def polish_carving(mesh, texture):
    # GLTF splits some geometric points at texture seams. Work on one position per
    # seam, then apply the same offset to all of its UV vertices.
    position_index = {}
    positions = []
    membership = []
    neighbours = defaultdict(set)
    for vertex in mesh.vertices:
        key = tuple(round(component, 5) for component in vertex.co)
        index = position_index.setdefault(key, len(positions))
        if index == len(positions):
            positions.append(vertex.co.copy())
        membership.append(index)
    for edge in mesh.edges:
        a, b = (membership[index] for index in edge.vertices)
        if a != b:
            neighbours[a].add(b)
            neighbours[b].add(a)

    pixels = texture.pixels[:]
    width, height = texture.size
    uv = mesh.uv_layers.active.data
    samples = defaultdict(list)
    original_normals = [normal.vector.copy() for normal in mesh.corner_normals]
    for loop in mesh.loops:
        index = membership[loop.vertex_index]
        point = positions[index]
        mane = ramp(.32,.43,point.y)*(1-ramp(.89,.99,point.y))*ramp(1.24,1.38,point.z)
        tail = (1-ramp(-.89,-.71,point.y))*.68
        if max(mane, tail) <= 0:
            continue
        tx, ty = uv[loop.index].uv
        x, y = int((tx%1)*width), int((ty%1)*height)
        start = (y*width+x)*4
        red, green, blue = pixels[start:start+3]
        rust = ramp(.065,.15,red-max(green,blue))*(1-ramp(.42,.58,red))
        samples[index].append(max(mane,tail)*rust)
    weights = [sum(samples[i])/len(samples[i]) if samples[i] else 0 for i in range(len(positions))]
    if sum(weight > .5 for weight in weights) < 150:
        raise RuntimeError("Could not identify the baked mane and tail in the source UVs.")

    polished = [point.copy() for point in positions]
    for amount in (.56,-.22,.56,-.22,.46):
        adjusted = polished.copy()
        for index, weight in enumerate(weights):
            adjacent = neighbours[index]
            if weight <= 0 or len(adjacent) < 3:
                continue
            center = sum((polished[other] for other in sorted(adjacent)), Vector())/len(adjacent)
            adjusted[index] = polished[index].lerp(center,amount*weight)
        polished = adjusted
    for vertex in mesh.vertices:
        index = membership[vertex.index]
        displacement = polished[index]-positions[index]
        if displacement.length > .038:
            displacement = displacement.normalized()*.038
        vertex.co += displacement
    mesh.update()

    sums = [Vector() for _ in positions]
    for poly in mesh.polygons:
        normal = poly.normal*poly.area
        for index in poly.vertices:
            sums[membership[index]] += normal
    normals = []
    for loop, original in zip(mesh.loops,original_normals):
        index = membership[loop.vertex_index]
        smooth = sums[index].normalized()
        weight = weights[index]
        if weight > 0 and original.dot(smooth) > .15:
            original = original.lerp(smooth,min(1.0,weight*1.18)).normalized()
        normals.append(original)
    mesh.normals_split_custom_set(normals)
    print(f"Smoothed {sum(weight > .25 for weight in weights)} geometric points across {len(mesh.polygons)} original faces")


def main():
    source, staging = (Path(value) for value in sys.argv[sys.argv.index("--") + 1:])
    staging.mkdir(parents=True, exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=str(source.resolve()))
    changed = 0
    for horse in bpy.context.scene.objects:
        if horse.type != "MESH":
            continue
        texture = bpy.data.images.get("CarouselHorse_basecolor")
        if texture is None:
            raise RuntimeError("The original carousel paint texture is unavailable.")
        polish_carving(horse.data,texture)
        # Keep the baked collar and its UVs. The remaining pole is game geometry.
        for vertex in horse.data.vertices:
            p = vertex.co
            in_collar = (p.x - .02)**2 + (p.y - .252)**2 < .084**2
            if in_collar and p.z > 1.35:
                p.z = 1.35 + (p.z - 1.35)*.106
                changed += 1
        horse.data.update()
    if changed < 6:
        raise RuntimeError("The expected baked pole was missing from the horse mesh.")
    export("CarouselMount", staging.resolve())


if __name__ == "__main__":
    main()
