"""Outpost terrain: 500 x 500 m of lunar crater floor around a flat base area.

Builds the height field in numpy (gentle undulation, two large craters and a few medium ones,
about a thousand small craters of every age, a rim rising toward the edges, a flat middle
of about 120 m across at height 0), writes it as a 16-bit height image, from which the game
builds the ground's meshes and collision, and paints the repeating regolith image. For the
previews only, it turns the heights into a mesh of up to 150,000 triangles with that image.

Outputs:
    Content/Terrain/TerrainHeight.png  (513 x 513, 16-bit gray)
    Content/Terrain/Regolith.png  (1024 x 1024, sRGB)
    Content/Terrain/RegolithOrm.png  (4 x 4, linear: occlusion, roughness, metalness)
    Art/Previews/Terrain.png, TerrainGround.png, TerrainCloseup.png

Run: blender -b --factory-startup --python Art/Blender/Terrain.py
"""

import math
import os
import shutil
import sys

import numpy as np

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ExportCommon  # noqa: E402
import GroundCommon as G  # noqa: E402

# Size of the square in meters, and the number of height samples along each side
TERRAIN_SIZE = 500.0
SAMPLES = 513

# The flat base area: fully flat inside this radius, back to natural ground at the outer one
FLAT_RADIUS = 60.0
BLEND_RADIUS = 100.0

# Most triangles the mesh may have
TRIANGLE_BUDGET = 149_500

# Meters of ground one copy of the regolith image covers, and the image's size in pixels
TILE_METERS = 8.0

# How rough the regolith is, from 0 (a mirror) to 1 (chalk)
REGOLITH_ROUGHNESS = 0.95
TILE_PIXELS = 1024

# Height range stored in the heightmap, in meters; chosen to hold every height with margin
HEIGHT_MIN = -20.0
HEIGHT_MAX = 12.0

SEED = 4207


# ---------------------------------------------------------------------------------------------
# Height field
# ---------------------------------------------------------------------------------------------


def crater_profile(r, depth, rim, softness, floor_fraction):
    """Height of a crater at normalized distance r (1 = rim crest): bowl inside, rim decaying outside."""
    inside = -depth + (depth + rim) * r * r
    inside = G.smooth_max(inside, -depth * floor_fraction, softness)
    outside = rim * np.power(np.maximum(r, 0.05), -3.0)
    profile = G.smooth_min(inside, outside, softness)
    return profile * (1.0 - G.smoothstep(2.2, 3.0, r))


def add_crater(height, xs, ys, noise, cx, cy, radius, depth, rim, softness, floor_fraction=1.0, ejecta=0.0, seed_offset=0.0):
    """Adds one crater to the height field, touching only the samples it reaches."""
    spacing = xs[1] - xs[0]
    reach = radius * 3.0
    c0 = max(0, int((cx - reach - xs[0]) / spacing))
    c1 = min(len(xs), int((cx + reach - xs[0]) / spacing) + 2)
    r0 = max(0, int((ys[0] - (cy + reach)) / spacing))
    r1 = min(len(ys), int((ys[0] - (cy - reach)) / spacing) + 2)
    if c0 >= c1 or r0 >= r1:
        return
    dx = xs[None, c0:c1] - cx
    dy = ys[r0:r1, None] - cy
    distance = np.sqrt(dx * dx + dy * dy)

    # An uneven outline: the rim wanders in and out a little
    wobble = noise.perlin2(dx / radius * 1.3 + seed_offset, dy / radius * 1.3 - seed_offset)
    r = distance / (radius * (1.0 + 0.07 * wobble))
    rim_here = rim * (1.0 + 0.35 * noise.perlin2(dx / radius * 2.1 - seed_offset, dy / radius * 2.1 + 17.0))
    profile = crater_profile(r, depth, rim_here, softness, floor_fraction)

    if ejecta > 0.0:
        # Hummocky ejecta around the rim, and slumped, lumpy walls and floor inside
        # Ejecta is thrown outward, so its lumps stretch along the radius: sample noise on a
        # cylinder of (direction around the crater, distance from it)
        angle = np.arctan2(dy, dx)
        rays = noise.fbm3(np.cos(angle) * 7.0 + seed_offset, np.sin(angle) * 7.0, r * 1.6, octaves=4)
        lumps = noise.fbm2(dx / radius * 5.0 + 31.0 + seed_offset, dy / radius * 5.0 - 7.0, octaves=4)
        outer = G.smoothstep(0.9, 1.1, r) * (1.0 - G.smoothstep(1.2, 2.8, r))
        inner = 1.0 - G.smoothstep(0.55, 0.95, r)
        profile = profile + ejecta * rim * (0.75 * rays + 0.35 * lumps) * outer + 0.08 * depth * ejecta * lumps * inner
    height[r0:r1, c0:c1] += profile


