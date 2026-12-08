"""Shared helpers for the Ground team's Outpost assets (terrain, rocks, boulders, Earth).

Everything here is written from scratch for these scripts: gradient and cell noise in numpy,
a small PNG writer, mesh building, Principled materials, high-to-low baking with Cycles,
glTF export, and the after-export check that imports a .glb back and renders a preview.
Run the asset scripts headless:
    blender -b --factory-startup --python Art/Blender/<Name>.py
"""

import math
import os
import shutil
import struct
import sys
import tempfile
import zlib

import bmesh
import bpy
import numpy as np

import ExportCommon

# ---------------------------------------------------------------------------------------------
# Folders
# ---------------------------------------------------------------------------------------------

BLENDER_DIR = os.path.dirname(os.path.abspath(__file__))
ART_DIR = os.path.dirname(BLENDER_DIR)
PROJECT_DIR = os.path.dirname(ART_DIR)
MESHES_DIR = os.path.join(PROJECT_DIR, "Content", "Meshes")
TERRAIN_DIR = os.path.join(PROJECT_DIR, "Content", "Terrain")
PREVIEWS_DIR = os.path.join(ART_DIR, "Previews")

# Images written while a script runs; removed when the script ends
_WORK_DIR = None


def work_dir():
    """A temporary folder for images on their way into Blender."""
    global _WORK_DIR
    if _WORK_DIR is None:
        _WORK_DIR = tempfile.mkdtemp(prefix="GroundArt_")
    return _WORK_DIR


def cleanup():
    """Removes the temporary folder."""
    global _WORK_DIR
    if _WORK_DIR is not None:
        shutil.rmtree(_WORK_DIR, ignore_errors=True)
        _WORK_DIR = None


def script_args():
    """The arguments given after '--' on Blender's command line."""
    return sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []


# ---------------------------------------------------------------------------------------------
# Small math
# ---------------------------------------------------------------------------------------------


