"""Outpost Earth: a sphere of radius 1 m with an image of an invented Earth-like planet.

The image is equirectangular, 1024 x 512, made per pixel from 3D noise sampled on the sphere,
so it has no seam and no pinching at the poles: continents from warped layered noise, land
colored by temperature and moisture (forest, grassland, steppe, desert, tundra, mountains,
ice), oceans darker in the deep and lighter over the shelves, sea ice at the poles, and clouds
in latitude bands with swirling storms. No emission; the game lights it with the sun.

The origin is the sphere's center (the game scales it to the real size and places it in the sky).
North is +Z in Blender (+Y in the glTF file).

Outputs Content/Meshes/Earth.glb and Art/Previews/Earth.png.
Run: blender -b --factory-startup --python Art/Blender/Earth.py
"""

import math
import os
import sys

import numpy as np

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ExportCommon  # noqa: E402
import GroundCommon as G  # noqa: E402

WIDTH = 1024
HEIGHT = 512
SEGMENTS = 64
RINGS = 32
SEED = 1969

# Linear albedos of the surfaces, as seen from space
DEEP_OCEAN = np.array([0.004, 0.012, 0.040])
SHELF_OCEAN = np.array([0.012, 0.050, 0.080])
FOREST = np.array([0.030, 0.055, 0.022])
GRASSLAND = np.array([0.085, 0.100, 0.042])
STEPPE = np.array([0.170, 0.150, 0.085])
DESERT = np.array([0.330, 0.240, 0.140])
TUNDRA = np.array([0.120, 0.115, 0.090])
MOUNTAIN = np.array([0.110, 0.085, 0.060])
ICE = np.array([0.760, 0.800, 0.840])
CLOUD = np.array([0.800, 0.810, 0.830])


def rotate_about(points, axis, angle):
    """Rotates points (N, 3) about unit axes (N, 3) by angles (N,), Rodrigues' formula."""
    cos = np.cos(angle)[..., None]
    sin = np.sin(angle)[..., None]
    cross = np.cross(axis, points)
    dot = np.sum(axis * points, axis=-1, keepdims=True)
    return points * cos + cross * sin + axis * dot * (1.0 - cos)