def build_height_field():
    """Heights in meters on a SAMPLES x SAMPLES grid; row 0 is the +Y edge, column 0 the -X edge."""
    noise = G.Noise(SEED)
    half = TERRAIN_SIZE * 0.5
    xs = np.linspace(-half, half, SAMPLES)
    ys = np.linspace(half, -half, SAMPLES)
    x, y = np.meshgrid(xs, ys)
    radius = np.sqrt(x * x + y * y)

    # Gentle undulation on several scales
    height = 2.6 * noise.fbm2(x / 190.0, y / 190.0, octaves=4, gain=0.45)
    height += 0.7 * noise.fbm2(x / 45.0 + 50.0, y / 45.0, octaves=3)

    # The floor rises toward the edges, like the inside of a much larger crater
    edge = (np.abs(x) ** 4 + np.abs(y) ** 4) ** 0.25
    height += 9.0 * G.smoothstep(140.0, 330.0, edge) * (0.75 + 0.5 * noise.fbm2(x / 90.0 - 20.0, y / 90.0 + 9.0, octaves=3))

    # Two large craters, and a few medium ones, one cut by the edge of the map
    add_crater(height, xs, ys, noise, 150.0, 108.0, 56.0, 17.0, 4.2, 2.2, floor_fraction=0.86, ejecta=0.45, seed_offset=1.0)
    add_crater(height, xs, ys, noise, -138.0, -122.0, 39.0, 10.5, 3.0, 1.8, floor_fraction=0.9, ejecta=0.4, seed_offset=2.0)
    add_crater(height, xs, ys, noise, 218.0, -208.0, 33.0, 6.5, 1.8, 4.5, floor_fraction=0.8, ejecta=0.3, seed_offset=3.0)
    add_crater(height, xs, ys, noise, -188.0, 150.0, 19.0, 4.2, 1.1, 1.6, ejecta=0.3, seed_offset=4.0)
    add_crater(height, xs, ys, noise, 42.0, -178.0, 13.5, 3.9, 0.9, 0.6, ejecta=0.3, seed_offset=5.0)
    add_crater(height, xs, ys, noise, -40.0, 205.0, 16.0, 2.2, 0.6, 3.5, seed_offset=6.0)

    # Many small craters: few large, many small, most of them old and softened
    rng = np.random.default_rng(SEED + 1)
    count = 2800
    diameters = np.clip(1.8 * (1.0 - rng.uniform(0.0, 1.0, count)) ** (-1.0 / 1.75), 1.8, 26.0)
    centers = rng.uniform(-half - 10.0, half + 10.0, (count, 2))
    ages = rng.uniform(0.0, 1.0, count) ** 0.55
    order = np.argsort(-diameters)
    for index in order:
        cx, cy = centers[index]
        if math.hypot(cx, cy) < FLAT_RADIUS - 5.0:
            continue
        r = diameters[index] * 0.5
        age = ages[index]
        depth = diameters[index] * (0.17 - 0.13 * age)
        rim = diameters[index] * (0.035 - 0.029 * age)
        softness = r * (0.06 + 0.55 * age)
        add_crater(height, xs, ys, noise, cx, cy, r, depth, rim, softness, floor_fraction=1.0 - 0.15 * age, seed_offset=float(index % 97))

    # Lumpy ground on the scale of a few meters, the remains of craters too old to see,
    # and fine undulation that keeps the ground from looking ironed
    height += 0.45 * (noise.ridged3(x / 26.0, y / 26.0, np.full_like(x, 0.5), octaves=3) - 0.45)
    height += 0.16 * noise.fbm2(x / 7.0 + 3.0, y / 7.0 - 8.0, octaves=3)

    # Flatten the middle for the base
    height *= G.smoothstep(FLAT_RADIUS, BLEND_RADIUS, radius)
    height[radius <= FLAT_RADIUS] = 0.0
    return xs, ys, height


def write_heightmap(height):
    """Writes the heights as a 16-bit gray PNG spanning HEIGHT_MIN..HEIGHT_MAX."""
    if height.min() < HEIGHT_MIN or height.max() > HEIGHT_MAX:
        raise RuntimeError(f"Heights {height.min():.2f}..{height.max():.2f} m fall outside the stored range")
    os.makedirs(G.TERRAIN_DIR, exist_ok=True)
    encoded = np.round((height - HEIGHT_MIN) / (HEIGHT_MAX - HEIGHT_MIN) * 65535.0).astype(np.uint16)
    path = os.path.join(G.TERRAIN_DIR, "TerrainHeight.png")
    G.write_png(path, encoded)
    print(f"GROUND HEIGHTMAP {path} heights {height.min():.3f}..{height.max():.3f} m stored as {HEIGHT_MIN}..{HEIGHT_MAX} m")