def smoothstep(edge0, edge1, x):
    """0 below edge0, 1 above edge1, a smooth S-curve between."""
    t = np.clip((x - edge0) / (edge1 - edge0), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def smooth_min(a, b, k):
    """The smaller of a and b, with the corner between them rounded over a width k."""
    k = np.maximum(k, 1e-6)
    h = np.clip(0.5 + 0.5 * (b - a) / k, 0.0, 1.0)
    return b + (a - b) * h - k * h * (1.0 - h)


def smooth_max(a, b, k):
    """The larger of a and b, with the corner between them rounded over a width k."""
    return -smooth_min(-a, -b, k)


def linear_to_srgb(c):
    """Linear light to sRGB-encoded values, both 0..1."""
    c = np.clip(c, 0.0, 1.0)
    return np.where(c <= 0.0031308, c * 12.92, 1.055 * np.power(c, 1.0 / 2.4) - 0.055)


def srgb_to_linear(c):
    """sRGB-encoded values to linear light, both 0..1."""
    c = np.clip(c, 0.0, 1.0)
    return np.where(c <= 0.04045, c / 12.92, np.power((c + 0.055) / 1.055, 2.4))


# ---------------------------------------------------------------------------------------------
# Noise
# ---------------------------------------------------------------------------------------------


class Noise:
    """Seeded gradient noise (2D and 3D) and cell noise, vectorized over numpy arrays.

    2D functions take an optional integer period in lattice cells, so images made from them
    repeat seamlessly.
    """

    def __init__(self, seed):
        rng = np.random.default_rng(seed)
        self.perm = rng.permutation(256).astype(np.int64)
        angles = rng.uniform(0.0, 2.0 * math.pi, 256)
        self.grad2 = np.stack([np.cos(angles), np.sin(angles)], axis=1)
        g3 = rng.normal(size=(256, 3))
        self.grad3 = g3 / np.linalg.norm(g3, axis=1, keepdims=True)
        self.jitter2 = rng.uniform(0.0, 1.0, (256, 2))
        self.jitter3 = rng.uniform(0.0, 1.0, (256, 3))
        self.value = rng.uniform(0.0, 1.0, 256)
        self.offsets = rng.integers(0, 4096, (32, 3))

    def hash2(self, ix, iy):
        """A lattice point's hash, 0..255."""
        return self.perm[(self.perm[ix & 255] + iy) & 255]

    def hash3(self, ix, iy, iz):
        """A 3D lattice point's hash, 0..255."""
        return self.perm[(self.perm[(self.perm[ix & 255] + iy) & 255] + iz) & 255]

    @staticmethod
    def fade(t):
        """The quintic ease that makes gradient noise smooth across cells."""
        return t * t * t * (t * (t * 6.0 - 15.0) + 10.0)

    def perlin2(self, x, y, period=None):
        """2D gradient noise, about -1..1."""
        x0f = np.floor(x)
        y0f = np.floor(y)
        fx = x - x0f
        fy = y - y0f
        x0 = x0f.astype(np.int64)
        y0 = y0f.astype(np.int64)
        x1 = x0 + 1
        y1 = y0 + 1
        if period is not None:
            x0 %= period
            x1 %= period
            y0 %= period
            y1 %= period
        g00 = self.grad2[self.hash2(x0, y0)]
        g10 = self.grad2[self.hash2(x1, y0)]
        g01 = self.grad2[self.hash2(x0, y1)]
        g11 = self.grad2[self.hash2(x1, y1)]
        n00 = g00[..., 0] * fx + g00[..., 1] * fy
        n10 = g10[..., 0] * (fx - 1.0) + g10[..., 1] * fy
        n01 = g01[..., 0] * fx + g01[..., 1] * (fy - 1.0)
        n11 = g11[..., 0] * (fx - 1.0) + g11[..., 1] * (fy - 1.0)
        u = self.fade(fx)
        v = self.fade(fy)
        return ((n00 + (n10 - n00) * u) * (1.0 - v) + (n01 + (n11 - n01) * u) * v) * 1.41

    def perlin3(self, x, y, z):
        """3D gradient noise, about -1..1."""
        x0f, y0f, z0f = np.floor(x), np.floor(y), np.floor(z)
        fx, fy, fz = x - x0f, y - y0f, z - z0f
        x0, y0, z0 = x0f.astype(np.int64), y0f.astype(np.int64), z0f.astype(np.int64)
        u, v, w = self.fade(fx), self.fade(fy), self.fade(fz)
        result = 0.0
        for dx in (0, 1):
            for dy in (0, 1):
                for dz in (0, 1):
                    g = self.grad3[self.hash3(x0 + dx, y0 + dy, z0 + dz)]
                    dot = g[..., 0] * (fx - dx) + g[..., 1] * (fy - dy) + g[..., 2] * (fz - dz)
                    weight = (u if dx else 1.0 - u) * (v if dy else 1.0 - v) * (w if dz else 1.0 - w)
                    result = result + dot * weight
        return result * 1.2

    def fbm2(self, x, y, octaves=5, gain=0.5, period=None):
        """Layered 2D noise; each layer doubles the frequency. With a period, coordinates are in lattice cells of the first layer."""
        total = 0.0
        amplitude = 1.0
        norm = 0.0
        for octave in range(octaves):
            scale = 2 ** octave
            ox, oy, _ = self.offsets[octave]
            total = total + amplitude * self.perlin2(x * scale + ox, y * scale + oy, None if period is None else period * scale)
            norm += amplitude
            amplitude *= gain
        return total / norm

    def fbm3(self, x, y, z, octaves=5, gain=0.5, lacunarity=2.0):
        """Layered 3D noise."""
        total = 0.0
        amplitude = 1.0
        norm = 0.0
        frequency = 1.0
        for octave in range(octaves):
            ox, oy, oz = self.offsets[octave]
            total = total + amplitude * self.perlin3(x * frequency + ox, y * frequency + oy, z * frequency + oz)
            norm += amplitude
            amplitude *= gain
            frequency *= lacunarity
        return total / norm

    def ridged3(self, x, y, z, octaves=5, gain=0.5):
        """Layered 3D noise folded into sharp ridges, 0..1."""
        total = 0.0
        amplitude = 1.0
        norm = 0.0
        for octave in range(octaves):
            scale = 2 ** octave
            ox, oy, oz = self.offsets[octave + 8]
            n = 1.0 - np.abs(self.perlin3(x * scale + ox, y * scale + oy, z * scale + oz))
            total = total + amplitude * n * n
            norm += amplitude
            amplitude *= gain
        return total / norm

    def cells2(self, x, y, period=None):
        """2D cell noise: distance to the nearest and second nearest scattered point, and the nearest point's hash."""
        x0f = np.floor(x)
        y0f = np.floor(y)
        fx = x - x0f
        fy = y - y0f
        x0 = x0f.astype(np.int64)
        y0 = y0f.astype(np.int64)
        f1 = np.full(np.shape(x), np.inf)
        f2 = np.full(np.shape(x), np.inf)
        nearest = np.zeros(np.shape(x), dtype=np.int64)
        for dx in (-1, 0, 1):
            for dy in (-1, 0, 1):
                cx = x0 + dx
                cy = y0 + dy
                if period is not None:
                    cx = cx % period
                    cy = cy % period
                h = self.hash2(cx, cy)
                px = dx + self.jitter2[h, 0] - fx
                py = dy + self.jitter2[h, 1] - fy
                d = np.sqrt(px * px + py * py)
                closer = d < f1
                f2 = np.where(closer, f1, np.minimum(f2, d))
                nearest = np.where(closer, h, nearest)
                f1 = np.where(closer, d, f1)
        return f1, f2, nearest


def periodic_blur(image, radius_px):
    """A Gaussian blur of a repeating image (2D or 2D with channels), done in frequency space."""
    h, w = image.shape[:2]
    fy = np.fft.fftfreq(h)[:, None]
    fx = np.fft.fftfreq(w)[None, :]
    sigma = radius_px
    kernel = np.exp(-2.0 * (math.pi ** 2) * (sigma ** 2) * (fx * fx + fy * fy))
    if image.ndim == 2:
        return np.real(np.fft.ifft2(np.fft.fft2(image) * kernel))
    out = np.empty_like(image)
    for c in range(image.shape[2]):
        out[..., c] = np.real(np.fft.ifft2(np.fft.fft2(image[..., c]) * kernel))
    return out


# ---------------------------------------------------------------------------------------------
# PNG files
# ---------------------------------------------------------------------------------------------


def write_png(path, pixels):
    """Writes a PNG. pixels: (H, W) gray or (H, W, 3/4) color, uint8 or uint16, top row first."""
    pixels = np.ascontiguousarray(pixels)
    height, width = pixels.shape[:2]
    channels = 1 if pixels.ndim == 2 else pixels.shape[2]
    color_type = {1: 0, 3: 2, 4: 6}[channels]
    bit_depth = 16 if pixels.dtype == np.uint16 else 8
    data = pixels.astype(">u2") if bit_depth == 16 else pixels.astype(np.uint8)
    rows = data.reshape(height, -1).view(np.uint8).reshape(height, -1)
    raw = np.concatenate([np.zeros((height, 1), np.uint8), rows], axis=1).tobytes()

    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body) & 0xFFFFFFFF)

    header = struct.pack(">IIBBBBB", width, height, bit_depth, color_type, 0, 0, 0)
    with open(path, "wb") as file:
        file.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def image_from_linear(name, rgb_linear):
    """A packed Blender image from linear colors (H, W, 3), top row first, stored as an sRGB PNG."""
    encoded = np.round(linear_to_srgb(rgb_linear) * 255.0).astype(np.uint8)
    path = os.path.join(work_dir(), name + ".png")
    write_png(path, encoded)
    image = bpy.data.images.load(path)
    image.name = name
    image.colorspace_settings.name = "sRGB"
    image.pack()
    return image


