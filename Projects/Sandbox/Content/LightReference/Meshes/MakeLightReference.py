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
    for block in (bpy.data.meshes, bpy.data.materials, bpy.data.images):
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
        export_tangents=True,
        export_extras=True,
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


# An image of size width x height filled by pixel(x, y), with y counted up from the bottom row as
# Blender stores it. Data images are linear; color images hold sRGB values. A pixel of four values
# gives its own alpha
def image(name, width, height, pixel, color=False, alpha=False):
    picture = bpy.data.images.new(name, width, height, alpha=alpha)
    picture.colorspace_settings.name = "sRGB" if color else "Non-Color"
    values = []
    for y in range(height):
        for x in range(width):
            value = pixel(x, y)
            values.extend(value if len(value) == 4 else (*value, 1.0))
    picture.pixels = values
    picture.pack()
    return picture


# A node reading picture into the material's node tree
def image_node(mat, picture):
    node = mat.node_tree.nodes.new("ShaderNodeTexImage")
    node.image = picture
    return node


# A flat card facing up, size meters square, with texture coordinates scaled into the given box of the image
def card(size, location, mat, u=(0.0, 1.0), v=(0.0, 1.0)):
    bpy.ops.mesh.primitive_plane_add(size=size, location=location)
    obj = bpy.context.active_object
    for loop in obj.data.uv_layers.active.data:
        loop.uv = (u[0] + loop.uv[0] * (u[1] - u[0]), v[0] + loop.uv[1] * (v[1] - v[0]))
    assign(obj, mat)
    return obj


# A material whose occlusion, roughness and metalness come from one image, in red, green and blue
def orm_material(name, occlusion, roughness, metallic):
    mat = material(name, (0.9, 0.9, 0.9), metallic=1.0, roughness=1.0)
    tree = mat.node_tree
    bsdf = tree.nodes["Principled BSDF"]
    picture = image_node(mat, image(name, 4, 4, lambda x, y: (occlusion, roughness, metallic)))
    split = tree.nodes.new("ShaderNodeSeparateColor")
    tree.links.new(picture.outputs["Color"], split.inputs["Color"])
    tree.links.new(split.outputs["Green"], bsdf.inputs["Roughness"])
    tree.links.new(split.outputs["Blue"], bsdf.inputs["Metallic"])
    group = bpy.data.node_groups.get("glTF Material Output")
    if group is None:
        group = bpy.data.node_groups.new("glTF Material Output", "ShaderNodeTree")
        group.interface.new_socket("Occlusion", in_out="INPUT", socket_type="NodeSocketFloat")
    output = tree.nodes.new("ShaderNodeGroup")
    output.node_tree = group
    tree.links.new(split.outputs["Red"], output.inputs["Occlusion"])
    return mat


# Three 50 cm cards of 90% white metal in a row, set apart by one image each: rough metal; smooth
# metal; rough plastic (metalness 0) with half of the light from all around occluded
def make_orm_cards():
    card(0.5, (-0.6, 0.0, 0.0), orm_material("RoughMetal", 1.0, 1.0, 1.0))
    card(0.5, (0.0, 0.0, 0.0), orm_material("SmoothMetal", 1.0, 0.0, 1.0))
    card(0.5, (0.6, 0.0, 0.0), orm_material("Occluded", 128.0 / 255.0, 1.0, 0.0))
    export("OrmCards")


