# Makes the meshes of Playground: Content/Meshes/*.glb. Run: python3 MakeMeshes.py
#
# glTF has meters, Y up and triangles that turn counterclockwise seen from outside. The rocket is one mesh for each color, so
# that each takes a material of its own.

import math
import os
import random
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
OUTPUT = os.path.join(HERE, "Content", "Meshes")
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(HERE, "..", "..", "Engine", "Source", "Engine", "Blockout"))

from MakeShapes import SIDES, Shape  # noqa: E402


def unit(vector):
    length = math.sqrt(sum(value * value for value in vector)) or 1.0
    return tuple(value / length for value in vector)


def cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


# A smooth line through points, count steps for each gap
def curve(points, count):
    line = []
    for index in range(len(points) - 1):
        a, b = points[max(index - 1, 0)], points[index]
        c, d = points[index + 1], points[min(index + 2, len(points) - 1)]
        for step in range(count):
            t = step / count
            line.append(tuple(0.5 * (2 * q + (r - p) * t + (2 * p - 5 * q + 4 * r - s) * t * t + (3 * q - p - 3 * r + s) * t ** 3)
                              for p, q, r, s in zip(a, b, c, d)))
    return line + [points[-1]]


# The outline of a round body for Shape.turn, from the top down: each point of (radius, height) with its normal
def outline(line):
    rows = []
    for index, (radius, height) in enumerate(line):
        before, after = line[max(index - 1, 0)], line[min(index + 1, len(line) - 1)]
        outward, upward = unit((before[1] - after[1], after[0] - before[0]))
        rows.append((max(radius, 0.0), height, outward, upward, index / (len(line) - 1)))
    return rows


# A grid of points joined into triangles, with the normals of its surface. wrap joins the last column to the first.
# Triangles without an area, as at a tip, are left out
def sheet(shape, grid, wrap):
    columns = len(grid[0])
    rows = []
    for y, row in enumerate(grid):
        line = []
        for x in range(columns + (1 if wrap else 0)):
            left = row[(x - 1) % columns] if wrap else row[max(x - 1, 0)]
            right = row[(x + 1) % columns] if wrap else row[min(x + 1, columns - 1)]
            low, high = grid[max(y - 1, 0)][x % columns], grid[min(y + 1, len(grid) - 1)][x % columns]
            normal = unit(cross([b - a for a, b in zip(left, right)], [b - a for a, b in zip(low, high)]))
            line.append(shape.vertex(row[x % columns], normal, (x / columns, y / (len(grid) - 1))))
        rows.append(line)
    for lower, upper in zip(rows, rows[1:]):
        for x in range(len(lower) - 1):
            for corners in ((lower[x], lower[x + 1], upper[x + 1]), (lower[x], upper[x + 1], upper[x])):
                a, b, c = (shape.vertices[corner][0] for corner in corners)
                if math.hypot(*cross([q - p for p, q in zip(a, b)], [q - p for p, q in zip(a, c)])) > 1e-7:
                    shape.triangles.append(corners)


# A fin: an oval that runs along a line down to a round foot, turned about up by angle
def fin(shape, angle):
    middle = curve([(0.55, 2.55), (1.00, 2.10), (1.42, 1.35), (1.62, 0.60), (1.66, 0.00)], 6)
    turn, grid = (math.cos(angle), math.sin(angle)), []
    for index, (radius, height) in enumerate(middle):
        share = index / (len(middle) - 1)
        end = min(1.0, math.sqrt(max(0.0, 1.0 - max(0.0, share - 0.9) ** 2 / 0.01)))
        width, thick = (0.52 - 0.26 * share) * max(end, 0.02), (0.13 + 0.05 * share) * max(end, 0.02)
        before, after = middle[max(index - 1, 0)], middle[min(index + 1, len(middle) - 1)]
        along = unit((after[0] - before[0], after[1] - before[1]))
        ring = []
        for side in range(16):
            around = 2.0 * math.pi * side / 16
            out, flat = width * math.cos(around), thick * math.sin(around)
            at = radius - along[1] * out
            ring.append((at * turn[0] - flat * turn[1], height + along[0] * out, at * turn[1] + flat * turn[0]))
        grid.append(ring)
    sheet(shape, grid, True)