# ---------------------------------------------------------------------------------------------
# Regolith image
# ---------------------------------------------------------------------------------------------


def splat_stones(albedo, rng, count, radius_min, radius_max):
    """Draws scattered stones into a repeating image: each an irregular rounded outline of its own tone,
    with a soft darker ring of disturbed soil around it. Sizes follow a power law: many small, few large."""
    n = albedo.shape[0]
    radii = np.clip(radius_min * (1.0 - rng.uniform(0.0, 1.0, count)) ** (-1.0 / 1.6), radius_min, radius_max)
    for radius in radii:
        cx, cy = rng.uniform(0.0, n, 2)
        reach = int(math.ceil(radius * 2.0)) + 2
        cols = np.arange(int(cx) - reach, int(cx) + reach + 1)
        rows = np.arange(int(cy) - reach, int(cy) + reach + 1)
        dx = cols[None, :] + 0.5 - cx
        dy = rows[:, None] + 0.5 - cy
        angle = np.arctan2(dy, dx)
        # An outline from a few random harmonics: lumpy, slightly angular, never a perfect disc
        outline = np.ones_like(angle)
        for harmonic in (2, 3, 4):
            outline += rng.uniform(0.02, 0.09) * np.cos(harmonic * angle + rng.uniform(0.0, 2.0 * math.pi))
        squash = rng.uniform(0.45, 0.95)
        turn = rng.uniform(0.0, math.pi)
        ex = dx * math.cos(turn) + dy * math.sin(turn)
        ey = (-dx * math.sin(turn) + dy * math.cos(turn)) / squash
        edge = np.sqrt(ex * ex + ey * ey) / (radius * outline)
        cover = np.clip((1.0 - edge) * radius + 0.5, 0.0, 1.0)
        ring = np.exp(-((edge - 1.15) ** 2) / 0.05) * (edge > 0.95)
        tone = 0.15 * rng.uniform(0.9, 1.45)
        # Stones are lit a touch more in the middle than at the rim, where they meet the soil
        stone = tone * (1.0 - 0.18 * np.clip(edge, 0.0, 1.0) ** 2)
        window = np.ix_(rows % n, cols % n)
        patch = albedo[window] * (1.0 - 0.09 * ring)
        albedo[window] = patch + (stone - patch) * cover


def build_regolith_image():
    """A repeating image of fine gray lunar soil: mottling, grains, small stones and tiny craters."""
    noise = G.Noise(SEED + 2)
    n = TILE_PIXELS
    s, t = np.meshgrid((np.arange(n) + 0.5) / n, (np.arange(n) + 0.5) / n)

    albedo = np.full((n, n), 0.150)
    albedo *= 1.0 + 0.16 * noise.fbm2(s * 4.0, t * 4.0, octaves=6, gain=0.6, period=4)
    albedo *= 1.0 + 0.10 * noise.fbm2(s * 48.0, t * 48.0, octaves=3, period=48)

    # Grains: two or three pixels across, kept faint so they do not shimmer far away
    grain = np.random.default_rng(SEED + 3).normal(0.0, 1.0, (n, n))
    grain = G.periodic_blur(grain, 0.7)
    albedo *= 1.0 + 0.10 * grain / grain.std()

    # Tiny craters: a slightly darker floor and a faint bright halo of fresh soil
    f1, _, nearest = noise.cells2(s * 7.0, t * 7.0, period=7)
    present = noise.value[nearest] < 0.45
    size = (0.02 + 0.03 * noise.value[(nearest * 5 + 1) & 255])
    edge = f1 / size
    albedo *= np.where(present, 1.0 - 0.06 * (1.0 - G.smoothstep(0.5, 1.0, edge)) + 0.07 * np.exp(-((edge - 1.25) ** 2) / 0.15), 1.0)

    # Stones: brighter rock, each with its own tone, and a soft dark ring of disturbed soil
    splat_stones(albedo, np.random.default_rng(SEED + 4), 6000, 0.9, 6.5)

    # Remove large blotches so the repeats do not show from far away
    mean = albedo.mean()
    albedo = albedo - 0.75 * (G.periodic_blur(albedo, 110.0) - mean)

    # Warm gray, a touch warmer or cooler from place to place
    warmth = 0.5 + 0.5 * noise.fbm2(s * 3.0 + 9.0, t * 3.0, octaves=3, period=3)
    tint = np.stack([1.035 + 0.015 * warmth, np.ones_like(warmth), 0.95 - 0.015 * warmth], axis=-1)
    color = albedo[..., None] * tint
    print(f"GROUND REGOLITH mean albedo {color.mean(axis=(0, 1))}")
    return G.image_from_linear("T_Regolith", color)