def image_from_data(name, values):
    """A packed Blender image from data (H, W, 3) in 0..1, top row first, stored as they are: for
    roughness, metalness and normal images, which no color space applies to."""
    encoded = np.round(np.clip(values, 0.0, 1.0) * 255.0).astype(np.uint8)
    path = os.path.join(work_dir(), name + ".png")
    write_png(path, encoded)
    image = bpy.data.images.load(path)
    image.name = name
    image.colorspace_settings.name = "Non-Color"
    image.pack()
    return image


def image_to_linear(image):
    """A float Blender image's pixels as (H, W, 3) linear colors, top row first."""
    width, height = image.size
    pixels = np.empty(width * height * 4, np.float32)
    image.pixels.foreach_get(pixels)
    return pixels.reshape(height, width, 4)[::-1, :, :3].astype(np.float64)


# ---------------------------------------------------------------------------------------------
# Scene and meshes
# ---------------------------------------------------------------------------------------------


def reset_scene():
    """An empty scene in metric units."""
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.unit_settings.system = "METRIC"
    scene.unit_settings.scale_length = 1.0
    return scene


def mesh_object(name, vertices, faces, uvs=None):
    """A mesh object from vertex positions (N, 3) and faces (M, 3 or 4); uvs are per face corner (M * k, 2)."""
    vertices = np.asarray(vertices, np.float64)
    faces = np.asarray(faces, np.int64)
    corners = faces.shape[1]
    mesh = bpy.data.meshes.new(name)
    mesh.vertices.add(len(vertices))
    mesh.vertices.foreach_set("co", vertices.astype(np.float32).ravel())
    mesh.loops.add(faces.size)
    mesh.loops.foreach_set("vertex_index", faces.astype(np.int32).ravel())
    mesh.polygons.add(len(faces))
    mesh.polygons.foreach_set("loop_start", np.arange(0, faces.size, corners, dtype=np.int32))
    mesh.update(calc_edges=True)
    mesh.validate()
    if uvs is not None:
        layer = mesh.uv_layers.new(name="UVMap")
        layer.data.foreach_set("uv", np.asarray(uvs, np.float32).ravel())
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(obj)
    return obj


