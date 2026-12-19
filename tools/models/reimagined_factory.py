"""Shared industrial materials, service fittings and export path for the 3D production buildings.

Coordinates are local to the footprint in game pixels. +Y is north, +Z is up.
"""

import argparse
import math
import sys
from itertools import pairwise
from pathlib import Path

import bpy
from reimagined_industrial import Kit, export
from reimagined_sand import Sand

HOUSES = ("ATREIDES", "HARKONNEN", "ORDOS", "IMPERIAL", "MERCENARY")
FINISH = {
    # Ceramic cladding, lacquer, glass and the lighter insulation behind it.
    "porcelain": ("fff6df", 0.54, 0.08, "paint"),
    "ivory": ("f9ebce", 0.57, 0.08, "paint"),
    "bone": ("dfd0b6", 0.60, 0.12, "paint"),
    "chalk": ("fff9ed", 0.60, 0.06, "paint"),
    "ochre": ("ebbb72", 0.55, 0.16, "paint"),
    "sand": ("c6a579", 0.62, 0.10, "paint"),
    "earth": ("705948", 0.57, 0.19, "paint"),
    "enamel": ("eee9e1", 0.38, 0.20, "team"),
    "inlay": ("c4c6c6", 0.39, 0.26, "team"),
    "shade": ("8d9297", 0.48, 0.24, "team"),
    "panel": ("635e55", 0.59, 0.32, "steel"),
    "ash": ("857d73", 0.60, 0.27, "steel"),
    "quartz": ("a49b8b", 0.57, 0.27, "steel"),
    "smoke": ("736c63", 0.55, 0.25, "steel"),
    "gunmetal": ("5c5956", 0.55, 0.38, "steel"),
    "claret": ("743a2a", 0.57, 0.19, "paint"),
    "clay": ("995236", 0.56, 0.17, "paint"),
    "copper": ("c98450", 0.51, 0.49, "steel"),
    "brass": ("e8b866", 0.48, 0.44, "steel"),
    "gold": ("ffda81", 0.43, 0.45, "steel"),
    "bronze": ("a67848", 0.51, 0.40, "steel"),
    "tarnish": ("9c7d5e", 0.54, 0.34, "steel"),
    "iron": ("756b5e", 0.49, 0.41, "steel"),
    "steel": ("a49b8c", 0.43, 0.49, "steel"),
    "silver": ("b8ad96", 0.33, 0.71, "steel"),
    "boot": ("43392e", 0.64, 0.31, "track"),
    "rubber": ("272525", 0.67, 0.04, "rubber"),
    "gap": ("19191c", 0.77, 0.05, "dark"),
    "deep": ("10161c", 0.69, 0.04, "dark"),
    "glass": ("12333e", 0.17, 0.41, "glass", 0.08, "488098"),
    "slate": ("26323b", 0.29, 0.45, "glass", 0.03, "475469"),
    "aquamarine": ("184841", 0.21, 0.42, "glass", 0.09, "48c5bc"),
    "azure": ("183d6b", 0.24, 0.38, "glass", 0.04, "5185b4"),
    "wine": ("481c19", 0.25, 0.32, "glass", 0.06, "b03e25"),
    # Light at the source. Broad area illumination comes from the game's light anchors.
    "ice": ("a1e5ef", 0.20, 0.09, "glass", 0.82),
    "cool": ("518a9a", 0.23, 0.23, "glass", 0.51),
    "turquoise": ("51ddd5", 0.18, 0.16, "glass", 0.87),
    "strip": ("ffda93", 0.29, 0.11, "glass", 0.85),
    "sodium": ("ea883a", 0.29, 0.08, "glass", 0.68),
    "window": ("af642b", 0.32, 0.16, "glass", 0.57),
    "red": ("ee4021", 0.22, 0.09, "glass", 0.81),
    "safety": ("e39525", 0.56, 0.10, "paint"),
    "deck": ("7d6a53", 0.81, 0.10, "track"),
    "apron": ("cebb99", 0.81, 0.08, "track"),
    "paving": ("d4c6ad", 0.82, 0.06, "track"),
    "ebony": ("443221", 0.45, 0.34, "steel"),
    "olive": ("56563e", 0.53, 0.28, "paint"),
}


