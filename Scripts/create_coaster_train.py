"""Bake the original three-across park train meshes with Blender."""
import math
import sys
from pathlib import Path

import bpy
from mathutils import Vector


def material(name, color, roughness, metallic=0):
    result = bpy.data.materials.new(name)
    result.diffuse_color = (*color, 1)
    result.use_nodes = True
    surface = result.node_tree.nodes.get("Principled BSDF")
    surface.inputs["Base Color"].default_value = (*color, 1)
    surface.inputs["Roughness"].default_value = roughness
    surface.inputs["Metallic"].default_value = metallic
    return result


def finish(obj, paint, bevel=0):
    obj.data.materials.append(paint)
    for face in obj.data.polygons:
        face.use_smooth = True
    if bevel:
        modifier = obj.modifiers.new("Fillets", "BEVEL")
        modifier.width = bevel
        modifier.segments = 3
        modifier = obj.modifiers.new("Weighted normals", "WEIGHTED_NORMAL")
        modifier.keep_sharp = True
        bpy.context.view_layer.objects.active = obj
        for mod in tuple(obj.modifiers):
            bpy.ops.object.modifier_apply(modifier=mod.name)
    return obj


def block(name, where, size, paint, bevel=.012, pitch=0):
    bpy.ops.mesh.primitive_cube_add(size=1, location=where)
    obj = bpy.context.object
    obj.name = name
    obj.scale = size
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    obj.rotation_euler.y = math.radians(pitch)
    return finish(obj, paint, bevel)


def tube(name, start, end, radius, paint, sides=16):
    a, b = Vector(start), Vector(end)
    bpy.ops.mesh.primitive_cylinder_add(vertices=sides, radius=radius, depth=(a-b).length, location=(a+b)*.5)
    obj = bpy.context.object
    obj.name = name
    obj.rotation_euler = (b-a).to_track_quat("Z", "Y").to_euler()
    return finish(obj, paint, min(radius*.19,.003))


def sweep(name, points, radius, paint):
    curve = bpy.data.curves.new(name, "CURVE")
    curve.dimensions = "3D"
    curve.resolution_u = 6
    curve.bevel_depth = radius
    curve.bevel_resolution = 3
    curve.use_fill_caps = True
    spline = curve.splines.new("BEZIER")
    spline.bezier_points.add(len(points)-1)
    for knot, point in zip(spline.bezier_points, points):
        knot.co = point
        knot.handle_left_type = "AUTO"
        knot.handle_right_type = "AUTO"
    obj = bpy.data.objects.new(name, curve)
    bpy.context.collection.objects.link(obj)
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.convert(target="MESH")
    return finish(bpy.context.object, paint)


def loft(name, rings, paint):
    """Superelliptic cross sections along the chassis centreline."""
    points, faces = [], []
    count = 28
    for x, half_width, low, high in rings:
        for step in range(count):
            angle = step*math.tau/count
            across, up = math.cos(angle), math.sin(angle)
            y = math.copysign(abs(across)**.56, across)*half_width
            z = (high+low)*.5+math.copysign(abs(up)**.58,up)*(high-low)*.5
            points.append((x,y,z))
    for row in range(len(rings)-1):
        for col in range(count):
            a = row*count+col
            b = row*count+(col+1)%count
            faces.append((a,b,b+count,a+count))
    faces.extend([tuple(reversed(range(count))),
                  tuple(range(len(points)-count,len(points)))])
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(points,[],faces)
    mesh.update()
    obj = bpy.data.objects.new(name,mesh)
    bpy.context.collection.objects.link(obj)
    return finish(obj,paint)



