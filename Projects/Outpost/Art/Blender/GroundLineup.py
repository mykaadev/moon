"""A review render of the Ground team's rocks and boulders side by side at their real sizes,
standing on a patch of the terrain's regolith, under one low hard sun.

Reads the exported files in Content/Meshes and writes Art/Previews/GroundLineup.png.
Run after Terrain.py and Rocks.py: blender -b --factory-startup --python Art/Blender/GroundLineup.py
"""

import math
import os
import sys

import bpy

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import GroundCommon as G  # noqa: E402

# Asset, and where it stands (x, y) in meters
LAYOUT = [
    ("Boulder01", -5.5, 7.5), ("Boulder02", 3.0, 6.5),
    ("Rock06", -1.0, -0.2), ("Rock05", 0.4, -0.6), ("Rock04", 1.4, -0.9),
    ("Rock03", 2.2, -1.2), ("Rock02", 2.8, -1.45), ("Rock01", 3.25, -1.65),
]


def import_asset(name, x, y):
    before = set(bpy.context.scene.objects)
    bpy.ops.import_scene.gltf(filepath=os.path.join(G.MESHES_DIR, f"{name}.glb"))
    for obj in set(bpy.context.scene.objects) - before:
        if obj.parent is None:
            obj.location = (x, y, 0.0)


def main():
    G.reset_scene()
    scene = bpy.context.scene
    for name, x, y in LAYOUT:
        import_asset(name, x, y)

    # The terrain's own material on a flat patch of ground
    before = set(bpy.context.scene.objects)
    bpy.ops.import_scene.gltf(filepath=os.path.join(G.MESHES_DIR, "Terrain.glb"))
    terrain = next(obj for obj in set(bpy.context.scene.objects) - before if obj.type == "MESH")
    material = terrain.material_slots[0].material
    bpy.data.objects.remove(terrain)
    bpy.ops.mesh.primitive_plane_add(size=40.0)
    ground = bpy.context.object
    ground.data.materials.append(material)
    layer = ground.data.uv_layers.active
    for loop in ground.data.loops:
        co = ground.data.vertices[loop.vertex_index].co
        layer.data[loop.index].uv = (co.x / 8.0, co.y / 8.0)

    scene.render.engine = "BLENDER_EEVEE"
    scene.eevee.taa_render_samples = 64
    scene.render.resolution_x = 1600
    scene.render.resolution_y = 900
    scene.view_settings.view_transform = "Standard"
    scene.view_settings.exposure = 1.0
    world = bpy.data.worlds.new("Black")
    scene.world = world
    if world.node_tree is None:
        world.use_nodes = True
    background = next(node for node in world.node_tree.nodes if node.type == "BACKGROUND")
    background.inputs["Color"].default_value = (1.0, 1.0, 1.0, 1.0)
    background.inputs["Strength"].default_value = 0.06
    scene.render.film_transparent = True
    scene.render.image_settings.color_mode = "RGB"

    sun_data = bpy.data.lights.new("Sun", "SUN")
    sun_data.energy = 4.0
    sun_data.angle = math.radians(0.53)
    sun = bpy.data.objects.new("Sun", sun_data)
    scene.collection.objects.link(sun)
    sun.rotation_euler = G._look_rotation(G._direction(azimuth_deg=60.0, elevation_deg=-16.0))

    camera_data = bpy.data.cameras.new("Camera")
    camera_data.lens = 32.0
    camera = bpy.data.objects.new("Camera", camera_data)
    scene.collection.objects.link(camera)
    scene.camera = camera
    camera.location = (0.2, -8.0, 3.0)
    camera.rotation_euler = G._look_rotation((-0.08, 1.0, -0.26))

    scene.render.filepath = os.path.join(G.PREVIEWS_DIR, "GroundLineup.png")
    bpy.ops.render.render(write_still=True)


main()
