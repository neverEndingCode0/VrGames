"""Separate the cockpit wheel from the imported body and build a steerable replacement."""
import math
import sys
from pathlib import Path

import bmesh
import bpy

sys.path.insert(0, str(Path(__file__).resolve().parent))
from create_coaster_train import export, finish, material, tube


def remove_baked_wheel(body):
    mesh = body.data
    atlas = bpy.data.images.get("BumperCar_basecolor")
    if atlas is None:
        raise RuntimeError("The original bumper car paint is unavailable.")
    pixels = atlas.pixels[:]
    width, height = atlas.size
    uv = mesh.uv_layers.active.data
    removed = set()
    for face in mesh.polygons:
        x, y, z = face.center
        distance = .74*(x-.155)-.67*(z-.593)
        if not (.021 < x < .292 and abs(y) < .183 and .445 < z < .749 and abs(distance) < .068):
            continue
        colors = []
        for loop in face.loop_indices:
            s, t = uv[loop].uv
            start = 4*(int((s%1)*width)+int((t%1)*height)*width)
            colors.append(max(pixels[start:start+3]))
        if sum(colors)/len(colors) < .33:
            removed.add(face.index)
    if not 80 <= len(removed) <= 900:
        raise RuntimeError(f"Unexpected baked steering wheel region: {len(removed)} faces.")
    editable = bmesh.new()
    editable.from_mesh(mesh)
    editable.faces.ensure_lookup_table()
    bmesh.ops.delete(editable, geom=[editable.faces[index] for index in sorted(removed)], context="FACES")
    editable.to_mesh(mesh)
    editable.free()
    mesh.update()
    print(f"Removed {len(removed)} baked steering faces; {len(mesh.polygons)} body faces remain.")


def build_wheel():
    rubber = material("WheelRubber", (.024,.023,.022),.66,0)
    trim = material("WheelMetal", (.24,.25,.26),.34,.70)
    center = material("WheelHub", (.030,.047,.052),.43,.18)
    bpy.ops.mesh.primitive_torus_add(major_segments=56, minor_segments=12,
        location=(0,0,0), rotation=(0,math.pi/2,0), major_radius=.138, minor_radius=.019)
    rim = bpy.context.object
    rim.name = "Molded rubber rim"
    finish(rim,rubber)
    tube("Steering column boot", (.018,0,0),(.084,0,0),.036,center,24)
    tube("Hub shell", (-.021,0,0),(.027,0,0),.049,center,28)
    tube("Recessed hub seal", (-.026,0,0),(-.020,0,0),.029,trim,28)
    tube("Hub button", (-.030,0,0),(-.024,0,0),.024,center,28)
    for angle in (math.pi/2, 7*math.pi/6, 11*math.pi/6):
        c, s = math.cos(angle), math.sin(angle)
        tube("Spoke", (0,c*.043,s*.043),(.004,c*.132,s*.132),.013,center,14)
        tube("Spoke insert", (-.011,c*.057,s*.057),(-.008,c*.112,s*.112),.006,trim,12)


def main():
    source, staging = (Path(value).resolve() for value in sys.argv[sys.argv.index("--")+1:])
    staging.mkdir(parents=True,exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=str(source))
    body = next(obj for obj in bpy.context.scene.objects if obj.type == "MESH")
    remove_baked_wheel(body)
    export("BumperCockpitBody",staging)
    build_wheel()
    export("BumperSteeringWheel",staging)


if __name__ == "__main__":
    main()
