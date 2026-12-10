"""Bake two mobile fan palm meshes. Run with Blender in background mode."""
import math
from pathlib import Path
import random
import sys

import bpy
from mathutils import Vector


def bake(output, name, seed, lean):
    rng = random.Random(seed)
    vertices, faces, slots, colors, uv = [], [], [], [], []

    def point(position, color, coordinate=(0, 0)):
        index = len(vertices)
        vertices.append(tuple(position))
        colors.append((*color, 1))
        uv.append(coordinate)
        return index

    def face(indices, slot):
        faces.append(indices)
        slots.append(slot)

    def tube(samples, sides, slot, color):
        for n, (center, radius) in enumerate(samples):
            axis = samples[min(n+1, len(samples)-1)][0] - samples[max(0, n-1)][0]
            axis.normalize()
            right = axis.cross(Vector((0, 1, 0))).normalized()
            other = axis.cross(right)
            for j in range(sides):
                angle = math.tau*j/sides
                offset = right*math.cos(angle)+other*math.sin(angle)
                grain = rng.uniform(.89, 1.12)
                point(center+radius*offset, tuple(c*grain for c in color), (j/sides, center.z))
            if n:
                first = len(vertices)-sides*2
                for j in range(sides):
                    a = first+j
                    b = first+(j+1)%sides
                    face((a,b,b+sides,a+sides), slot)

    crown = Vector((lean, -.14, 5.68))
    trunk = []
    for index in range(34):
        t = index/33
        center = Vector((lean*t*t+.065*math.sin(t*math.pi), -.14*t, 5.73*t))
        radius = .13+.15*math.exp(-t*13)+.031*t+.045*t**8
        radius *= 1+(.05 if index%2 else -.035)*math.sin(.8*index)**2
        trunk.append((center, radius))
    tube(trunk, 12, 0, (.24,.171,.102))

    for leaf in range(25):
        bearing = leaf*2.399963 + rng.uniform(-.16,.16)
        along = Vector((math.cos(bearing),math.sin(bearing),0))
        across = Vector((-along.y,along.x,0))
        dry = leaf < 5
        t = leaf/24
        foot = crown+along*(.13-.07*t)+Vector((0,0,-.30+.64*t))
        stalk_length = rng.uniform(.46,.61)*(.85+.22*t)
        stalk_rise = -.20+.66*t + rng.uniform(-.06,.07)
        hinge = foot+along*stalk_length+Vector((0,0,stalk_rise))
        kink = foot.lerp(hinge,.53)+Vector((0,0,.046))
        color = (.185,.114,.049) if dry else (.115,.174,.066)
        tube(((foot,.031),(kink,.018),(hinge,.008)), 5, 0, color)

        blades = 13 if dry else 17
        spread = rng.uniform(1.12,1.30)
        length = rng.uniform(.66,.91)
        for finger in range(blades):
            fraction = finger/(blades-1)*2-1
            fan = fraction*spread
            ray = along*math.cos(fan)+across*math.sin(fan)
            edge = Vector((-ray.y,ray.x,0))
            radius = length*(1-.22*abs(fraction))*rng.uniform(.88,1.09)
            droop = rng.uniform(.12,.27)+(.56 if dry else .12*(1-t))
            lift = (.14+.24*t)*(1-.37*abs(fraction))
            width = rng.uniform(.84,1.15)*(.051 if dry else .064)
            pigment = rng.uniform(.83,1.16)
            base = (.22,.133,.060) if dry else (
                .080+.050*t, .157+.064*t, .039+.024*t)
            for k, travel in enumerate((0,.23,.49,.73,1)):
                center = hinge+ray*(travel*radius)
                center.z += lift*math.sin(travel*math.pi)-droop*travel**2
                shoulder = width*(.09,.73,1,.74,.014)[k]
                start = len(vertices)
                for side in (-1,0,1):
                    ridge = .018*math.sin(math.pi*travel) if side == 0 else 0
                    shade = pigment*(.68 if side < 0 else .94 if side > 0 else 1.16)
                    shade *= .81+.19*math.sin(math.pi*travel*.86)
                    point(center+edge*(side*shoulder)+Vector((0,0,ridge)),
                          tuple(c*shade for c in base))
                if k:
                    face((start-3,start,start+1,start-2),1)
                    face((start-2,start+1,start+2,start-1),1)

    top = max(v[2] for v in vertices)
    boundary = max(math.hypot(v[0],v[1]) for v in vertices)
    limit = min(1,1.59/boundary)
    vertices = [(x*limit,y*limit,z*6.4/top) for x,y,z in vertices]
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(vertices, [], faces)
    mesh.update()
    for material in ("Trunk", "Fronds"):
        mesh.materials.append(bpy.data.materials.get(material) or bpy.data.materials.new(material))
    for poly, slot in zip(mesh.polygons, slots):
        poly.material_index = slot
        poly.use_smooth = slot == 0
    tint = mesh.color_attributes.new(name="Color", type="FLOAT_COLOR", domain="POINT")
    tint.data.foreach_set("color", [value for rgba in colors for value in rgba])
    layer = mesh.uv_layers.new(name="UVMap")
    for loop in mesh.loops:
        layer.data[loop.index].uv = uv[loop.vertex_index]
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.export_scene.fbx(filepath=str(output/f"{name}.fbx"), use_selection=True,
                            axis_forward="-Y", axis_up="Z", mesh_smooth_type="FACE",
                            colors_type="LINEAR")
    mesh.calc_loop_triangles()
    print(f"{name}: {len(mesh.loop_triangles)} triangles, height 6.4 m")


if __name__ == "__main__":
    path = Path(sys.argv[sys.argv.index("--")+1])
    bpy.ops.wm.read_factory_settings(use_empty=True)
    path.mkdir(parents=True, exist_ok=True)
    for variant, (seed, lean) in enumerate(((37201,.16),(46207,-.28))):
        bake(path,f"LayeredFanPalm{variant+1}",seed,lean)