def build_image():
    """The planet's surface and clouds as linear colors (HEIGHT, WIDTH, 3), top row = north."""
    noise = G.Noise(SEED)
    rng = np.random.default_rng(SEED)
    u = (np.arange(WIDTH) + 0.5) / WIDTH
    v = 1.0 - (np.arange(HEIGHT) + 0.5) / HEIGHT
    lon = u[None, :] * 2.0 * math.pi
    lat = (v[:, None] - 0.5) * math.pi
    lon, lat = np.broadcast_arrays(lon, lat)
    p = np.stack([np.cos(lat) * np.cos(lon), np.cos(lat) * np.sin(lon), np.sin(lat)], axis=-1)
    x, y, z = p[..., 0], p[..., 1], p[..., 2]
    abs_lat = np.abs(lat) / (math.pi * 0.5)

    # Continents: layered noise, its coordinates bent by more noise for organic coastlines
    wx = x + 0.45 * noise.fbm3(x * 1.3 + 10, y * 1.3, z * 1.3, octaves=4)
    wy = y + 0.45 * noise.fbm3(x * 1.3 + 20, y * 1.3, z * 1.3, octaves=4)
    wz = z + 0.45 * noise.fbm3(x * 1.3 + 30, y * 1.3, z * 1.3, octaves=4)
    elevation = noise.fbm3(wx * 1.25, wy * 1.25, wz * 1.25, octaves=8, gain=0.52)
    elevation += 0.18 * (noise.ridged3(wx * 2.2 + 5, wy * 2.2, wz * 2.2, octaves=5) - 0.5)
    sea_level = np.quantile(elevation, 0.69)
    land = elevation > sea_level
    high = np.clip((elevation - sea_level) / (elevation.max() - sea_level), 0.0, 1.0)
    deep = np.clip((sea_level - elevation) / (sea_level - elevation.min()), 0.0, 1.0)

    # Climate: cold toward the poles and up high; wet at the equator and in the mid-latitudes,
    # dry in the subtropics and far inland
    temperature = 1.0 - 1.15 * abs_lat ** 1.3 - 0.6 * high + 0.08 * noise.fbm3(x * 3 + 50, y * 3, z * 3, octaves=3)
    band = 0.55 * np.exp(-((abs_lat - 0.0) / 0.13) ** 2) - 0.45 * np.exp(-((abs_lat - 0.29) / 0.1) ** 2) + 0.3 * np.exp(-((abs_lat - 0.6) / 0.15) ** 2)
    coast = np.exp(-high / 0.08)
    moisture = 0.58 + band + 0.25 * coast - 0.35 * np.clip(high * 3.0, 0.0, 1.0) * 0.4 + 0.35 * noise.fbm3(x * 2.4 + 70, y * 2.4, z * 2.4, octaves=5)
    moisture = np.clip(moisture, 0.0, 1.0)

    # Mountain ranges: sharp ridge lines across the higher ground
    ranges = noise.ridged3(wx * 4.0 + 60, wy * 4.0, wz * 4.0, octaves=5) ** 2

    # Land colors blended by climate
    weights = {
        "desert": G.smoothstep(0.34, 0.18, moisture) * G.smoothstep(0.4, 0.65, temperature),
        "steppe": np.exp(-((moisture - 0.36) / 0.1) ** 2) * G.smoothstep(0.2, 0.45, temperature) + 0.06,
        "grass": np.exp(-((moisture - 0.52) / 0.12) ** 2) * G.smoothstep(0.15, 0.4, temperature),
        "forest": G.smoothstep(0.55, 0.75, moisture) * G.smoothstep(0.1, 0.35, temperature),
        "tundra": G.smoothstep(0.3, 0.1, temperature) * G.smoothstep(-0.05, 0.1, temperature),
        "mountain": G.smoothstep(0.4, 0.7, high) * 1.3 * ranges,
    }
    colors = {"desert": DESERT, "steppe": STEPPE, "grass": GRASSLAND, "forest": FOREST, "tundra": TUNDRA, "mountain": MOUNTAIN}
    total = sum(weights.values()) + 1e-4
    ground = sum(weights[k][..., None] * colors[k] for k in weights) / total[..., None]
    ground *= (1.0 + 0.3 * noise.fbm3(x * 9 + 90, y * 9, z * 9, octaves=5) + 0.25 * (ranges - 0.3))[..., None]
    # Sand seas: lighter and redder streaks within the deserts
    dunes = G.smoothstep(0.0, 0.5, noise.fbm3(x * 14 + 5, y * 14, z * 5, octaves=4))
    ground = ground * (1.0 + (0.25 * dunes * weights["desert"] / total)[..., None] * np.array([1.0, 0.8, 0.55]))
    snow = G.smoothstep(0.02, -0.12, temperature)
    ground = ground + (ICE - ground) * snow[..., None]

    # Oceans: shallow shelves along the coasts, sea ice near the poles
    shelf = np.exp(-deep / 0.05)
    ocean = DEEP_OCEAN + (SHELF_OCEAN - DEEP_OCEAN) * shelf[..., None]
    ocean *= (1.0 + 0.12 * noise.fbm3(x * 6 + 7, y * 6, z * 6, octaves=3))[..., None]
    sea_ice = G.smoothstep(0.84, 0.9, abs_lat + 0.1 * noise.fbm3(x * 4 + 3, y * 4, z * 4, octaves=6))
    ocean = ocean + (ICE * 0.92 - ocean) * sea_ice[..., None]
    coast_blend = G.smoothstep(-0.004, 0.004, elevation - sea_level)
    surface = ocean + (ground - ocean) * coast_blend[..., None]

    # Clouds: storms twist the field around their centers; bands follow the latitudes
    points = p.reshape(-1, 3)
    storms = rng.normal(size=(10, 3))
    storms /= np.linalg.norm(storms, axis=1, keepdims=True)
    storms[:, 2] = np.sign(storms[:, 2]) * np.clip(np.abs(storms[:, 2]), 0.25, 0.85)
    storms /= np.linalg.norm(storms, axis=1, keepdims=True)
    for center in storms:
        near = np.arccos(np.clip(points @ center, -1.0, 1.0))
        strength = rng.uniform(1.5, 3.2) * np.sign(center[2])
        radius = rng.uniform(0.08, 0.2)
        twist = strength * np.exp(-(near / radius) ** 2)
        points = rotate_about(points, np.broadcast_to(center, points.shape), twist)
    cx, cy, cz = (points[:, i].reshape(HEIGHT, WIDTH) for i in range(3))
    # Stretch along the latitudes: more change north-south than east-west
    warp = 0.35 * noise.fbm3(cx * 2.0 + 500, cy * 2.0, cz * 4.0, octaves=4)
    field = noise.fbm3(cx * 2.6 + 200 + warp, cy * 2.6 - warp, cz * 6.5 + warp, octaves=7, gain=0.58)
    field += 0.5 * noise.fbm3(cx * 1.2 + 300, cy * 1.2, cz * 3.0, octaves=3)
    cover = 0.50 * np.exp(-(abs_lat / 0.09) ** 2) + 0.18 + 0.42 * np.exp(-((abs_lat - 0.62) / 0.14) ** 2) - 0.16 * np.exp(-((abs_lat - 0.27) / 0.08) ** 2)
    threshold = np.quantile(field, 0.46) - (cover - 0.35) * 0.55
    clouds = G.smoothstep(threshold - 0.02, threshold + 0.22, field)
    wisps = G.smoothstep(0.1, 0.5, noise.fbm3(cx * 9 + 400, cy * 9, cz * 18, octaves=4))
    clouds = np.clip(clouds * (0.65 + 0.35 * wisps) * 1.15, 0.0, 1.0)

    # Clouds cast a faint shadow just beside themselves
    shadow = np.roll(clouds, 3, axis=1)
    surface = surface * (1.0 - 0.35 * shadow[..., None])
    color = surface + (CLOUD - surface) * clouds[..., None]
    print(f"GROUND EARTH land {land.mean():.2f} cloud cover {clouds.mean():.2f} mean albedo {color.mean(axis=(0, 1)).round(3)}")
    return color


