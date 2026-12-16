# Makes the basic shapes of a new project: Shared/Content/Shapes/*.glb, light gray, around their middle.
# Their sizes are the defaults of a Collider 3D, so a shape and its collider fit: a box of 100 cm, a ball
# of radius 50 and a capsule of radius 50 and height 200. Run: python3 MakeShapes.py
#
# glTF has meters, Y up and triangles that turn counterclockwise seen from outside.

import json
import math
import os
import struct

OUTPUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "Shared", "Content", "Shapes")

# How many sides a round shape has
SIDES = 32


class Shape:
    def __init__(self):
        self.vertices = []
        self.triangles = []

    def vertex(self, position, normal, coordinate):
        self.vertices.append((position, normal, coordinate))
        return len(self.vertices) - 1

    # A flat face from its corners, counterclockwise seen from outside
    def quad(self, corners, normal):
        first = [self.vertex(corner, normal, at) for corner, at in zip(corners, ((0, 1), (1, 1), (1, 0), (0, 0)))]
        self.triangles += [(first[0], first[1], first[2]), (first[0], first[2], first[3])]

    # A round surface from its profile, from the top down: (radius, height, outward, upward, V)
    def turn(self, profile):
        rows = []
        for radius, height, outward, upward, v in profile:
            row = []
            for side in range(SIDES + 1):
                angle = 2.0 * math.pi * side / SIDES
                x, z = math.cos(angle), math.sin(angle)
                row.append(self.vertex((x * radius, height, z * radius), (x * outward, upward, z * outward), (1.0 - side / SIDES, v)))
            rows.append(row)
        for (upper, above), (lower, below) in zip(zip(rows, profile), zip(rows[1:], profile[1:])):
            for side in range(SIDES):
                if above[0] > 0.0:
                    self.triangles.append((upper[side], upper[side + 1], lower[side]))
                if below[0] > 0.0:
                    self.triangles.append((upper[side + 1], lower[side + 1], lower[side]))

    # A flat round face at height, seen from above or from below
    def cap(self, radius, height, up):
        middle = self.vertex((0.0, height, 0.0), (0.0, up, 0.0), (0.5, 0.5))
        rim = []
        for side in range(SIDES):
            angle = 2.0 * math.pi * side / SIDES
            x, z = math.cos(angle), math.sin(angle)
            rim.append(self.vertex((x * radius, height, z * radius), (0.0, up, 0.0), (0.5 + x * 0.5, 0.5 + z * 0.5)))
        for side in range(SIDES):
            other = (side + 1) % SIDES
            self.triangles.append((middle, rim[other], rim[side]) if up > 0.0 else (middle, rim[side], rim[other]))

    def write(self, name):
        positions = b"".join(struct.pack("<3f", *position) for position, _, _ in self.vertices)
        normals = b"".join(struct.pack("<3f", *normal) for _, normal, _ in self.vertices)
        coordinates = b"".join(struct.pack("<2f", *coordinate) for _, _, coordinate in self.vertices)
        indices = b"".join(struct.pack("<3H", *triangle) for triangle in self.triangles)
        indices += b"\0" * (-len(indices) % 4)
        views, offset = [], 0
        for data, target in ((positions, 34962), (normals, 34962), (coordinates, 34962), (indices, 34963)):
            views.append({"buffer": 0, "byteOffset": offset, "byteLength": len(data), "target": target})
            offset += len(data)
        count = len(self.vertices)
        corners = list(zip(*(position for position, _, _ in self.vertices)))
        document = {
            "asset": {"version": "2.0", "generator": "MakeShapes.py"},
            "scene": 0,
            "scenes": [{"nodes": [0]}],
            "nodes": [{"mesh": 0, "name": name}],
            "materials": [{"name": "Gray", "pbrMetallicRoughness": {
                "baseColorFactor": [0.6, 0.6, 0.6, 1.0], "metallicFactor": 0.0, "roughnessFactor": 0.8}}],
            "meshes": [{"name": name, "primitives": [{
                "attributes": {"POSITION": 0, "NORMAL": 1, "TEXCOORD_0": 2}, "indices": 3, "material": 0}]}],
            "accessors": [
                {"bufferView": 0, "componentType": 5126, "count": count, "type": "VEC3",
                 "min": [min(axis) for axis in corners], "max": [max(axis) for axis in corners]},
                {"bufferView": 1, "componentType": 5126, "count": count, "type": "VEC3"},
                {"bufferView": 2, "componentType": 5126, "count": count, "type": "VEC2"},
                {"bufferView": 3, "componentType": 5123, "count": len(self.triangles) * 3, "type": "SCALAR"}],
            "bufferViews": views,
            "buffers": [{"byteLength": offset}],
        }
        text = json.dumps(document, separators=(",", ":")).encode()
        text += b" " * (-len(text) % 4)
        binary = positions + normals + coordinates + indices
        with open(os.path.join(OUTPUT, name + ".glb"), "wb") as file:
            file.write(struct.pack("<4sII", b"glTF", 2, 12 + 8 + len(text) + 8 + len(binary)))
            file.write(struct.pack("<I4s", len(text), b"JSON") + text)
            file.write(struct.pack("<I4s", len(binary), b"BIN\0") + binary)


