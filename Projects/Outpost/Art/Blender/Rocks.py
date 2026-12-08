"""Outpost rocks and boulders: Rock01 to Rock06 and Boulder01, Boulder02.

Each asset is sculpted as a detailed mesh (a sphere pushed by noise, cut by fracture planes,
stepped into layers or split in two), then copied and collapsed to a game budget. The detailed
mesh's color (rock tones, clasts, pits, grain, chipped edges, dust settled on top), its ambient
occlusion, its roughness and its normals are baked onto the simple mesh's UVs with Cycles, so the
low mesh carries the detail of the high one in a base color, a roughness and a normal image.

Outputs Content/Meshes/<Name>.glb and Art/Previews/<Name>.png for each.

Run all:  blender -b --factory-startup --python Art/Blender/Rocks.py
Run some: blender -b --factory-startup --python Art/Blender/Rocks.py -- Rock03 Boulder01
"""

import math
import os
import sys

import bpy
import numpy as np

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ExportCommon  # noqa: E402
import GroundCommon as G  # noqa: E402

# Lunar soil, the dust that settles on rock tops
DUST = (0.160, 0.152, 0.143)
# Roughness of bare rock and of the dust on it
ROCK_ROUGHNESS = 0.86
DUST_ROUGHNESS = 0.97

# One entry per asset. size: largest dimension in meters; shape: proportions before cutting;
# kind: angular, rounded, layered, split, blocky, slab; dark/light: rock tones (linear);
# clasts: strength of the broken-fragment pattern (breccia); pits: strength of gas bubble pits (basalt)
VARIANTS = {
    "Rock01": dict(kind="angular", size=0.15, shape=(1.0, 0.8, 0.62), triangles=150, image=256, seed=11, subdivisions=7,
                   dark=(0.085, 0.083, 0.080), light=(0.150, 0.145, 0.138), clasts=0.10, pits=0.5, dust=0.55),
    "Rock02": dict(kind="rounded", size=0.25, shape=(1.0, 0.85, 0.6), triangles=230, image=256, seed=22, subdivisions=7,
                   dark=(0.130, 0.126, 0.120), light=(0.225, 0.218, 0.207), clasts=0.35, pits=0.0, dust=0.6),
    "Rock03": dict(kind="layered", size=0.35, shape=(1.0, 0.72, 0.55), triangles=420, image=512, seed=33, subdivisions=7,
                   dark=(0.105, 0.101, 0.096), light=(0.190, 0.183, 0.173), clasts=0.05, pits=0.0, dust=0.65),
    "Rock04": dict(kind="split", size=0.45, shape=(1.0, 0.8, 0.62), triangles=500, image=512, seed=44, subdivisions=7,
                   dark=(0.090, 0.088, 0.085), light=(0.165, 0.160, 0.152), clasts=0.08, pits=0.35, dust=0.6),
    "Rock05": dict(kind="blocky", size=0.6, shape=(1.0, 0.82, 0.78), triangles=540, image=512, seed=55, subdivisions=7,
                   dark=(0.115, 0.111, 0.105), light=(0.215, 0.207, 0.196), clasts=0.3, pits=0.0, dust=0.6),
    "Rock06": dict(kind="slab", size=0.8, shape=(1.0, 0.78, 0.4), triangles=590, image=512, seed=66, subdivisions=7,
                   dark=(0.110, 0.106, 0.100), light=(0.195, 0.188, 0.178), clasts=0.25, pits=0.15, dust=0.7),
    "Boulder01": dict(kind="blocky", size=4.6, shape=(1.0, 0.78, 0.66), triangles=2950, image=1024, seed=77, subdivisions=8,
                      dark=(0.120, 0.116, 0.110), light=(0.230, 0.222, 0.210), clasts=0.15, pits=0.0, dust=0.75, cracks=1.0),
    "Boulder02": dict(kind="angular", cuts=9, soft=0.14, size=3.3, shape=(1.0, 0.86, 0.58), triangles=2900, image=1024, seed=88, subdivisions=8,
                      dark=(0.088, 0.086, 0.082), light=(0.170, 0.165, 0.157), clasts=0.1, pits=0.45, dust=0.8, cracks=1.0, layers=True),
}


