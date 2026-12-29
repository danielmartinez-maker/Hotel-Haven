"""The modelling kit: chunky blocks, eight-sided posts and low-poly blobs.

Models are plain data here, so they can be tested without Blender. Metres,
Z up, the front of everything faces -Y and it stands on z = 0.
"""
from __future__ import annotations

import math
from dataclasses import dataclass, field

import numpy as np

# name: (sRGB colour, alpha, metallic, roughness)
PALETTE = {key: (value, 1.0, 0.0, 0.75) for key, value in {
    'white': 'FBF6EA', 'cream': 'F1E4CB', 'linen': 'E9DDC6', 'sand': 'DCC7A0', 'stone': 'CFC6B4',
    'concrete': 'A9A79F', 'oak': 'DDA76C', 'wood': 'B97A48', 'walnut': '80502F', 'dark': '4D3329',
    'teal': '1F8A80', 'mint': '94D4C2', 'navy': '2F4C78', 'blue': '4F8FD0', 'sky': 'A9D4EA',
    'coral': 'EC6B52', 'red': 'CF4536', 'burgundy': '8E3143', 'mustard': 'F0B33C', 'orange': 'EE8A3A',
    'green': '6BAF57', 'leaf': '4A9150', 'forest': '2F6B45', 'olive': '8A9150', 'pink': 'F2A5B1',
    'lilac': 'AA9ADB', 'purple': '6F569E', 'grey': '9AA5AC', 'slate': '66737D', 'charcoal': '3C4750',
    'black': '272D34', 'brick': 'C66C50', 'terracotta': 'D57F55', 'screen': '234B63', 'soil': '5B4032',
    'skin1': 'F8D0B0', 'skin2': 'E8B188', 'skin3': 'C98B63', 'skin4': '935F43', 'skin5': '66412F',
    'hair1': '2B2322', 'hair2': '6A4029', 'hair3': 'E3B254', 'hair4': 'B4522C', 'hair5': 'D6D3CC',
}.items()}
PALETTE.update({
    'steel': ('C3CED4', 1.0, 0.35, 0.40), 'gold': ('E8B24C', 1.0, 0.35, 0.38),
    'glass': ('A6DAE6', 0.45, 0.0, 0.10), 'mirror': ('CFE9F0', 1.0, 0.30, 0.12),
    'water': ('5BBBDA', 1.0, 0.0, 0.15), 'glow': ('FFE9A6', 1.0, 0.0, 0.50),
})


@dataclass
class Part:
    name: str
    vertices: np.ndarray
    faces: list
    color: str
    soft: float = 0.0       # width of the live bevel, 0 for none
    smooth: bool = False    # round shading, for blobs
    origin: tuple = (0.0, 0.0, 0.0)
    parent: str | None = None


def rotation(degrees) -> np.ndarray:
    x, y, z = (math.radians(a) for a in degrees)
    rx = np.array([[1, 0, 0], [0, math.cos(x), -math.sin(x)], [0, math.sin(x), math.cos(x)]])
    ry = np.array([[math.cos(y), 0, math.sin(y)], [0, 1, 0], [-math.sin(y), 0, math.cos(y)]])
    rz = np.array([[math.cos(z), -math.sin(z), 0], [math.sin(z), math.cos(z), 0], [0, 0, 1]])
    return rz @ ry @ rx


# detail: (sides, rings) of a blob
BLOBS = {0: (5, 3), 1: (8, 5), 2: (14, 8)}


def ball(detail: int):
    """A unit ball of triangles and quads with its poles on Z."""
    sides, rings = BLOBS[detail]
    points = [(0.0, 0.0, -1.0)]
    for r in range(1, rings):
        z, reach = -math.cos(math.pi * r / rings), math.sin(math.pi * r / rings)
        points += [(math.cos(a) * reach, math.sin(a) * reach, z)
                   for a in (2 * math.pi * (i + r % 2 / 2) / sides for i in range(sides))]
    points.append((0.0, 0.0, 1.0))

    def at(r, i):
        return 1 + (r - 1) * sides + i % sides

    faces = [(0, at(1, i + 1), at(1, i)) for i in range(sides)]
    faces += [(at(rings - 1, i), at(rings - 1, i + 1), len(points) - 1) for i in range(sides)]
    for r in range(1, rings - 1):
        # Every other ring is turned half a step, so the sides are triangles.
        k = r % 2
        for i in range(sides):
            low, upper = (at(r, i), at(r, i + 1)), (at(r + 1, i + k), at(r + 1, i + k + 1))
            faces += [(low[0], low[1], upper[0]), (low[1], upper[1], upper[0])]
    return np.array(points), faces


BOX_FACES = [(0, 3, 2, 1), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)]