def seat_back(across, paint):
    """Moulded back with tapered shoulders, recessed waist and eased edges."""
    profile = (
        (.640, .160, -.369, .048), (.674, .230, -.380, .070),
        (.746, .255, -.396, .080), (.852, .232, -.418, .084),
        (.989, .259, -.445, .082), (1.077, .282, -.462, .074),
        (1.161, .251, -.479, .073), (1.251, .203, -.497, .067),
        (1.302, .139, -.510, .044), (1.319, .045, -.517, .028),
    )
    count = 24
    vertices = []
    for height, width, depth, thickness in profile:
        for index in range(count):
            angle = math.tau * index / count
            x, y = math.cos(angle), math.sin(angle)
            vertices.append((depth + math.copysign(abs(x)**.62, x)*thickness,
                             across + math.copysign(abs(y)**.58, y)*width, height))
    faces = [tuple(reversed(range(count)))]
    for start in range(0, len(vertices)-count, count):
        for index in range(count):
            a = start + index
            b = start + (index+1) % count
            faces.append((a, b, b+count, a+count))
    faces.append(tuple(range(len(vertices)-count, len(vertices))))
    mesh = bpy.data.meshes.new("Moulded composite seat back")
    mesh.from_pydata(vertices, [], faces)
    mesh.update()
    obj = bpy.data.objects.new(mesh.name, mesh)
    bpy.context.collection.objects.link(obj)
    return finish(obj, paint)


def export(name, folder):
    bpy.ops.object.select_all(action="SELECT")
    bpy.context.view_layer.objects.active = bpy.context.selected_objects[0]
    bpy.ops.object.join()
    obj = bpy.context.object
    obj.name = name
    bpy.context.scene.cursor.location = (0,0,0)
    bpy.ops.object.origin_set(type="ORIGIN_CURSOR")
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    bpy.ops.export_scene.fbx(filepath=str(folder/f"{name}.fbx"), use_selection=True,
                             axis_forward="-Y", axis_up="Z", apply_unit_scale=True,
                             mesh_smooth_type="FACE", add_leaf_bones=False)
    bpy.ops.object.delete(use_global=False)