# ---------------------------------------------------------------------------------------------
# Sculpting the detailed shape
# ---------------------------------------------------------------------------------------------


def random_directions(rng, count, min_z=-1.0, max_z=1.0):
    """Evenly spread random unit vectors with their height between min_z and max_z."""
    z = rng.uniform(min_z, max_z, count)
    angle = rng.uniform(0.0, 2.0 * math.pi, count)
    ring = np.sqrt(1.0 - z * z)
    return np.stack([ring * np.cos(angle), ring * np.sin(angle), z], axis=1)


def cut_planes(points, normals, depths, softness=0.0, noise=None, waviness=0.0, passes=4):
    """Shears off everything past each plane, leaving fracture faces (rounded over softness).
    With noise, the faces are not flat but gently wavy and stepped, like real broken stone.

    Each plane sits at a fixed distance taken from the shape before cutting. Pushing a point
    back onto one plane can push it out through another that faces away, so the cuts repeat a
    few times until every point is inside all of them."""
    limits = [(points @ normal).max() * depth for normal, depth in zip(normals, depths)]
    for _ in range(passes):
        for index, (normal, base) in enumerate(zip(normals, limits)):
            reach = points @ normal
            limit = base
            if noise is not None and waviness > 0.0:
                # The wave is read where a point lands on the flat plane, so every point that lands
                # on the same spot meets the same face: the surface never folds over itself
                flat = points - np.maximum(reach - base, 0.0)[:, None] * normal[None, :]
                px, py, pz = flat[:, 0] * 1.7 + index * 13.0, flat[:, 1] * 1.7, flat[:, 2] * 1.7
                limit = base + waviness * (noise.fbm3(px, py, pz, octaves=4, gain=0.55)
                                           + 0.5 * G.smoothstep(0.1, 0.25, noise.perlin3(px * 0.7 - 3, py * 0.7, pz * 0.7)))
            excess = reach - limit
            if softness > 0.0:
                # A soft ramp instead of a hard corner, for weathered edges
                pushed = np.where(excess > -softness, (excess + softness) ** 2 / (4.0 * softness), 0.0)
                pushed = np.where(excess > softness, excess, pushed)
            else:
                pushed = np.maximum(excess, 0.0)
            points = points - pushed[:, None] * normal[None, :]
    return points