class Site(Kit):
    def __init__(self, house, kind, tint):
        super().__init__(f"{HOUSES[house]}_{kind}_FACTORY", FINISH, tint)
        self.house = house
        self.exposure = Sand(kind, house)
        self.base = self.part("base")
        self.main = self.part("main")
        self.sockets = []
        self.fans = 0

    def anchor(self, kind, xyz, size=1):
        name = "fx_" + kind + "_"
        number = sum(n.startswith(name) for n, _, _ in self.sockets)
        self.sockets.append((name + str(number), xyz, size))

    def build(self):
        super().build()
        for name, pos, size in self.sockets:
            self.marker(name, pos).scale = (size,) * 3
        bpy.context.view_layer.update()
        return self.root

    def fan(self, x, y, z, r, metal="iron", trim="steel", n=8):
        """One exposed impeller. The renderer turns the fan_* node with power and health."""
        b = self.main
        c = (x, y)
        b.disc("gap", c, r, z - 0.86, z + 0.11, n=24)
        b.lathe(
            [metal, trim, metal, "gap"],
            c,
            [
                (z - 0.5, r * 1.05),
                (z + 0.54, r * 1.04),
                (z + 0.72, r * 0.98),
                (z + 0.72, r * 0.91),
                (z + 0.52, r * 0.87),
                (z + 0.0, r * 0.87),
            ],
            n=24,
            loop=True,
        )
        s = self.part("fan_" + str(self.fans), (x, y, z + 0.38))
        self.fans += 1
        for i in range(n):
            angle = math.tau * i / n
            with s.pose((x, y, z + 0.38), rot=angle):
                x0 = r * 0.18
                finish = "steel" if i else "bone"
                blade = [
                    (x0, -0.09 * r),
                    (0.78 * r, -0.025 * r),
                    (0.84 * r, 0.13 * r),
                    (0.71 * r, 0.23 * r),
                    (x0, 0.08 * r),
                ]
                s.plate(finish, blade, lambda u, v: -0.28 * v - 0.04, lambda u, v: -0.28 * v + 0.09)
        s.disc(metal, c, 0.29 * r, z, z + 0.62, n=12, bevel=0.1)
        s.disc(trim, c, 0.165 * r, z + 0.60, z + 0.71, n=12)
        # A fixed guard projects a narrow shadow on the moving blades.
        for a in range(3):
            th = a * math.pi / 3
            dx, dy = r * 0.95 * math.cos(th), r * 0.95 * math.sin(th)
            for sign in (-1, 1):
                b.rod(metal, (x + sign * dx, y + sign * dy, z + 0.65), (x, y, z + 1.03), 0.085, n=5)
        b.disc(trim, c, 0.105 * r, z + 0.87, z + 1.14, n=8)

    def mast(self, x, y, z, height=8.5, wind=False):
        b = self.main
        top = z + height
        b.disc("iron", (x, y), 0.74, z - 0.72, z + 0.75, n=8, bevel=0.22)
        b.rod("silver", (x, y, z), (x, y, top), 0.265, 0.13)
        for h in (top - 2.4, top - 0.8):
            b.disc("gunmetal", (x, y), 0.29, h, h + 0.42, n=8)
        b.disc("red", (x, y), 0.32, top - 0.46, top + 0.13, n=8, bevel=0.09)
        self.anchor("beacon", (x, y, top), 0.44)
        if wind:
            vane = self.part("vane", (x, y, top - 1.44))
            with vane.pose((x, y, top - 1.44)):
                vane.box("steel", -1.32, 3.46, -0.09, 0.09, -0.12, 0.12)
                vane.plate(
                    "enamel", [(1.2, 0), (3.3, -0.76), (3.9, -0.76), (3.9, 0.88), (3.35, 0.88)], -0.12, 0.12, "y"
                )
                vane.box("chalk", 3.15, 3.46, -0.14, 0.14, -0.68, 0.69)
            h = top - 3.85
            b.rod("steel", (x, y, h), (x + 2.25, y, h), 0.105)
            cup = self.part("anemometer", (x + 2.25, y, h + 0.5))
            cup.disc("iron", (x + 2.25, y), 0.2, h - 0.3, h + 0.86, n=8)
            for j in range(3):
                with cup.pose((x + 2.25, y, h + 0.5), rot=j * math.tau / 3):
                    cup.rod("steel", (0, 0, 0), (1.24, 0, 0), 0.075, n=5)
                    cup.lathe("silver", (1.24, 0), [(-0.31, 0.13), (-0.18, 0.29), (0.23, 0.37)], "y", 7)

    def flue(self, x, y, top, radius, foot=0, finish="ivory", accent="bronze"):
        b, c, r = self.main, (x, y), radius
        b.lathe(
            ["boot", "iron", finish, finish, "ash", accent, "iron"],
            c,
            [
                (foot, 1.17 * r),
                (foot + 1, 1.17 * r),
                (foot + 1.6, r),
                (top - 3.4, r * 0.86),
                (top - 2.9, r * 0.94),
                (top - 1.65, r * 0.94),
                (top - 1.25, r),
                (top - 1, r),
            ],
            n=18,
        )
        b.lathe(
            [finish, "silver", finish, "iron", "panel"],
            c,
            [
                (top - 1.3, r),
                (top - 0.23, r),
                (top, 0.95 * r),
                (top, 0.74 * r),
                (top - 0.25, 0.7 * r),
                (top - 1.3, 0.7 * r),
            ],
            n=20,
            loop=True,
        )
        b.disc("deep", c, 0.77 * r, top - 1.16, top - 0.96, n=18)
        self.anchor("flue", (x, y, top + 0.06), 0.88)

    def tube(self, mat, points, radius, joints="iron", n=8):
        for i, (a, b) in enumerate(pairwise(points)):
            self.main.rod(mat, a, b, radius, n=n)
            if joints:
                dist = math.dist(a, b)
                for k, t in enumerate((0.1, 0.9)):
                    if k == 1 and i < len(points) - 2:
                        continue
                    d = min(0.22, radius * 0.55 / dist)
                    ends = [tuple(u + (v - u) * f for u, v in zip(a, b)) for f in (t - d, t + d)]
                    self.main.rod(joints, *ends, radius * 1.25, n=n)