@dataclass
class Model:
    parts: list = field(default_factory=list)
    soft: float = 0.022

    def _name(self, name: str) -> str:
        used = {p.name for p in self.parts}
        if name not in used:
            return name
        number = 2
        while f'{name}_{number}' in used:
            number += 1
        return f'{name}_{number}'

    def _add(self, name, points, faces, color, at, rot, soft, smooth=False, pivot=None, parent=None):
        if color not in PALETTE:
            raise KeyError(f'{name}: no colour called {color}')
        if rot is not None:
            points = points @ rotation(rot).T
        points = points + np.array(at, float)
        thinnest = float(np.min(np.ptp(points, axis=0)))
        width = 0.0 if smooth else min(self.soft if soft is None else soft, thinnest * 0.28)
        part = Part(self._name(name), points, faces, color,
                    width if width >= 0.0015 else 0.0, smooth, pivot or (0.0, 0.0, 0.0), parent)
        self.parts.append(part)
        return part.name

    def box(self, name, x, y, z, w, d, h, color, top=1.0, rot=None, soft=None, pivot=None, parent=None):
        """A block standing on z; top scales the upper face, rot turns it about its centre."""
        tx, ty = top if isinstance(top, tuple) else (top, top)
        a, b, c = w / 2, d / 2, h / 2
        points = np.array([(-a, -b, -c), (a, -b, -c), (a, b, -c), (-a, b, -c),
                           (-a * tx, -b * ty, c), (a * tx, -b * ty, c), (a * tx, b * ty, c), (-a * tx, b * ty, c)])
        return self._add(name, points, BOX_FACES, color, (x, y, z + c), rot, soft, pivot=pivot, parent=parent)

    def post(self, name, x, y, z, r, h, color, top=1.0, sides=8, axis='z', rot=None, soft=None, pivot=None,
             parent=None):
        """An eight-sided post; axis x or y lays it down, centred on z."""
        angles = [(i + 0.5) * 2 * math.pi / sides for i in range(sides)]
        ring = [(math.cos(a) * r, math.sin(a) * r) for a in angles]
        points = np.array([(p, q, -h / 2) for p, q in ring] + [(p * top, q * top, h / 2) for p, q in ring])
        faces = [tuple(reversed(range(sides))), tuple(range(sides, sides * 2))]
        faces += [(i, (i + 1) % sides, sides + (i + 1) % sides, sides + i) for i in range(sides)]
        at = (x, y, z + h / 2)
        if axis != 'z':
            points = points @ rotation((0, 90, 0) if axis == 'x' else (-90, 0, 0)).T
            at = (x, y, z)
        return self._add(name, points, faces, color, at, rot, soft, pivot=pivot, parent=parent)

    def blob(self, name, x, y, z, rx, ry, rz, color, detail=1, pear=0.0, rot=None, square=1.0, parent=None):
        """A low-poly blob centred on z. pear widens the bottom, square < 1 makes it boxier."""
        points, faces = ball(detail)
        if square != 1.0:
            points = np.sign(points) * np.abs(points) ** square
        points = points * (1 - pear * points[:, 2:3] * np.array([1, 1, 0]))
        return self._add(name, points * (rx, ry, rz), faces, color, (x, y, z), rot, 0, True, parent=parent)

    def wedge(self, name, x, y, w, d, low, high, color):
        """A slope standing on the floor, low at the front and high at the back."""
        a, b = w / 2, d / 2
        points = np.array([(-a, -b, 0), (a, -b, 0), (a, b, 0), (-a, b, 0),
                           (-a, -b, low), (a, -b, low), (a, b, high), (-a, b, high)], float)
        return self._add(name, points, BOX_FACES, color, (x, y, 0), None, None)

    def legs(self, w, d, h, t, color, name='Leg', inset=0.04, top=1.0):
        for i, (sx, sy) in enumerate(((-1, -1), (1, -1), (-1, 1), (1, 1))):
            self.box(f'{name}_{i}', sx * (w / 2 - inset - t / 2), sy * (d / 2 - inset - t / 2), 0,
                     t, t, h, color, top=top)

    def wheels(self, w, d, r=0.07, color='charcoal', x=0.0, y=0.0):
        for i, (sx, sy) in enumerate(((-1, -1), (1, -1), (-1, 1), (1, 1))):
            at = (x + sx * w / 2, y + sy * d / 2, r)
            self.post(f'MOV_Wheel_{i}', *at, r, 0.05, color, axis='x', pivot=at)

    def finish(self):
        """Stand the model on the floor and keep touching faces apart."""
        for i, p in enumerate(self.parts):
            # Two faces on one plane flicker, so later parts sit a hair proud.
            low, high = p.vertices.min(axis=0), p.vertices.max(axis=0)
            middle, half = (low + high) / 2, np.maximum((high - low) / 2, 1e-4)
            p.vertices = middle + (p.vertices - middle) * (1 + 0.0002 * (i % 24) / half)
        return self.settle()

    def settle(self):
        """Move everything so the lowest point is on the floor."""
        low = min(p.vertices[:, 2].min() for p in self.parts)
        for p in self.parts:
            p.vertices = p.vertices - (0, 0, low)
            if any(p.origin):
                p.origin = (p.origin[0], p.origin[1], p.origin[2] - low)
        return self

    def bounds(self):
        points = np.vstack([p.vertices for p in self.parts])
        return points.min(axis=0), points.max(axis=0)