def sculpt(directions, variant, rng, noise):
    """The detailed rock shape around the origin, roughly 2 units across, from unit sphere points;
    also a per-point shade (cracks, beds) for the bake.

    Hard kinds are mostly fracture faces: a lumpy core sheared by many planes whose faces are
    gently wavy and whose edges are rounded a little, as on real broken and weathered stone.
    Planes only face sideways or up, so nothing overhangs the ground."""
    d = directions
    kind = variant["kind"]
    shape = np.array(variant["shape"])
    x, y, z = d[:, 0], d[:, 1], d[:, 2]

    # Lumpy core with its fine relief, before any cut, so cut faces stay clean
    bulge = 0.10 * noise.fbm3(x * 1.1, y * 1.1, z * 1.1, octaves=3) + 0.03 * noise.fbm3(x * 2.6 + 9, y * 2.6, z * 2.6, octaves=3)
    bulge += 0.012 * noise.fbm3(x * 6.0, y * 6.0, z * 6.0, octaves=4, gain=0.55)
    if kind in ("rounded", "slab"):
        bulge += 0.025 * noise.fbm3(x * 2.5 - 5, y * 2.5, z * 2.5, octaves=3)
    else:
        bulge += 0.014 * (noise.ridged3(x * 3.5 + 5, y * 3.5, z * 3.5, octaves=3) - 0.5)
    points = d * (1.0 + bulge)[:, None] * shape[None, :]

    tone = np.ones(len(d))
    if kind in ("angular", "split"):
        count = variant.get("cuts", 12 if kind == "angular" else 10)
        normals = random_directions(rng, count, 0.0, 1.0)
        points = cut_planes(points, normals, rng.uniform(0.7, 0.9, count), softness=variant.get("soft", 0.035), noise=noise, waviness=0.035)
    elif kind == "blocky":
        axes = np.array([[1, 0, 0], [-1, 0, 0], [0, 1, 0], [0, -1, 0], [0, 0, 1]], float)
        normals = axes + rng.normal(0.0, 0.15, axes.shape)
        normals[:, 2] = np.maximum(normals[:, 2], 0.0)
        normals = np.concatenate([normals, random_directions(rng, 6, 0.0, 0.9)])
        normals /= np.linalg.norm(normals, axis=1, keepdims=True)
        points = cut_planes(points, normals, rng.uniform(0.74, 0.92, len(normals)), softness=0.05, noise=noise, waviness=0.03)
    elif kind == "slab":
        top = np.array([rng.normal(0.0, 0.12), rng.normal(0.0, 0.12), 1.0])
        normals = np.concatenate([(top / np.linalg.norm(top))[None, :], random_directions(rng, 6, 0.0, 0.35)])
        depths = np.concatenate([[0.8], rng.uniform(0.78, 0.92, 6)])
        points = cut_planes(points, normals, depths, softness=0.06, noise=noise, waviness=0.03)
    elif kind == "layered":
        tilt = np.array([rng.normal(0.0, 0.15), rng.normal(0.0, 0.15), 1.0])
        tilt /= np.linalg.norm(tilt)
        normals = np.concatenate([tilt[None, :], random_directions(rng, 6, 0.0, 0.4)])
        points = cut_planes(points, normals, np.concatenate([[0.82], rng.uniform(0.76, 0.9, 6)]), softness=0.03, noise=noise, waviness=0.025)
        # Beds of harder and softer stone: each softer bed is worn back by the same depth,
        # leaving ledges with a shadowed undercut below each harder bed
        level = points @ tilt
        wobble = 0.05 * noise.fbm3(points[:, 0] * 2.0, points[:, 1] * 2.0, points[:, 2] * 0.5, octaves=2)
        phase = (level * 2.6 + wobble) % 1.0
        inset = 0.04 * G.smoothstep(0.5, 0.7, phase) * (1.0 - G.smoothstep(0.85, 1.0, phase)) + 0.006 * np.sin(phase * 2.0 * math.pi * 3.0)
        across = points - level[:, None] * tilt[None, :]
        reach = np.linalg.norm(across, axis=1)
        # Only the sides wear back; points near the middle of a bed's top stay where they are
        inset *= G.smoothstep(0.3, 0.6, reach)
        points = level[:, None] * tilt[None, :] + across * ((reach - inset) / np.maximum(reach, 1e-6))[:, None]
        # Each bed its own shade, with thin darker partings between them
        bed = np.floor(level * 2.6 + wobble)
        tone = 0.9 + 0.2 * ((bed * 0.618) % 1.0) - 0.12 * np.exp(-((phase - 0.5) ** 2) / 0.002) + 0.05 * np.sin(phase * 2.0 * math.pi * 4.0)
    elif kind == "rounded":
        points = cut_planes(points, random_directions(rng, 4, 0.0, 1.0), rng.uniform(0.72, 0.9, 4), softness=0.18)
        # One fresher break across a side, edges only a little worn
        points = cut_planes(points, random_directions(rng, 1, 0.0, 0.6), [0.8], softness=0.05, noise=noise, waviness=0.02)

    px, py, pz = points[:, 0], points[:, 1], points[:, 2]
    if variant.get("cracks"):
        # Thermal cracks: thin dark lines along the zero lines of a noise field
        line = np.abs(noise.perlin3(px * 1.4 + 40, py * 1.4, pz * 1.4) + 0.08 * noise.perlin3(px * 9.0, py * 9.0, pz * 9.0))
        crack = 1.0 - G.smoothstep(0.0, 0.012, line)
        fine = 1.0 - G.smoothstep(0.0, 0.01, np.abs(noise.perlin3(px * 3.0 - 40, py * 3.0, pz * 3.0)))
        fine *= G.smoothstep(-0.1, 0.3, noise.perlin3(px * 2.0 + 9, py * 2.0, pz * 2.0))
        tone *= 1.0 - 0.6 * crack - 0.35 * fine
    if variant.get("layers"):
        # Faint bedding bands across a weathered boulder
        bands = np.sin((pz + 0.08 * noise.perlin3(px * 1.5, py * 1.5, pz)) * 18.0)
        tone *= 1.0 - 0.1 * G.smoothstep(0.7, 1.0, bands) + 0.05 * np.sin((pz + 0.1 * noise.perlin3(px * 1.5, py * 1.5, pz)) * 7.0)

    # A flat-ish base, where the rock has settled into the soil
    bottom = points[:, 2].min()
    height = points[:, 2].max() - bottom
    floor = bottom + height * (0.14 if kind != "slab" else 0.08)
    sink = np.maximum(floor - points[:, 2], 0.0)
    points[:, 2] = np.where(points[:, 2] < floor, floor - sink * 0.06, points[:, 2])
    return points, tone