# ---------------------------------------------------------------------------------------------
# Mesh
# ---------------------------------------------------------------------------------------------


def build_mesh(xs, ys, height):
    """The full-resolution grid as a mesh, then collapsed down to the triangle budget."""
    x, y = np.meshgrid(xs, ys)
    vertices = np.stack([x.ravel(), y.ravel(), height.ravel()], axis=1)
    n = SAMPLES
    index = np.arange(n * n).reshape(n, n)
    a = index[:-1, :-1].ravel()
    b = index[:-1, 1:].ravel()
    c = index[1:, 1:].ravel()
    d = index[1:, :-1].ravel()
    # Alternate the split direction so the grid has no directional streaks
    flip = ((np.arange(n - 1)[:, None] + np.arange(n - 1)[None, :]) % 2).ravel().astype(bool)
    tri1 = np.where(flip[:, None], np.stack([a, d, b], 1), np.stack([a, d, c], 1))
    tri2 = np.where(flip[:, None], np.stack([b, d, c], 1), np.stack([a, c, b], 1))
    faces = np.concatenate([tri1, tri2])
    obj = G.mesh_object("Terrain", vertices, faces)

    # Pin the outer edge in place so the square keeps straight sides while the inside simplifies
    border = (np.abs(vertices[:, 0]) > TERRAIN_SIZE * 0.5 - 0.01) | (np.abs(vertices[:, 1]) > TERRAIN_SIZE * 0.5 - 0.01)
    group = obj.vertex_groups.new(name="Inside")
    group.add([int(i) for i in np.nonzero(~border)[0]], 1.0, "REPLACE")
    modifier = obj.modifiers.new("Decimate", "DECIMATE")
    modifier.decimate_type = "COLLAPSE"
    modifier.use_collapse_triangulate = True
    modifier.vertex_group = "Inside"
    modifier.vertex_group_factor = 1000.0
    modifier.ratio = TRIANGLE_BUDGET / len(faces)
    G.apply_modifiers(obj)
    obj.vertex_groups.clear()
    triangles = G.triangle_count(obj)
    if triangles > TRIANGLE_BUDGET:
        G.decimate_to(obj, TRIANGLE_BUDGET, tolerance=0.0)
    G.triangulate(obj)

    # Planar UVs from the final positions: one image repeat every TILE_METERS
    mesh = obj.data
    positions = G.get_vertices(obj)
    loop_vertices = np.empty(len(mesh.loops), np.int32)
    mesh.loops.foreach_get("vertex_index", loop_vertices)
    uv = positions[loop_vertices, :2] / TILE_METERS
    layer = mesh.uv_layers.new(name="UVMap")
    layer.data.foreach_set("uv", uv.astype(np.float32).ravel())
    G.shade_smooth(obj)
    print(f"GROUND TERRAIN mesh triangles {G.triangle_count(obj)} vertices {len(mesh.vertices)}")
    return obj


def write_regolith_orm():
    """The regolith layer's occlusion (red), roughness (green) and metalness (blue): dusty, matte, not metal."""
    orm = np.zeros((4, 4, 3), np.uint8)
    orm[..., 0] = 255
    orm[..., 1] = round(REGOLITH_ROUGHNESS * 255.0)
    G.write_png(os.path.join(G.TERRAIN_DIR, "RegolithOrm.png"), orm)


def main():
    G.reset_scene()
    xs, ys, height = build_height_field()
    write_heightmap(height)
    terrain = build_mesh(xs, ys, height)
    regolith = build_regolith_image()
    shutil.copyfile(os.path.join(G.work_dir(), regolith.name + ".png"), os.path.join(G.TERRAIN_DIR, "Regolith.png"))
    write_regolith_orm()
    material = G.principled_material("M_Regolith", image=regolith, roughness=REGOLITH_ROUGHNESS)
    G.assign_material(terrain, material)
    glb = os.path.join(G.work_dir(), "Terrain.glb")
    ExportCommon.ExportGlb(glb, [terrain])

    previews = G.PREVIEWS_DIR
    G.check_asset(glb, os.path.join(previews, "Terrain.png"), view="terrain", extra_views=(
        (os.path.join(previews, "TerrainGround.png"), (-10.0, -62.0, 2.2), (150.0, 108.0, -6.0), 28.0),
        (os.path.join(previews, "TerrainCloseup.png"), (105.0, -35.0, 1.8), (125.0, -20.0, -0.5), 30.0),
    ))
    G.cleanup()


main()
