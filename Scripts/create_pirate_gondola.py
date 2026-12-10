"""Bake the open-deck pirate ship and its hinged lap bar in metres."""
import math
import random
import sys
from pathlib import Path

import bpy

sys.path.insert(0, str(Path(__file__).resolve().parent))
from create_coaster_train import block, export, finish, material, sweep, tube


def plank_run(name, rows, band, bands, paint, shade, side):
    vertices = []
    for y, width, keel, sheer in rows:
        for edge in (band+.014, band+1-.014):
            t = edge / bands
            beam = width * (.28 + .72 * math.sin(t * math.pi/2)**.75)
            vertices.append((side*beam, y, keel+(sheer-keel)*t))
    faces = [(i, i+2, i+3, i+1) for i in range(0, len(vertices)-2, 2)]
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(vertices, [], faces if side > 0 else [face[::-1] for face in faces])
    mesh.update()
    uv = mesh.uv_layers.new()
    for loop in mesh.loops:
        i = loop.vertex_index
        uv.data[loop.index].uv = (vertices[i][1]/1.85, (band+(i % 2))*.17)
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    finish(obj, paint)
    if shade:
        obj.data.materials.append(shade)
        # Seams follow the plank lengths, so neighboring courses never line up.
        for face in obj.data.polygons:
            face.material_index = int(((face.index + band + (side > 0)) // 3) % 3 == 1)
    board = obj.modifiers.new("Plank thickness", "SOLIDIFY")
    board.thickness = .043
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.modifier_apply(modifier=board.name)
    return obj


def hull_point(section, course, side, offset=0):
    y, width, keel, sheer = section
    beam = width * (.28 + .72 * math.sin(course * math.pi / 2) ** .75)
    return side * (beam + offset), y, keel + (sheer - keel) * course


def riveted_panel(first, last, side, sheet, rivet):
    def point(along, course, offset):
        section = tuple(a + (b-a)*along for a,b in zip(first,last))
        return hull_point(section,course,side,offset)

    vertices = [point(t, course, .043)
                for t,course in ((.031,.53),(.969,.53),(.969,.72),(.031,.72))]
    mesh = bpy.data.meshes.new("Curved boiler plate")
    mesh.from_pydata(vertices, [], [(0,1,2,3) if side > 0 else (3,2,1,0)])
    mesh.update()
    uv = mesh.uv_layers.new()
    for loop in mesh.loops:
        index = loop.vertex_index
        uv.data[loop.index].uv = (vertices[index][1]*.6, vertices[index][2]*1.2)
    panel = bpy.data.objects.new("Riveted copper cladding", mesh)
    bpy.context.collection.objects.link(panel)
    finish(panel, sheet)
    flange = panel.modifiers.new("Sheet edge", "SOLIDIFY")
    flange.thickness = .016
    bpy.context.view_layer.objects.active = panel
    bpy.ops.object.modifier_apply(modifier=flange.name)
    for course in (.553,.695):
        for along in (.11,.50,.89):
            tube("Flush rivet",point(along,course,.046),point(along,course,.066),.018,rivet,8)


def main():
    destination = Path(sys.argv[sys.argv.index("--")+1]).resolve()
    destination.mkdir(parents=True, exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    timber = material("HullWood", (.27,.11,.038), .57)
    aged = material("HullWoodAged", (.23,.097,.043), .67)
    deck = material("DeckWood", (.35,.21,.098), .69)
    trim = material("Paint", (.024,.127,.131), .48)
    steel = material("Metal", (.16,.20,.21), .49, .76)
    brass = material("Brass", (.51,.31,.10), .49, .65)
    pad = material("Pad", (.125,.048,.027), .72)
    grip = material("Grip", (.025,.029,.030), .77)
    copper = material("CopperWeathered", (.42,.22,.085), .69, .60)
    piping = material("SeatPiping", (.29,.14,.068), .83)

    # Each section runs from the keel up to the outer rail. The ends rise above the seated rows.
    half = [(0,2.41,.82,2.40),(.78,2.40,.82,2.44),(1.66,2.36,.85,2.48),
            (2.53,2.24,.93,2.54),(3.38,2.02,1.10,2.68),(4.18,1.62,1.40,2.93),
            (4.84,1.14,1.85,3.27),(5.32,.67,2.35,3.66),(5.61,.22,2.87,3.98),
            (5.70,.025,3.24,4.08)]
    rows = [(-y,w,k,s) for y,w,k,s in half[:0:-1]] + half
    opening = .51
    edge = (opening, *(start+(end-start)*opening/half[1][0]
                       for start, end in zip(half[0][1:],half[1][1:])))
    sides_of_opening = ([row for row in rows if row[0] < -opening] + [(-edge[0],*edge[1:])],
                        [edge] + [row for row in rows if row[0] > opening])
    for side in (-1,1):
        for band in range(8):
            for run in sides_of_opening if band >= 5 else (rows,):
                plank_run("Clinker hull plank", run, band, 8,
                          trim if band == 7 else timber, None if band == 7 else aged, side)
        for run in sides_of_opening:
            sweep("Upper rail", [(side*w,y,s) for y,w,k,s in run], .072, trim)
            sweep("Brass sheer stripe", [(side*(w*.986+.029),y,k+(s-k)*.83) for y,w,k,s in run], .023, brass)
        for direction in (-1,1):
            armor = [(direction*y,w,k,s) for y,w,k,s in half[2:7]]
            if direction < 0:
                armor.reverse()
            for first,last in zip(armor, armor[1:]):
                riveted_panel(first,last,side,copper,brass)
            outer = [(direction*y,w,k,s) for y,w,k,s in half[3:8]]
            fixed_pipe = [hull_point(section,.755,side,.055) for section in outer]
            sweep("Boiler return pipe",fixed_pipe,.024,steel)
            for section in outer[1:-1]:
                tube("Pipe union", hull_point(section,.733,side,.055),
                     hull_point(section,.777,side,.055),.035,brass,10)
        for y in (-opening,opening):
            sweep("Boarding jamb", [(side*2.25,y,1.94),(side*edge[1],y,edge[3])], .057, trim)
            tube("Boarding grab", (side*2.19,y,1.99),(side*2.26,y,2.49),.027,steel)
        block("Boarding sill backing",(side*2.20,0,1.866),(.14,2*opening,.15),trim,.012)
        block("Boarding sill",(side*2.23,0,1.929),(.23,2*opening,.04),steel,.011)
        for row in range(-4,5):
            block("Sill grip",(side*2.24,row*.10,1.951),(.13,.018,.009),grip,.003)
        sweep("Keel shoe", [(side*w*.28,y,k+.018) for y,w,k,s in rows], .070, steel)
        for y,w,k,s in half[2:-2]:
            for length in (y,-y):
                tube("Sheer bolt", (side*(w-.028),length,s-.09),
                     (side*(w+.012),length,s-.09), .025, brass, 10)
        for y in (-3.85,3.85):
            tube("End rail", (side*1.38,y,2.53),(side*1.38,y,3.14),.035,steel)

    # A flat central load deck meets both landings. The end decks step up with the hull.
    lumber = random.Random(7605)
    for index in range(14):
        x = (index-6.5)*.31
        joints = (-3.94, lumber.uniform(-1.92,-.71), lumber.uniform(.66,1.92), 3.94)
        for segment, (start, end) in enumerate(zip(joints, joints[1:])):
            height = lumber.uniform(1.883,1.894)
            block("Deck board with staggered butt joint",(x,(start+end)*.5,height),
                  (.301,end-start-.008,.10),aged if (index+segment*3) % 7 == 2 else deck,.008)
    for x, y, width in ((-1.94,-1.72,.105),(1.93,-.67,.076),
                        (-1.92,2.80,.096),(1.95,1.74,.088)):
        length = lumber.uniform(.21,.35)
        block("Worn threshold insert",(x,y,1.945),(width,length,.007),aged,.003)
    for direction in (-1,1):
        tube("Bow grab",(-1.34,direction*4.20,2.70),(1.34,direction*4.20,2.70),.031,steel)
        block("Raised end deck",(0,direction*4.28,2.22),(2.45,.96,.15),deck,.067)
        block("End bulkhead",(0,direction*4.17,2.42),(2.55,.105,.56),trim,.05)
        tube("End rail",(-1.38,direction*3.85,3.14),(1.38,direction*3.85,3.14),.041,steel)
        tube("Stem fitting",(0,direction*5.58,3.51),(0,direction*5.58,4.09),.092,brass)
        tube("Cap finial",(0,direction*5.59,4.06),(0,direction*5.59,4.13),.139,brass)
        for index in range(3):
            y = direction*(.71+index*1.04)
            half_span = 1.76 if index < 2 else 1.59
            block("Bench mounting beam",(0,y,2.04),(2*half_span,.42,.20),steel,.036)
            block("Moulded bench cushion",(0,y,2.18),(2*half_span,.48,.16),pad,.073)
            block("Bench back frame",(0,y+direction*.245,2.50),(2*half_span,.125,.66),trim,.059)
            block("Bench back padding",(0,y+direction*.167,2.47),(2*half_span-.13,.122,.51),pad,.057)
            seam = half_span-.15
            tube("Upholstery upper seam",(-seam,y+direction*.113,2.684),
                 (seam,y+direction*.113,2.684),.009,piping,8)
            tube("Cushion piping",(-seam,y-direction*.232,2.199),
                 (seam,y-direction*.232,2.199),.009,piping,8)
            for side in (-1,1):
                x = side*half_span
                tube("Lap-bar bearing",(x-side*.046,y,2.52),(x+side*.061,y,2.52),.074,steel)
                tube("Bearing cap",(x+side*.061,y,2.52),(x+side*.081,y,2.52),.044,brass)
    export("PirateGondola", destination)

    # Local X is the hinge axis. Local Y points from the bench toward the riders' knees.
    for side in (-1,1):
        sweep("Bar arm", [(side*1.76,0,0),(side*1.72,.30,-.02),(side*1.52,.50,-.01)], .035, steel)
        tube("Grip sleeve",(side*.35,.51,-.01),(side*1.48,.51,-.01),.059,grip)
    sweep("Lap-bar cross tube",[(-1.52,.50,-.01),(0,.51,-.01),(1.52,.50,-.01)],.033,steel)
    export("PirateLapBar", destination)


if __name__ == "__main__":
    main()