def roughen_along_normals(obj, noise, amount, frequency):
    """Fine bumps pushed along the surface's own normals, so flat faces get texture without folding."""
    points = G.get_vertices(obj)
    normals = np.empty(len(points) * 3, np.float32)
    obj.data.vertex_normals.foreach_get("vector", normals)
    normals = normals.reshape(-1, 3).astype(np.float64)
    q = points * frequency
    bumps = amount * noise.fbm3(q[:, 0] + 70, q[:, 1], q[:, 2], octaves=4, gain=0.55)
    G.set_vertices(obj, points + normals * bumps[:, None])


def split_halves(points, rng):
    """Two halves of a rock broken along a steep plane, pulled a little apart and tilted."""
    normal = np.array([1.0, rng.normal(0.0, 0.25), rng.normal(0.0, 0.15)])
    normal /= np.linalg.norm(normal)
    reach = points @ normal
    offset = (reach.min() + reach.max()) * 0.5 + 0.08 * (reach.max() - reach.min())
    gap = 0.035
    halves = []
    for sign in (1.0, -1.0):
        reach = sign * (points @ normal - offset)
        excess = np.maximum(reach + gap * 0.5, 0.0)
        half = points - (sign * excess)[:, None] * normal[None, :]
        # Pull apart and tip outward a little, as if the pieces settled after breaking
        half = half - sign * normal * 0.03
        angle = sign * 0.06
        c, s = math.cos(angle), math.sin(angle)
        axis_y = np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]])
        halves.append(half @ axis_y.T)
    return halves


# ---------------------------------------------------------------------------------------------
# The color the detailed shape is baked from
# ---------------------------------------------------------------------------------------------


class Nodes:
    """A small helper to build a shader graph."""

    def __init__(self, material):
        self.tree = material.node_tree
        self.tree.nodes.clear()

    def add(self, kind, **settings):
        node = self.tree.nodes.new(kind)
        for key, value in settings.items():
            if key in node.inputs:
                node.inputs[key].default_value = value
            else:
                setattr(node, key, value)
        return node

    def link(self, out_socket, in_socket):
        self.tree.links.new(out_socket, in_socket)

    def map_range(self, value_socket, from_min, from_max, to_min, to_max):
        node = self.add("ShaderNodeMapRange", clamp=True)
        node.inputs["From Min"].default_value = from_min
        node.inputs["From Max"].default_value = from_max
        node.inputs["To Min"].default_value = to_min
        node.inputs["To Max"].default_value = to_max
        self.link(value_socket, node.inputs["Value"])
        return node.outputs["Result"]

    def multiply(self, a_socket, b_socket):
        node = self.add("ShaderNodeVectorMath", operation="MULTIPLY")
        self.link(a_socket, node.inputs[0])
        self.link(b_socket, node.inputs[1])
        return node.outputs["Vector"]

    def mix(self, factor_socket, a_socket, b_color):
        node = self.add("ShaderNodeMix", data_type="RGBA", blend_type="MIX", clamp_factor=True)
        self.link(factor_socket, node.inputs[0])
        self.link(a_socket, node.inputs[6])
        node.inputs[7].default_value = (*b_color, 1.0)
        return node.outputs[2]