def main():
    destination = Path(sys.argv[sys.argv.index("--")+1]).resolve()
    destination.mkdir(parents=True,exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    shell = material("Shell", (.025,.17,.175),.32,.15)
    enamel = material("Enamel", (.63,.115,.06),.35,.12)
    ivory = material("Ivory", (.76,.56,.28),.54,.16)
    frame = material("Frame", (.053,.06,.073),.54,.25)
    steel = material("Hardware", (.35,.39,.42),.32,.65)
    rubber = material("Rubber", (.027,.029,.03),.8)
    cushion = material("Cushion", (.13,.048,.034),.63)
    silver = material("Grip", (.22,.24,.25),.47,.8)
    guard = material("Guard", (.31,.083,.024),.67)
    tread = material("Tread", (.035,.041,.044),.75)

    rings = [(-.98,.91,.17,.34),(-.88,1.04,.14,.43),(-.62,1.11,.13,.48),
             (.26,1.12,.13,.46),(.61,1.08,.15,.39),(.85,.96,.19,.33),(.99,.75,.23,.30)]
    loft("Fibreglass carbody",rings,shell)
    block("Walk-in deck",(.02,0,.405),(1.52,1.98,.08),frame,.033)
    block("Welded underframe",(-.06,0,.15),(1.48,1.45,.19),frame,.044)
    block("Tow eye housing",(-.96,0,.136),(.15,.29,.16),steel,.031)
    block("Articulated drawbar",(1.02,0,.129),(.19,.14,.13),frame,.029)
    block("Front shield",(.726,0,.435),(.32,1.75,.17),enamel,.079)
    block("Front brightwork",(.872,0,.425),(.041,1.56,.042),ivory,.018)
    for side in (-1,1):
        stripe = [(x,side*(width+.007),low+(high-low)*.54) for x,width,low,high in rings]
        sweep("Hull coachline",stripe,.015,ivory)
        block("Boarding tread",(.26,side*1.064,.413),(.51,.14,.046),tread,.017)
        for step in range(7):
            block("Raised tread rib",(.055+step*.068,side*1.077,.437),
                  (.026,.108,.008),tread,.002)
        for fastener in (.043,.470):
            tube("Recessed tread screw",(fastener,side*1.072,.434),
                 (fastener,side*1.072,.441),.009,steel,8)
        block("Side inspection cover",(-.43,side*1.102,.344),(.58,.035,.114),enamel,.017)
        for row in range(6):
            block("Cooling slot",(-.65+.079*row,side*1.121,.349),(.047,.012,.028),frame,.004)
        for x in (-.63,.60):
            y = side*.54
            tube("Road wheel",(x,y-.060,.139),(x,y+.060,.139),.088,rubber)
            tube("Wheel hub",(x,y+side*.059,.139),(x,y+side*.080,.139),.052,steel)
            tube("Axle cap",(x,y+side*.078,.139),(x,y+side*.097,.139),.025,ivory)
            tube("Upstop roller",(x,y-.053,-.061),(x,y+.053,-.061),.043,rubber)
            block("Bogie yoke",(x,y+side*.11,.075),(.19,.073,.24),steel,.025)
            block("Rail guide bracket",(x+.12,y+side*.086,.041),(.10,.067,.114),frame,.015)
            guide_y = side*.672
            tube("Lateral guide roller",(x+.12,guide_y,-.025),(x+.12,guide_y,.028),.055,rubber)
            tube("Guide roller axle",(x+.12,guide_y,.026),(x+.12,guide_y,.065),.020,steel,12)
    for y in (-.66,0,.66):
        block("Seat pedestal",(-.24,y,.498),(.69,.568,.17),frame,.043)
        block("Sculpted seat pan",(-.105,y,.621),(.58,.487,.133),cushion,.068,-4)
        seat_back(y,frame)
        block("Rear service panel",(-.523,y,.904),(.041,.337,.322),shell,.029,-11)
        for side in (-1,1):
            tube("Rear service fastener",(-.548,y+side*.119,.841),
                 (-.554,y+side*.119,.841),.008,steel,8)
        block("Lumbar pad",(-.322,y,.919),(.115,.449,.595),cushion,.050,-11)
        block("Head pad",(-.378,y,1.227),(.141,.379,.223),cushion,.067,-11)
        for side in (-1,1):
            block("Seat bolster",(-.177,y+side*.214,.722),(.38,.102,.14),cushion,.048)
            tube("Pivot housing",(-.36,y+side*.276,1.185),(-.36,y+side*.315,1.185),.063,steel)
            tube("Pivot cap",(-.36,y+side*.311,1.185),(-.36,y+side*.330,1.185),.031,ivory)
    export("CoasterTrainBody",destination)

    # The pivot sits between the two bearings. Local +X is forward when closed.
    arms = [(0,.262,0),(.15,.254,0),(.33,.221,-.104),(.48,.210,-.303),(.515,.166,-.395)]
    for side in (-1,1):
        mirrored = [(x,y*side,z) for x,y,z in arms]
        sweep("Restraint tube",mirrored,.027,steel)
        sweep("Shoulder cushion",mirrored[1:4],.044,guard)
        tube("Textured grab handle",(.421,side*.22,-.301),(.484,side*.25,-.230),.024,rubber)
        tube("Grip mounting boss",(.423,side*.217,-.303),(.407,side*.209,-.327),.031,silver)
    sweep("Restraint lower bridge",[(.515,-.166,-.395),(.546,0,-.410),(.515,.166,-.395)],.032,steel)
    sweep("Padded crossbar",[(.517,-.118,-.398),(.546,0,-.410),(.517,.118,-.398)],.038,guard)
    block("Buckle housing",(.543,0,-.415),(.10,.11,.068),frame,.016)
    block("Buckle release",(.565,0,-.381),(.039,.057,.011),enamel,.007)
    export("CoasterRestraint",destination)


if __name__ == "__main__":
    main()
