# Makes the meshes of the light reference scene, each a .glb file beside this script.
# Run headless: blender -b --factory-startup --python MakeLightReference.py
# Names after "--" make only those meshes: blender -b --factory-startup --python MakeLightReference.py -- Wedge
#
# Colors are linear, as glTF stores them. Sizes are in meters, as glTF stores them.

import math
import os
import sys

import bpy

OUTPUT = os.path.dirname(os.path.abspath(__file__))

# Watts to nits: the engine reads a glTF emission strength of 1 as 683 nits
NITS_PER_STRENGTH = 683.0


def clear():
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete()
    for block in (bpy.data.meshes, bpy.data.materials):
        for item in list(block):
            block.remove(item)


def material(name, color, metallic=0.0, roughness=0.5, emission=None, nits=0.0):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    bsdf = mat.node_tree.nodes["Principled BSDF"]
    bsdf.inputs["Base Color"].default_value = (*color, 1.0)
    bsdf.inputs["Metallic"].default_value = metallic
    bsdf.inputs["Roughness"].default_value = roughness
    if emission is not None:
        bsdf.inputs["Emission Color"].default_value = (*emission, 1.0)
        bsdf.inputs["Emission Strength"].default_value = nits / NITS_PER_STRENGTH
    return mat


def assign(obj, mat):
    obj.data.materials.clear()
    obj.data.materials.append(mat)


def export(name):
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.export_scene.gltf(
        filepath=os.path.join(OUTPUT, name + ".glb"),
        export_format="GLB",
        use_selection=True,
        export_apply=True,
        export_texcoords=True,
        export_normals=True,
        export_materials="EXPORT",
        export_cameras=False,
        export_lights=False,
    )
    clear()


def box(size, location, mat):
    bpy.ops.mesh.primitive_cube_add(size=1.0, location=location)
    obj = bpy.context.active_object
    obj.scale = size
    bpy.ops.object.transform_apply(scale=True)
    assign(obj, mat)
    return obj


def sphere(radius, location, mat):
    bpy.ops.mesh.primitive_uv_sphere_add(radius=radius, location=location, segments=48, ring_count=24)
    obj = bpy.context.active_object
    bpy.ops.object.shade_smooth()
    assign(obj, mat)
    return obj


# The chart: 90% white, 18% gray and 4% black cards, 40 cm square, side by side on a dark stand
def make_chart():
    stand = material("Stand", (0.05, 0.05, 0.05), roughness=0.8)
    box((1.5, 0.1, 0.9), (0.0, 0.0, 0.45), stand)
    for index, (name, value) in enumerate((("White", 0.9), ("Gray", 0.18), ("Black", 0.04))):
        card = material(name + "Card", (value, value, value), roughness=1.0)
        box((0.4, 0.02, 0.4), ((index - 1) * 0.45, -0.06, 0.6), card)
    export("ChartCards")


# Two rows of spheres, 30 cm across: metal on top, white plastic below, roughness 0 to 1 left to right
def make_spheres():
    steps = (0.05, 0.25, 0.5, 0.75, 1.0)
    for index, roughness in enumerate(steps):
        x = (index - 2) * 0.4
        sphere(0.15, (x, 0.0, 0.55), material("Metal%d" % index, (0.95, 0.93, 0.88), metallic=1.0, roughness=roughness))
        sphere(0.15, (x, 0.0, 0.15), material("Plastic%d" % index, (0.8, 0.8, 0.8), roughness=roughness))
    export("MaterialSpheres")


# A one-meter wooden crate resting on the ground
def make_crate():
    box((1.0, 1.0, 1.0), (0.0, 0.0, 0.5), material("Wood", (0.32, 0.2, 0.1), roughness=0.75))
    export("Crate")


# A street lamp: a dark post 3 m tall with a bright bulb of 400000 nits
def make_lamp():
    post = material("Post", (0.04, 0.04, 0.04), metallic=1.0, roughness=0.4)
    box((0.08, 0.08, 3.0), (0.0, 0.0, 1.5), post)
    box((0.5, 0.06, 0.06), (0.22, 0.0, 3.0), post)
    sphere(0.1, (0.45, 0.0, 2.88), material("Bulb", (1.0, 1.0, 1.0), emission=(1.0, 0.85, 0.65), nits=400000.0))
    export("Lamp")


# A polished metal panel, 60 by 40 cm, its face toward -Y; the scene turns it to throw the sun at the camera
def make_mirror():
    box((0.6, 0.02, 0.4), (0.0, 0.0, 0.0), material("Polished", (0.95, 0.95, 0.95), metallic=1.0, roughness=0.15))
    export("MetalPanel")


# A stone pillar 1 m square and 20 m tall, to place far away
def make_pillar():
    box((1.0, 1.0, 20.0), (0.0, 0.0, 10.0), material("Stone", (0.35, 0.33, 0.3), roughness=0.9))
    export("Pillar")


# Four kilometers of ground: flat for 60 m around the middle, rolling hills further out
def make_terrain():
    size = 4000.0
    cells = 160
    bpy.ops.mesh.primitive_grid_add(x_subdivisions=cells, y_subdivisions=cells, size=size)
    obj = bpy.context.active_object
    for vertex in obj.data.vertices:
        x, y = vertex.co.x, vertex.co.y
        distance = math.hypot(x, y)
        rise = min(max((distance - 60.0) / 400.0, 0.0), 1.0)
        height = (math.sin(x * 0.006) * math.cos(y * 0.005) * 25.0 + math.sin(x * 0.017 + y * 0.011) * 8.0) * rise
        vertex.co.z = height
    bpy.ops.object.shade_smooth()
    assign(obj, material("Ground", (0.2, 0.19, 0.16), roughness=0.95))
    export("Terrain")



# A 90% white wedge with a rough 45 degree slope, 1 m square and 1 m tall, the slope facing +Y and up
def make_wedge():
    corners = [(-0.5, -0.5, 0.0), (0.5, -0.5, 0.0), (0.5, 0.5, 0.0), (-0.5, 0.5, 0.0), (-0.5, -0.5, 1.0), (0.5, -0.5, 1.0)]
    faces = [(0, 3, 2, 1), (0, 1, 5, 4), (3, 4, 5, 2), (0, 4, 3), (1, 2, 5)]
    mesh = bpy.data.meshes.new("Wedge")
    mesh.from_pydata(corners, [], faces)
    mesh.update()
    obj = bpy.data.objects.new("Wedge", mesh)
    bpy.context.collection.objects.link(obj)
    assign(obj, material("White", (0.9, 0.9, 0.9), roughness=1.0))
    export("Wedge")


MAKERS = {
    "ChartCards": make_chart,
    "MaterialSpheres": make_spheres,
    "Crate": make_crate,
    "Lamp": make_lamp,
    "MetalPanel": make_mirror,
    "Pillar": make_pillar,
    "Terrain": make_terrain,
    "Wedge": make_wedge,
}

clear()
names = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else list(MAKERS)
for name in names:
    MAKERS[name]()