def get_vertices(obj):
    """An object's vertex positions as (N, 3)."""
    mesh = obj.data
    co = np.empty(len(mesh.vertices) * 3, np.float32)
    mesh.vertices.foreach_get("co", co)
    return co.reshape(-1, 3).astype(np.float64)


def set_vertices(obj, positions):
    """Moves an object's vertices."""
    obj.data.vertices.foreach_set("co", np.asarray(positions, np.float32).ravel())
    obj.data.update()


def triangle_count(obj):
    """The number of triangles an object's mesh draws with."""
    mesh = obj.data
    mesh.calc_loop_triangles()
    return len(mesh.loop_triangles)


def select_only(objects, active=None):
    """Selects exactly these objects and makes one active."""
    for obj in bpy.context.scene.objects:
        if obj is not None:
            obj.select_set(False)
    for obj in objects:
        obj.select_set(True)
    bpy.context.view_layer.objects.active = active if active is not None else objects[0]


def apply_modifiers(obj):
    """Applies an object's modifiers."""
    select_only([obj])
    for modifier in list(obj.modifiers):
        bpy.ops.object.modifier_apply(modifier=modifier.name)


def decimate_to(obj, target_triangles, tolerance=0.03):
    """Collapses the mesh down to about the given number of triangles."""
    current = triangle_count(obj)
    for _ in range(6):
        if current <= target_triangles * (1.0 + tolerance):
            break
        modifier = obj.modifiers.new("Decimate", "DECIMATE")
        modifier.decimate_type = "COLLAPSE"
        modifier.use_collapse_triangulate = True
        modifier.ratio = max(0.0005, target_triangles / current)
        apply_modifiers(obj)
        current = triangle_count(obj)
    return current


def triangulate(obj):
    """Turns every face into triangles, so the exported count is the count we measure."""
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    bmesh.ops.triangulate(bm, faces=bm.faces[:])
    bm.to_mesh(obj.data)
    bm.free()
    obj.data.update()


def shade_by_angle(obj, degrees):
    """Smooth shading, with hard edges where faces meet at more than the given angle."""
    select_only([obj])
    bpy.ops.object.shade_smooth_by_angle(angle=math.radians(degrees), keep_sharp_edges=False)


def shade_smooth(obj):
    """Smooth shading everywhere."""
    select_only([obj])
    bpy.ops.object.shade_smooth()