def bake_source_material(name, variant, size, height, channel="color"):
    """An emission material on the detailed mesh: with channel 'color' it emits the rock's albedo, in
    linear light; with 'data' its roughness in green, rougher where dust lies."""
    material = bpy.data.materials.new(name)
    if material.node_tree is None:
        material.use_nodes = True
    n = Nodes(material)
    rng = np.random.default_rng(variant["seed"] + 5)
    coords = n.add("ShaderNodeTexCoord").outputs["Object"]
    geometry = n.add("ShaderNodeNewGeometry")
    w = rng.uniform(0.0, 100.0)

    # Broad mottling between the dark and light tone
    broad = n.add("ShaderNodeTexNoise", noise_dimensions="4D", Scale=1.8 / size, Detail=7.0, Roughness=0.6, Distortion=0.25, W=w)
    n.link(coords, broad.inputs["Vector"])
    ramp = n.add("ShaderNodeValToRGB")
    ramp.color_ramp.elements[0].position = 0.36
    ramp.color_ramp.elements[0].color = (*variant["dark"], 1.0)
    ramp.color_ramp.elements[1].position = 0.62
    ramp.color_ramp.elements[1].color = (*variant["light"], 1.0)
    n.link(broad.outputs["Fac"], ramp.inputs["Fac"])
    color = ramp.outputs["Color"]

    # Breccia: broken fragments of other rock, each its own brightness
    if variant["clasts"] > 0.0:
        clasts = n.add("ShaderNodeTexVoronoi", voronoi_dimensions="4D", Scale=16.0 / size, Randomness=1.0, W=w)
        n.link(coords, clasts.inputs["Vector"])
        gray = n.add("ShaderNodeRGBToBW")
        n.link(clasts.outputs["Color"], gray.inputs["Color"])
        amount = variant["clasts"]
        color = n.multiply(color, n.map_range(gray.outputs["Val"], 0.0, 1.0, 1.0 - amount, 1.0 + amount))

    # Basalt: small gas bubble pits, dark specks at an absolute size of a few millimeters
    if variant["pits"] > 0.0:
        pits = n.add("ShaderNodeTexVoronoi", voronoi_dimensions="4D", Scale=90.0, Randomness=1.0, W=w + 3.0)
        n.link(coords, pits.inputs["Vector"])
        color = n.multiply(color, n.map_range(pits.outputs["Distance"], 0.05, 0.22, 1.0 - 0.6 * variant["pits"], 1.0))

    # Weathered patches: broad, soft, darker areas
    stains = n.add("ShaderNodeTexNoise", noise_dimensions="4D", Scale=0.9 / size, Detail=3.0, Roughness=0.5, W=w + 21.0)
    n.link(coords, stains.inputs["Vector"])
    color = n.multiply(color, n.map_range(stains.outputs["Fac"], 0.4, 0.65, 1.0, 0.78))

    # Crystals: light and dark specks a millimeter or two across
    specks = n.add("ShaderNodeTexVoronoi", voronoi_dimensions="4D", Scale=320.0, Randomness=1.0, W=w + 5.0)
    n.link(coords, specks.inputs["Vector"])
    speck_tone = n.add("ShaderNodeRGBToBW")
    n.link(specks.outputs["Color"], speck_tone.inputs["Color"])
    color = n.multiply(color, n.map_range(speck_tone.outputs["Val"], 0.15, 0.85, 0.78, 1.3))

    # Shade painted by the sculpt: cracks and beds
    tone_node = n.add("ShaderNodeAttribute", attribute_type="GEOMETRY", attribute_name="Tone")
    color = n.multiply(color, tone_node.outputs["Color"])

    # Mineral grain
    grain = n.add("ShaderNodeTexNoise", noise_dimensions="4D", Scale=160.0, Detail=2.0, Roughness=0.5, W=w + 7.0)
    n.link(coords, grain.inputs["Vector"])
    color = n.multiply(color, n.map_range(grain.outputs["Fac"], 0.3, 0.7, 0.9, 1.1))

    # Convex edges chipped bright, hollows a little darker
    color = n.multiply(color, n.map_range(geometry.outputs["Pointiness"], 0.47, 0.53, 0.78, 1.25))

    # Dust settled on the upward faces, patchy, and caked around the base where it meets the soil
    normal_z = n.add("ShaderNodeSeparateXYZ")
    n.link(geometry.outputs["Normal"], normal_z.inputs["Vector"])
    patches = n.add("ShaderNodeTexNoise", noise_dimensions="4D", Scale=3.5 / size, Detail=4.0, Roughness=0.6, W=w + 11.0)
    n.link(coords, patches.inputs["Vector"])
    upward = n.map_range(normal_z.outputs["Z"], 0.25, 0.9, 0.0, variant["dust"])
    patchy = n.map_range(patches.outputs["Fac"], 0.38, 0.62, 0.35, 1.0)
    position = n.add("ShaderNodeSeparateXYZ")
    n.link(coords, position.inputs["Vector"])
    base = n.map_range(position.outputs["Z"], height * 0.04, height * 0.2, 0.7, 0.0)
    factor = n.add("ShaderNodeMath", operation="MULTIPLY")
    n.link(upward, factor.inputs[0])
    n.link(patchy, factor.inputs[1])
    total = n.add("ShaderNodeMath", operation="MAXIMUM", use_clamp=True)
    n.link(factor.outputs["Value"], total.inputs[0])
    n.link(base, total.inputs[1])
    color = n.mix(total.outputs["Value"], color, DUST)
    if channel == "data":
        # Bare rock is a little glossier on its grain; dust is the roughest
        rock = n.map_range(grain.outputs["Fac"], 0.3, 0.7, ROCK_ROUGHNESS - 0.05, ROCK_ROUGHNESS + 0.05)
        rough = n.add("ShaderNodeMix", data_type="FLOAT", clamp_factor=True)
        n.link(total.outputs["Value"], rough.inputs["Factor"])
        n.link(rock, rough.inputs["A"])
        rough.inputs["B"].default_value = DUST_ROUGHNESS
        combine = n.add("ShaderNodeCombineColor")
        n.link(rough.outputs["Result"], combine.inputs["Green"])
        color = combine.outputs["Color"]

    emission = n.add("ShaderNodeEmission", Strength=1.0)
    n.link(color, emission.inputs["Color"])
    output = n.add("ShaderNodeOutputMaterial")
    n.link(emission.outputs["Emission"], output.inputs["Surface"])
    return material