def build_sphere():
    """A UV sphere of radius 1: rings of quads, triangle fans at the poles, UVs matching the image."""
    vertices = [(0.0, 0.0, 1.0)]
    for ring in range(1, RINGS):
        lat = math.pi * 0.5 - math.pi * ring / RINGS
        for segment in range(SEGMENTS):
            lon = 2.0 * math.pi * segment / SEGMENTS
            vertices.append((math.cos(lat) * math.cos(lon), math.cos(lat) * math.sin(lon), math.sin(lat)))
    vertices.append((0.0, 0.0, -1.0))
    south = len(vertices) - 1

    def index(ring, segment):
        return 1 + (ring - 1) * SEGMENTS + segment % SEGMENTS

    def uv(ring, segment):
        return (segment / SEGMENTS, 1.0 - ring / RINGS)

    faces = []
    uvs = []
    for segment in range(SEGMENTS):
        # Counter-clockwise seen from outside
        faces.append((0, index(1, segment), index(1, segment + 1)))
        uvs += [((segment + 0.5) / SEGMENTS, 1.0), uv(1, segment), uv(1, segment + 1)]
    for ring in range(1, RINGS - 1):
        for segment in range(SEGMENTS):
            faces.append((index(ring, segment), index(ring + 1, segment), index(ring + 1, segment + 1), index(ring, segment + 1)))
            uvs += [uv(ring, segment), uv(ring + 1, segment), uv(ring + 1, segment + 1), uv(ring, segment + 1)]
    quads = faces[SEGMENTS:]
    tris = faces[:SEGMENTS]
    for segment in range(SEGMENTS):
        tris.append((south, index(RINGS - 1, segment + 1), index(RINGS - 1, segment)))
        uvs_tail = [((segment + 0.5) / SEGMENTS, 0.0), uv(RINGS - 1, segment + 1), uv(RINGS - 1, segment)]
        uvs += uvs_tail

    # Quads split into triangles so every face has three corners
    triangles = list(tris[:SEGMENTS])
    tri_uvs = uvs[:SEGMENTS * 3]
    quad_uvs = uvs[SEGMENTS * 3:SEGMENTS * 3 + len(quads) * 4]
    for q, quad in enumerate(quads):
        a, b, c, d = quad
        ua, ub, uc, ud = quad_uvs[q * 4:q * 4 + 4]
        triangles += [(a, b, c), (a, c, d)]
        tri_uvs += [ua, ub, uc, ua, uc, ud]
    triangles += tris[SEGMENTS:]
    tri_uvs += uvs[SEGMENTS * 3 + len(quads) * 4:]
    obj = G.mesh_object("Earth", np.array(vertices), np.array(triangles), uvs=np.array(tri_uvs))
    G.shade_smooth(obj)
    return obj


def main():
    G.reset_scene()
    earth = build_sphere()
    image = G.image_from_linear("T_Earth", build_image())
    G.assign_material(earth, G.principled_material("M_Earth", image=image, roughness=0.9))
    print(f"GROUND EARTH triangles {G.triangle_count(earth)}")
    glb = os.path.join(G.MESHES_DIR, "Earth.glb")
    ExportCommon.ExportGlb(glb, [earth])
    G.check_asset(glb, os.path.join(G.PREVIEWS_DIR, "Earth.png"), view="sphere")
    G.cleanup()


main()