def smart_unwrap(obj, margin=0.02, angle=66.0):
    """Unwraps an object's UVs into islands by face angle."""
    select_only([obj])
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=math.radians(angle), island_margin=margin, area_weight=0.0, correct_aspect=True, scale_to_bounds=False)
    bpy.ops.uv.select_all(action="SELECT")
    bpy.ops.uv.pack_islands(rotate=True, margin=margin)
    bpy.ops.object.mode_set(mode="OBJECT")


def place_on_ground(objects):
    """Moves objects so their combined bounds sit centered on the origin, bottom at height 0."""
    all_points = np.concatenate([get_vertices(obj) @ np.array(obj.matrix_world)[:3, :3].T + np.array(obj.matrix_world)[:3, 3] for obj in objects])
    low = all_points.min(axis=0)
    high = all_points.max(axis=0)
    shift = np.array([-(low[0] + high[0]) * 0.5, -(low[1] + high[1]) * 0.5, -low[2]])
    for obj in objects:
        set_vertices(obj, get_vertices(obj) + shift)
    return high - low


# ---------------------------------------------------------------------------------------------
# Materials
# ---------------------------------------------------------------------------------------------


def _material_nodes(name):
    material = bpy.data.materials.new(name)
    if material.node_tree is None:
        material.use_nodes = True
    nodes = material.node_tree.nodes
    bsdf = next((node for node in nodes if node.type == "BSDF_PRINCIPLED"), None)
    output = next((node for node in nodes if node.type == "OUTPUT_MATERIAL"), None)
    if output is None:
        output = nodes.new("ShaderNodeOutputMaterial")
    if bsdf is None:
        bsdf = nodes.new("ShaderNodeBsdfPrincipled")
        material.node_tree.links.new(bsdf.outputs["BSDF"], output.inputs["Surface"])
    return material, bsdf


def principled_material(name, color=(0.8, 0.8, 0.8), image=None, roughness=0.9, metallic=0.0, data_image=None,
                        normal_image=None):
    """A Principled BSDF material the engine reads: a base color (or an image), roughness and metallic (or
    data_image, roughness in green and metalness in blue), and a tangent-space normal_image."""
    material, bsdf = _material_nodes(name)
    material.use_backface_culling = True
    bsdf.inputs["Base Color"].default_value = (color[0], color[1], color[2], 1.0)
    bsdf.inputs["Roughness"].default_value = roughness
    bsdf.inputs["Metallic"].default_value = metallic
    if image is not None:
        texture = material.node_tree.nodes.new("ShaderNodeTexImage")
        texture.image = image
        texture.interpolation = "Linear"
        texture.extension = "REPEAT"
        material.node_tree.links.new(texture.outputs["Color"], bsdf.inputs["Base Color"])
        material.node_tree.nodes.active = texture
    if data_image is not None:
        data = material.node_tree.nodes.new("ShaderNodeTexImage")
        data.image = data_image
        split = material.node_tree.nodes.new("ShaderNodeSeparateColor")
        material.node_tree.links.new(data.outputs["Color"], split.inputs[0])
        material.node_tree.links.new(split.outputs["Green"], bsdf.inputs["Roughness"])
        material.node_tree.links.new(split.outputs["Blue"], bsdf.inputs["Metallic"])
    if normal_image is not None:
        bumps = material.node_tree.nodes.new("ShaderNodeTexImage")
        bumps.image = normal_image
        normal_map = material.node_tree.nodes.new("ShaderNodeNormalMap")
        material.node_tree.links.new(bumps.outputs["Color"], normal_map.inputs["Color"])
        material.node_tree.links.new(normal_map.outputs["Normal"], bsdf.inputs["Normal"])
    return material


def assign_material(obj, material):
    """Gives an object one material."""
    obj.data.materials.clear()
    obj.data.materials.append(material)


# ---------------------------------------------------------------------------------------------
# Baking
# ---------------------------------------------------------------------------------------------


def setup_cycles_bake(samples):
    """Cycles on the CPU, ready to bake."""
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = samples
    scene.cycles.use_denoising = False
    scene.render.threads_mode = "AUTO"