# A round window in the hull at radius and height, looking along angle: a ring for trim, and glass that bulges
def window(trim, glass, angle, radius, height, size):
    out, side = (math.cos(angle), 0.0, math.sin(angle)), (-math.sin(angle), 0.0, math.cos(angle))

    def place(across, up, forward):
        return tuple(out[axis] * (radius + forward) + side[axis] * across + (height + up if axis == 1 else 0.0) for axis in range(3))

    def ring(width, forward):
        return [place(width * math.cos(-2.0 * math.pi * step / 24), width * math.sin(-2.0 * math.pi * step / 24), forward) for step in range(24)]

    sheet(trim, [ring(size + 0.09 * math.cos(turn), 0.02 + 0.09 * math.sin(turn)) for turn in (math.pi * step / 8 for step in range(9))], True)
    sheet(glass, [ring(size * math.cos(turn), 0.02 + 0.10 * math.sin(turn)) for turn in (math.pi / 2.0 * step / 6 * 0.999 for step in range(7))], True)


# A toy rocket, 6 m high, its feet at the origin
def make_rocket():
    body, nose, trim, engine, glass = Shape(), Shape(), Shape(), Shape(), Shape()
    hull = curve([(0.0, 6.0), (0.30, 5.72), (0.66, 5.05), (0.92, 4.10), (1.00, 3.10), (0.92, 2.00), (0.66, 1.05)], 8)
    rows = outline(hull)
    rows[0] = (0.0, rows[0][1], 0.0, 1.0, 0.0)
    seam = 17
    nose.turn(rows[:seam + 1])
    body.turn(rows[seam:])
    trim.turn(outline([(radius + 0.04 * math.sin(math.pi * at / 4), height) for at, (radius, height) in enumerate(hull[seam - 2:seam + 3])]))
    engine.turn(outline([(0.66, 1.08), (0.60, 1.00), (0.50, 0.90), (0.58, 0.72), (0.70, 0.55), (0.72, 0.50), (0.66, 0.50), (0.48, 0.75), (0.0, 0.85)]))
    for index in range(4):
        fin(nose, math.pi * (0.25 + 0.5 * index))
    for index in range(2):
        window(trim, glass, math.pi * (0.5 + index), 0.96, 3.55, 0.34)
    for name, shape in (("Body", body), ("Nose", nose), ("Trim", trim), ("Engine", engine), ("Glass", glass)):
        shape.write("Rocket" + name, OUTPUT)


# A round stone with a flat foot, about 1 m wide
def make_rock():
    shape, dice = Shape(), random.Random(5)
    bumps = [(unit([dice.gauss(0.0, 1.0) for _ in range(3)]), dice.uniform(0.04, 0.10)) for _ in range(9)]
    grid = []
    for row in range(13):
        tilt = math.pi * (row / 12 - 0.5)
        line = []
        for side in range(24):
            turn = -2.0 * math.pi * side / 24
            way = (math.cos(tilt) * math.cos(turn), math.sin(tilt), math.cos(tilt) * math.sin(turn))
            size = 0.5 + sum(height * math.exp(-4.0 * (1.0 - sum(a * b for a, b in zip(way, bump)))) for bump, height in bumps)
            line.append((way[0] * size, max(way[1] * size, -0.28), way[2] * size))
        grid.append(line)
    sheet(shape, grid, True)
    shape.write("Rock", OUTPUT)


# A flat stone ring with a round top, for the edge of a hole of 3 m
def make_rim():
    shape = Shape()

    def ring(radius, height):
        return [(radius * math.cos(-2.0 * math.pi * step / 48), height, radius * math.sin(-2.0 * math.pi * step / 48)) for step in range(48)]

    sheet(shape, [ring(3.2 + 0.4 * math.cos(turn), 0.12 * math.sin(turn)) for turn in (math.pi * step / 10 for step in range(11))], True)
    shape.write("Rim", OUTPUT)


if __name__ == "__main__":
    make_rocket()
    make_rock()
    make_rim()