# A 50 cm rough card whose image is split into 4 x 2 cells of grays: cell 0, at the top left, is
# white, and cell 7, at the bottom right, is sRGB 128. Its texture coordinates cover cell 0
def make_cell_card():
    def gray(x, y):
        cell = (x // 32) + 4 * (1 - y // 32)
        value = 1.0 if cell == 0 else (128.0 / 255.0 if cell == 7 else 0.3 + 0.05 * cell)
        return (value, value, value)

    mat = material("Cells", (1.0, 1.0, 1.0), roughness=1.0)
    mat["Cells"] = [4, 2]
    picture = image_node(mat, image("Cells", 128, 64, gray, color=True))
    mat.node_tree.links.new(picture.outputs["Color"], mat.node_tree.nodes["Principled BSDF"].inputs["Base Color"])
    card(0.5, (0.0, 0.0, 0.0), mat, u=(0.0, 0.25), v=(0.5, 1.0))
    export("CellCard")


# A material of 90% white whose normal image holds the tilt (x, y) as a function of (u, v)
def normal_material(name, size, tilt):
    def pixel(x, y):
        tx, ty = tilt((x + 0.5) / size, (y + 0.5) / size)
        return (tx * 0.5 + 0.5, ty * 0.5 + 0.5, math.sqrt(max(0.0, 1.0 - tx * tx - ty * ty)) * 0.5 + 0.5)

    mat = material(name, (0.9, 0.9, 0.9), roughness=1.0)
    tree = mat.node_tree
    picture = image_node(mat, image(name, size, size, pixel))
    normal = tree.nodes.new("ShaderNodeNormalMap")
    tree.links.new(picture.outputs["Color"], normal.inputs["Color"])
    tree.links.new(normal.outputs["Normal"], tree.nodes["Principled BSDF"].inputs["Normal"])
    return mat


# Two 50 cm cards of 90% white with normal images: one tilted 45 degrees everywhere, the way the
# wedge's slope faces; and one behind it with ridges across X
def make_normal_cards():
    card(0.5, (-0.7, 0.0, 0.0), normal_material("Tilted", 4, lambda u, v: (0.0, math.sqrt(0.5))))
    card(0.5, (0.0, -0.9, 0.0), normal_material("Ridged", 64, lambda u, v: (0.6 * math.sin(8.0 * math.pi * u), 0.0)))
    export("NormalCards")


# A card standing up, size meters square, facing +Y (toward the camera) or -Y (away)
def standing_card(size, location, mat, toward=True):
    obj = card(size, location, mat)
    obj.rotation_euler = (-math.pi / 2.0 if toward else math.pi / 2.0, 0.0, 0.0)
    return obj


# A rough 90% white material that shows only its front faces unless two_sided
def plain_material(name, two_sided):
    mat = material(name, (0.9, 0.9, 0.9), roughness=1.0)
    mat.use_backface_culling = not two_sided
    return mat


# A two-sided rough 90% white material cut out by its image's alpha: slats 16 pixels wide with
# gaps as wide, rounded at 0.5, which the exporter writes as a mask with a 0.5 cutoff
def fence_material():
    mat = plain_material("Fence", True)
    tree = mat.node_tree
    picture = image_node(mat, image("Fence", 64, 64, lambda x, y: (1.0, 1.0, 1.0, 1.0 if (x // 16) % 2 == 0 else 0.0), color=True, alpha=True))
    cut = tree.nodes.new("ShaderNodeMath")
    cut.operation = "ROUND"
    tree.links.new(picture.outputs["Alpha"], cut.inputs[0])
    tree.links.new(cut.outputs["Value"], tree.nodes["Principled BSDF"].inputs["Alpha"])
    return mat


# Four 40 cm cards standing in a row, left to right as seen from +Y: a one-sided card facing the
# camera; a fence of slats; a one-sided card facing away, culled; a two-sided card facing away,
# whose back shows
def make_fence():
    standing_card(0.4, (-0.75, 0.0, 0.0), plain_material("OneSided", False))
    standing_card(0.4, (-0.25, 0.0, 0.0), fence_material())
    standing_card(0.4, (0.25, 0.0, 0.0), plain_material("OneSidedAway", False), toward=False)
    standing_card(0.4, (0.75, 0.0, 0.0), plain_material("TwoSidedAway", True), toward=False)
    export("Fence")


MAKERS = {
    "ChartCards": make_chart,
    "MaterialSpheres": make_spheres,
    "Crate": make_crate,
    "Lamp": make_lamp,
    "MetalPanel": make_mirror,
    "Pillar": make_pillar,
    "Terrain": make_terrain,
    "Wedge": make_wedge,
    "OrmCards": make_orm_cards,
    "CellCard": make_cell_card,
    "NormalCards": make_normal_cards,
    "Fence": make_fence,
}

clear()
names = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else list(MAKERS)
for name in names:
    MAKERS[name]()