def bake_high_to_low(high_objects, low, kind, size, samples, extrusion, ray_distance, margin=6):
    """Bakes from detailed objects onto a simple one's UVs; returns linear (H, W, 3), top row first.

    kind is 'EMIT' (the detailed material's emitted color), 'AO' (ambient occlusion) or 'NORMAL' (the
    detailed surface's normals in the simple one's tangent space).
    """
    setup_cycles_bake(samples)
    target = bpy.data.images.new(f"Bake_{low.name}_{kind}", size, size, alpha=False, float_buffer=True)
    target.colorspace_settings.name = "Linear Rec.709"
    bake_material, _ = _material_nodes(f"MBake_{low.name}_{kind}")
    node = bake_material.node_tree.nodes.new("ShaderNodeTexImage")
    node.image = target
    bake_material.node_tree.nodes.active = node
    assign_material(low, bake_material)

    bake = bpy.context.scene.render.bake
    bake.use_selected_to_active = True
    bake.cage_extrusion = extrusion
    bake.max_ray_distance = ray_distance
    bake.margin = margin
    bake.margin_type = "EXTEND"
    bake.target = "IMAGE_TEXTURES"
    bake.normal_space = "TANGENT"
    select_only(list(high_objects) + [low], active=low)
    bpy.ops.object.bake(type=kind, use_selected_to_active=True, cage_extrusion=extrusion, max_ray_distance=ray_distance, margin=margin)
    result = image_to_linear(target)
    bpy.data.images.remove(target)
    low.data.materials.clear()
    bpy.data.materials.remove(bake_material)
    return result


# ---------------------------------------------------------------------------------------------
# Export
# ---------------------------------------------------------------------------------------------


def export_glb(path, objects):
    """Exports the given objects as one binary glTF with its images inside, Y up."""
    os.makedirs(os.path.dirname(path), exist_ok=True)
    select_only(objects)
    bpy.ops.export_scene.gltf(
        filepath=path,
        export_format="GLB",
        export_apply=True,
        export_image_format="AUTO",
        use_selection=True,
        export_yup=True,
        export_texcoords=True,
        export_normals=True,
        export_tangents=True,
        export_materials="EXPORT",
        export_cameras=False,
        export_lights=False,
        export_animations=False,
    )
    print(f"GROUND EXPORT {path} {os.path.getsize(path)} bytes")


# ---------------------------------------------------------------------------------------------
# Check: import back, measure, render a preview
# ---------------------------------------------------------------------------------------------