# ---------------------------------------------------------------------------------------------
# Building one asset
# ---------------------------------------------------------------------------------------------


def build(name, variant):
    G.reset_scene()
    scene = bpy.context.scene
    rng = np.random.default_rng(variant["seed"])
    noise = G.Noise(variant["seed"])
    size = variant["size"]

    # The detailed shape, scaled so its largest side is the asset's size
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=variant["subdivisions"], radius=1.0)
    sphere = bpy.context.object
    directions = G.get_vertices(sphere)
    directions /= np.linalg.norm(directions, axis=1, keepdims=True)
    points, tone = sculpt(directions, variant, rng, noise)
    pieces = split_halves(points, rng) if variant["kind"] == "split" else [points]
    extent = np.concatenate(pieces)
    scale = size / (extent.max(axis=0) - extent.min(axis=0)).max()

    highs = []
    for index, piece in enumerate(pieces):
        high = sphere if index == 0 else sphere.copy()
        if index > 0:
            high.data = sphere.data.copy()
            scene.collection.objects.link(high)
        high.name = f"{name}_High{index}"
        G.set_vertices(high, piece * scale)
        roughen_along_normals(high, noise, size * 0.004, 14.0 / size)
        # Per-point shade from the sculpt (cracks, beds), read by the bake material
        attribute = high.data.color_attributes.new("Tone", "FLOAT_COLOR", "POINT")
        attribute.data.foreach_set("color", np.repeat(np.stack([tone, tone, tone, np.ones_like(tone)], axis=1), 1, axis=0).astype(np.float32).ravel())
        highs.append(high)
    dimensions = G.place_on_ground(highs)
    height = float(dimensions[2])
    for high in highs:
        G.shade_smooth(high)

    # The game mesh: each piece collapsed to its share of the budget, then joined
    lows = []
    for high in highs:
        low = high.copy()
        low.data = high.data.copy()
        scene.collection.objects.link(low)
        low.data.color_attributes.remove(low.data.color_attributes["Tone"])
        # Even out the triangles first, so the collapse works on clean, regular topology
        remesh = low.modifiers.new("Remesh", "REMESH")
        remesh.mode = "VOXEL"
        remesh.voxel_size = size / 110.0
        G.apply_modifiers(low)
        G.decimate_to(low, variant["triangles"] // len(highs))
        lows.append(low)
    if len(lows) > 1:
        G.select_only(lows, active=lows[0])
        bpy.ops.object.join()
    low = lows[0]
    low.name = name
    low.data.name = name
    G.triangulate(low)
    G.shade_smooth(low)
    G.smart_unwrap(low, margin=0.012 if variant["image"] >= 1024 else 0.02, angle=60.0)
    # The game mesh's own shading first: the normal image is baked against it
    angle = 40.0 if variant["kind"] in ("angular", "split", "blocky", "layered") else 60.0
    G.shade_by_angle(low, angle)

    # Bake the detailed mesh's color, occlusion, roughness and normals onto the game mesh
    source = bake_source_material(f"MBakeSource_{name}", variant, size, height)
    for high in highs:
        G.assign_material(high, source)
    world = bpy.data.worlds.new("BakeWorld")
    world.light_settings.distance = size * 0.35
    scene.world = world
    extrusion = size * 0.03
    pixels = variant["image"]
    albedo = G.bake_high_to_low(highs, low, "EMIT", pixels, 16, extrusion, extrusion * 2.5)
    occlusion = G.bake_high_to_low(highs, low, "AO", pixels, 96, extrusion, extrusion * 2.5)
    occlusion = G.periodic_blur(occlusion[..., 0], 0.6)[..., None]
    color = albedo * (0.5 + 0.5 * np.clip(occlusion, 0.0, 1.0))
    normals = G.bake_high_to_low(highs, low, "NORMAL", pixels, 8, extrusion, extrusion * 2.5)
    data = bake_source_material(f"MBakeData_{name}", variant, size, height, channel="data")
    for high in highs:
        G.assign_material(high, data)
    roughness = G.bake_high_to_low(highs, low, "EMIT", pixels, 8, extrusion, extrusion * 2.5)

    image = G.image_from_linear(f"T_{name}", color)
    material = G.principled_material(f"M_{name}", image=image, data_image=G.image_from_data(f"T_{name}_MetalRough", roughness),
                                     normal_image=G.image_from_data(f"T_{name}_Normal", normals))
    G.assign_material(low, material)
    dimensions = G.place_on_ground([low])

    for high in highs:
        bpy.data.objects.remove(high)
    triangles = G.triangle_count(low)
    print(f"GROUND ROCK {name} triangles {triangles} size {dimensions.round(3)} mean albedo {color.mean(axis=(0, 1)).round(3)}")

    # Simpler levels of detail: the game mesh collapsed again to a half and a quarter of its
    # triangles; the collapse keeps the UVs, so they share its image
    levels = ExportCommon.SimplerLevels([low], (0.5, 0.25), lambda simpler: G.shade_by_angle(simpler, angle))
    glb = os.path.join(G.MESHES_DIR, f"{name}.glb")
    G.export_glb(glb, [low] + levels)
    G.check_asset(glb, os.path.join(G.PREVIEWS_DIR, f"{name}.png"), view="object")


def main():
    wanted = G.script_args() or list(VARIANTS)
    for name in wanted:
        build(name, VARIANTS[name])
    G.cleanup()


main()