def louvres(b, x, y, z, w, h, n, trim="steel", roof=False):
    """Sunshade louvers on a south-facing wall or cooler on a roof."""
    with b.pose((x, y, z), rot=-math.pi / 2 if roof else 0, axis="X"):
        b.box("gap", -w / 2, w / 2, -0.15, 0, -h / 2, h / 2, 0.06)
        for i in range(n):
            with b.pose((0, -0.19, h / 2 - h * (i + 0.5) / n), rot=0.37, axis="X"):
                b.box(trim, -0.47 * w, 0.47 * w, -0.18, 0.13, -0.27 * h / n, 0.27 * h / n)


def digits(b, label, x, y, z, unit=0.48, mat="chalk"):
    """Small stencilled maintenance markings in the local XZ plane."""
    strokes = {
        "0": "abcedf",
        "1": "bc",
        "2": "abdeg",
        "3": "abcdg",
        "4": "bcfg",
        "5": "acdfg",
        "6": "acdefg",
        "7": "abc",
        "8": "abcdefg",
        "9": "abcdfg",
    }
    bars = {
        "a": (0, 2, 1, 0),
        "b": (1, 1, 0, 1),
        "c": (1, -1, 0, 1),
        "d": (0, -2, 1, 0),
        "e": (-1, -1, 0, 1),
        "f": (-1, 1, 0, 1),
        "g": (0, 0, 1, 0),
    }
    for index, c in enumerate(label):
        for key in strokes[c]:
            u, v, w, h = bars[key]
            xx = x + (u + 3.4 * (index - 0.5 * (len(label) - 1))) * unit
            zz = z + v * unit
            b.box(
                mat,
                xx - (w + 0.19) * unit,
                xx + (w + 0.19) * unit,
                y - 0.045,
                y,
                zz - (h + 0.19) * unit,
                zz + (h + 0.19) * unit,
            )


def run(design, heavy=False, lod_ratios=None):
    parser = argparse.ArgumentParser(description="Generate a Reimagined 3D production building and its distant mesh.")
    parser.add_argument("--out", type=Path, required=True, help="staging pack root")
    parser.add_argument("--house", type=str.upper, choices=HOUSES if heavy else HOUSES[:3], default="ATREIDES")
    parser.add_argument("--work", type=Path, help="atlas scratch directory")
    parser.add_argument("--bake-size", type=int, default=2048)
    parser.add_argument("--samples", type=int, default=48)
    parser.add_argument("--lod", type=float, help="Override the house-specific reduction ratio for the main mesh.")
    args = parser.parse_args(sys.argv[sys.argv.index("--") + 1 :] if "--" in sys.argv else [])
    # Leave up to 12k (light) or 15k (heavy) triangles at the distant level.
    if args.lod is None:
        ratios = (0.236, 0.226, 0.203, 0.215, 0.199) if heavy else (0.30, 0.30, 0.285)
        args.lod = (lod_ratios or ratios)[HOUSES.index(args.house)]
    if not 0 < args.lod < 1 or args.bake_size < 256 or args.samples < 1:
        parser.error("Use a positive sample count, atlas size >= 256 and a LOD ratio between 0 and 1.")
    bpy.ops.wm.read_factory_settings(use_empty=True)
    kit = design(HOUSES.index(args.house))
    work = (args.work or Path(bpy.app.tempdir)) / kit.key
    out = args.out / "models/building"
    out.mkdir(parents=True, exist_ok=True)
    # Decimation on the thin layered apron can invert its panels and collapse
    # the round pad. Keep that small mesh and the simpler moving parts intact.
    whole = 1 + len(kit.objs["base"].data.loop_triangles) if heavy else 0
    export(kit, out, work, args.bake_size, args.samples, args.lod, scale=1.65, dust=0.86, whole=whole)