def check_asset(glb_path, preview_path, view="object", extra_views=()):
    """Imports a .glb into a fresh scene, prints its triangle count and bounds, and renders previews.

    view picks the camera: 'object' (three-quarter view), 'terrain' (high overview) or 'sphere'.
    extra_views: (path, camera position, look-at point, lens mm) for more renders of the same scene.
    """
    reset_scene()
    bpy.ops.import_scene.gltf(filepath=glb_path)
    drawn, levels, shapes = ExportCommon.Split(list(bpy.context.scene.objects))
    meshes = [obj for obj in drawn if obj.type == "MESH"]
    # Simpler levels of detail and collision shapes are counted on their own and left out of the preview
    for obj in [obj for level in levels.values() for obj in level] + shapes:
        print(f"GROUND CHECK apart {obj.name} triangles={triangle_count(obj)}")
        bpy.data.objects.remove(obj)
    triangles = 0
    points = []
    materials = set()
    images = set()
    for obj in meshes:
        triangles += triangle_count(obj)
        matrix = np.array(obj.matrix_world)
        points.append(get_vertices(obj) @ matrix[:3, :3].T + matrix[:3, 3])
        for slot in obj.material_slots:
            if slot.material is not None:
                materials.add(slot.material.name)
                for node in slot.material.node_tree.nodes:
                    if node.type == "TEX_IMAGE" and node.image is not None:
                        images.add(f"{node.image.name} {node.image.size[0]}x{node.image.size[1]}")
    points = np.concatenate(points)
    low = points.min(axis=0)
    high = points.max(axis=0)
    size = high - low
    print(f"GROUND CHECK {os.path.basename(glb_path)} triangles={triangles} "
          f"size=({size[0]:.3f}, {size[1]:.3f}, {size[2]:.3f}) min=({low[0]:.3f}, {low[1]:.3f}, {low[2]:.3f}) "
          f"max=({high[0]:.3f}, {high[1]:.3f}, {high[2]:.3f}) materials={sorted(materials)} images={sorted(images)}")

    scene = bpy.context.scene
    scene.render.engine = "BLENDER_EEVEE"
    scene.eevee.taa_render_samples = 64
    scene.render.resolution_x = 1280
    scene.render.resolution_y = 800
    # The background renders black (transparent, saved without alpha) while a faint, even sky
    # light fills the shadows a little, like the game's ambient term, so shadowed sides still read
    scene.render.film_transparent = True
    scene.render.image_settings.color_mode = "RGB"
    scene.view_settings.view_transform = "Standard"
    scene.view_settings.look = "None"
    scene.view_settings.exposure = 1.0
    world = bpy.data.worlds.new("Black")
    world.color = (0.0, 0.0, 0.0)
    if world.node_tree is None:
        world.use_nodes = True
    background = next(node for node in world.node_tree.nodes if node.type == "BACKGROUND")
    background.inputs["Color"].default_value = (1.0, 1.0, 1.0, 1.0)
    background.inputs["Strength"].default_value = 0.06
    scene.world = world

    center = (low + high) * 0.5
    radius = float(np.linalg.norm(size) * 0.5)

    # One hard sun, low over the horizon
    sun_data = bpy.data.lights.new("Sun", "SUN")
    sun_data.energy = 4.0
    sun_data.angle = math.radians(0.53)
    sun = bpy.data.objects.new("Sun", sun_data)
    scene.collection.objects.link(sun)

    camera_data = bpy.data.cameras.new("Camera")
    camera_data.clip_start = max(0.001, radius * 0.002)
    camera_data.clip_end = radius * 50.0
    camera = bpy.data.objects.new("Camera", camera_data)
    scene.collection.objects.link(camera)
    scene.camera = camera

    def aim(obj, position, target):
        direction = np.asarray(target, float) - np.asarray(position, float)
        obj.location = tuple(position)
        obj.rotation_euler = _look_rotation(direction)

    if view == "terrain":
        sun.rotation_euler = _look_rotation(_direction(azimuth_deg=80.0, elevation_deg=-8.0))
        camera_data.lens = 30.0
        aim(camera, (-150.0, -390.0, 170.0), (0.0, -10.0, -10.0))
    elif view == "sphere":
        sun.rotation_euler = _look_rotation(_direction(azimuth_deg=60.0, elevation_deg=-15.0))
        camera_data.lens = 85.0
        distance = radius / math.sin(math.atan(18.0 / 85.0)) * 1.05
        aim(camera, center + np.array([0.0, -distance, 0.0]), center)
    else:
        sun.rotation_euler = _look_rotation(_direction(azimuth_deg=75.0, elevation_deg=-25.0))
        camera_data.lens = 70.0
        half_fov = math.atan(16.0 / 70.0)
        distance = radius / math.sin(half_fov) * 1.02
        direction = np.array([math.sin(math.radians(-30)) * math.cos(math.radians(22)), -math.cos(math.radians(-30)) * math.cos(math.radians(22)), math.sin(math.radians(22))])
        aim(camera, center + direction * distance, center)

    os.makedirs(os.path.dirname(preview_path), exist_ok=True)
    scene.render.filepath = preview_path
    bpy.ops.render.render(write_still=True)
    for path, position, target, lens in extra_views:
        camera_data.lens = lens
        aim(camera, position, target)
        scene.render.filepath = path
        bpy.ops.render.render(write_still=True)
    return triangles, low, high


def _direction(azimuth_deg, elevation_deg):
    """A unit direction from a compass angle (0 = +Y, 90 = +X) and an elevation (negative = downward)."""
    a = math.radians(azimuth_deg)
    e = math.radians(elevation_deg)
    return np.array([math.sin(a) * math.cos(e), math.cos(a) * math.cos(e), math.sin(e)])


def _look_rotation(direction):
    """The Euler rotation that points a camera or light (which look down their -Z) along a direction."""
    from mathutils import Vector

    return Vector(tuple(float(v) for v in direction)).to_track_quat("-Z", "Y").to_euler()