# A quarter of a circle of radius 0.5, its middle at height: from the top, or down to the bottom
def quarter(height, top, v_from, v_to):
    points = []
    for step in range(SIDES // 4 + 1):
        share = step / (SIDES // 4)
        angle = math.pi / 2.0 * (1.0 - share if top else -share)
        outward = 0.0 if abs(math.cos(angle)) < 1e-9 else math.cos(angle)
        points.append((0.5 * outward, height + 0.5 * math.sin(angle), outward, math.sin(angle), v_from + (v_to - v_from) * share))
    return points


def make_box():
    shape, h = Shape(), 0.5
    shape.quad([(-h, -h, h), (h, -h, h), (h, h, h), (-h, h, h)], (0.0, 0.0, 1.0))
    shape.quad([(h, -h, -h), (-h, -h, -h), (-h, h, -h), (h, h, -h)], (0.0, 0.0, -1.0))
    shape.quad([(h, -h, h), (h, -h, -h), (h, h, -h), (h, h, h)], (1.0, 0.0, 0.0))
    shape.quad([(-h, -h, -h), (-h, -h, h), (-h, h, h), (-h, h, -h)], (-1.0, 0.0, 0.0))
    shape.quad([(-h, h, h), (h, h, h), (h, h, -h), (-h, h, -h)], (0.0, 1.0, 0.0))
    shape.quad([(-h, -h, -h), (h, -h, -h), (h, -h, h), (-h, -h, h)], (0.0, -1.0, 0.0))
    shape.write("Box")


def make_sphere():
    shape = Shape()
    shape.turn(quarter(0.0, True, 0.0, 0.5) + quarter(0.0, False, 0.5, 1.0)[1:])
    shape.write("Sphere")


def make_capsule():
    shape = Shape()
    shape.turn(quarter(0.5, True, 0.0, 0.25) + quarter(-0.5, False, 0.75, 1.0))
    shape.write("Capsule")


def make_cylinder():
    shape = Shape()
    shape.turn([(0.5, 0.5, 1.0, 0.0, 0.0), (0.5, -0.5, 1.0, 0.0, 1.0)])
    shape.cap(0.5, 0.5, 1.0)
    shape.cap(0.5, -0.5, -1.0)
    shape.write("Cylinder")


def make_cone():
    # Its side leans by half its width over its height, and the normals lean with it
    shape, length = Shape(), math.hypot(1.0, 0.5)
    shape.turn([(0.0, 0.5, 1.0 / length, 0.5 / length, 0.0), (0.5, -0.5, 1.0 / length, 0.5 / length, 1.0)])
    shape.cap(0.5, -0.5, -1.0)
    shape.write("Cone")


def make_plane():
    shape, h = Shape(), 0.5
    shape.quad([(-h, 0.0, h), (h, 0.0, h), (h, 0.0, -h), (-h, 0.0, -h)], (0.0, 1.0, 0.0))
    shape.write("Plane")


if __name__ == "__main__":
    os.makedirs(OUTPUT, exist_ok=True)
    for make in (make_box, make_sphere, make_capsule, make_cylinder, make_cone, make_plane):
        make()
