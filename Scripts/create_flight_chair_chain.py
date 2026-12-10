"""Bake interlocking oval links for a flight chair suspension strand."""
import math
import sys
from pathlib import Path

import bpy

sys.path.insert(0, str(Path(__file__).resolve().parent))
from create_coaster_train import export, material


def main():
    folder = Path(sys.argv[sys.argv.index("--") + 1]).resolve()
    folder.mkdir(parents=True, exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)

    # Author the profile at full size, then normalize its length for Unreal's per-strand scale.
    span = 7.5
    link_pitch = .12
    link_count = 62
    major, minor, wire = .075, .030, .009
    around_link, around_wire = 10, 4
    vertices, quads = [], []
    for link in range(link_count):
        first = len(vertices)
        center = (link - (link_count - 1) / 2) * link_pitch
        for step in range(around_link):
            angle = 2 * math.pi * step / around_link
            u, v = math.cos(angle), math.sin(angle)
            normal_x, normal_z = u / minor, v / major
            norm = math.hypot(normal_x, normal_z)
            for side in range(around_wire):
                rotation = 2 * math.pi * side / around_wire
                across = wire * math.cos(rotation)
                x = minor * u + across * normal_x / norm
                y = wire * math.sin(rotation)
                z = (center + major * v + across * normal_z / norm) / span
                vertices.append((x, y, z) if link % 2 == 0 else (-y, x, z))
        for step in range(around_link):
            current = first + step * around_wire
            following = first + (step + 1) % around_link * around_wire
            for side in range(around_wire):
                next_side = (side + 1) % around_wire
                quads.append((current + side, current + next_side, following + next_side, following + side))

    mesh = bpy.data.meshes.new("Oval steel links")
    mesh.from_pydata(vertices, [], quads)
    mesh.update()
    for face in mesh.polygons:
        face.use_smooth = True
    chain = bpy.data.objects.new("FlightChairChain", mesh)
    bpy.context.collection.objects.link(chain)
    mesh.materials.append(material("Steel", (.28, .30, .31), .43, .72))
    export(chain.name, folder)


if __name__ == "__main__":
    main()
