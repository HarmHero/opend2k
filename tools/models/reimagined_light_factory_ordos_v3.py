"""Reimagined Ordos light factory, redesign v3 - a new model scripted from scratch on the wind trap recipe
(docs/3d-models.md "Wind trap redesigns", "Refinery redesign v2"), read from the original sprite (owner 2026-12-18:
"investigate the original sprite and build the new 3D model ... comparison 90% at least, not so polished but
weathered, texture as detailed as the original"). The round-2 model (ordos_light_factory.py: a west-east canopy with
vertical hoops and a shed-like look, silhouette IoU 0.81) is replaced; nothing of it is reused.

How the original was read (the composite the game draws, 12x and 20x, column profiles; the numbers were then fitted
to the silhouette with a height-field proxy through the game camera, IoU 0.907 before any Blender work):

  * ONE big organic SHELL shaped like a leaf lying on the sand: its straight south-east edge is an EAVE about 9 px
    high over an open side (the hangar the vehicles leave through, dark floor and bronze struts under it: the base
    frame), running along 35 degrees from the tail tip in the east to about x -22; west of that the west span's eave
    lies 20 px further south (y -13), the step between the two spans is where the cabin stands; from the eave the
    roof RISES to the north-west to a raised rolled RIM (the bright gold "lip" of the sprite), highest (22 px) at the
    cabin and falling to a low blunt nose in the west and to a pointed tail in the east. Its RIBS run ALONG the
    shell (35 degrees, the sprite's diagonal gold crests with dark grooves), not across it;
  * the CABIN across the shell at -55 degrees (perpendicular to the ribs): a level roof at 21.5 px with pale cream
    skylights along its ridge, house-colour dashes along its south-west foot, lit amber panels on its south-east end
    wall, a mast on its roof;
  * the bright yellow CHUTE: a slide out of a mouth low on the west span's flank, due south to a rounded tongue at the
    ground in the front row (the base frame's yellow triangle);
  * four house-colour plates stepping down the west span's south-west edge (the ends of four of the ribs), brass
    BULBS on posts and a boiler with a flue at the west end, teal glass orbs at the chute's foot and beside the
    cabin, an orange sandstone KNOLL at the north-east corner.

The two roof spans either side of the cabin are the "two crowns" of the owner's light factory brief; the channel
between them is the cabin.

What is modelled (everything in ORIGINAL SPRITE PIXELS: 1 px = 1/32 tile; x east, y north of the footprint centre,
z up; nothing is copied from the original art):
  * the shell: a dark bronze CORE (a closed loft: eave, roof, rim roll, back wall, the hangar's ceiling and back
    wall) under RIB plates with real joints - chamfered strips 2.8 px wide at a 4.5 px pitch, segmented into plates
    of 9-14 px, amber near the eave shading to brown near the rim (five tones), gold at the nose - with two bolted
    transverse flanges, a polished gold rolled rim, a riveted bronze eave fascia, a plinth round the nose, a ladder
    and vents on the back;
  * the hangar: a dark floor (node `base`, under units in 2D) with an apron and teal edge studs, six bronze struts
    with foot plates and capitals, a lit ceiling strip (node `glow`, real emission), a welding frame, racks and drums
    at the back wall (the fx_weld_* points sit at the frame); the bay is kept clear for the vehicles (check_plan);
  * the cabin: brass walls with seams, a service door with a lamp, the number 02, the skylights (pale lit glass),
    house dashes and plates, amber panels, a weather mast (vane, anemometer, beacon: Building life) and an extractor
    (fan_0) on the roof;
  * the chute: a signal-yellow slide with gold rails and treads out of a gold-collared mouth, levelling out at the
    ground (its run-out stays below 1.6 px on the walkable front row);
  * the west machinery: a boiler drum with gold hoops and a flue (soot, fx_smoke_0), two accumulators, two onion
    bulbs on posts, pipes with flanges, a hand wheel and a gauge on a stone plinth; the orbs; the knoll; a lamp post;
  * materials and weathering: building_common's surface pass in the Ordos dress of the v2 buildings
    (factory_v2_common.STYLES: brass kind, verdigris, teal, warm dust) at WEATHERING 2.0 / MOTTLE 2.0 (between the
    refinery's 1.6 / 1.8 and the barracks' 3.0), plus this shell's own streaks (leaf_streaks: tarnish on the ribs'
    upslope edges, dirt and sand in the grooves) and the yard's floor grit and tyre grime on the exit path.

The plan stays inside the 3 x 3 cells (x, y within +-48 px), so fitToFootprint does not move it (FIT_S = 0): the
walkable front row is y < -16, the vehicle spawns on cell (1, 0) and leaves over cell (2, 1) under the east eave.

    blender -b --factory-startup --python tools/models/reimagined_light_factory_ordos_v3.py -- --out DIR [--work DIR]
        [--no-bake] [--bake-size 2048] [--lod 0.36] [--weathering 2.0] [--mottle 2.0] [--preview DIR]
        [--turntable DIR --samples 24] [--tris]
    review sheets: tools/models/wind_trap_check/shots_ordos_light_factory.sh WORK OUT
    install (only once the owner has approved a round):
        tools/models/wind_trap_check/install.sh DIR artpacks/models-reimagined ORDOS_LIGHT_FACTORY
"""
import math
import os
import random
import sys

import bmesh
import bpy
import numpy as np
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import building_common as BC  # noqa: E402  (first: the fittings' palette, the surface pass, build / run)
import factory_v2_common as FC  # noqa: E402  (the Ordos v2 dress, the floor stains)
import ho_common as HC  # noqa: E402  (fans, masts, barrels, crates, lamp posts)
import heavy_factory_kit as HF  # noqa: E402  (glow_material)

K, PX = BC.K, BC.PX
V2, V3 = BC.V2, BC.V3
beam, tube, obox, polar = BC.beam, BC.tube, BC.obox, BC.polar
new_obj, rings_solid, unit = BC.new_obj, BC.rings_solid, BC.unit
log = BC.log

KEY = "ORDOS_LIGHT_FACTORY"
FIT_S = 0.0                          # the plan stays inside the cells: Graphics: 3D shows it where it is authored
PLAIN = "--no-bake" in sys.argv or "--preview" in sys.argv
# --damaged: the DAMAGED variant (the game swaps it in below half health, docs/3d-models.md "Damaged models"): the same
# nodes, origins and effect points - courses torn off the roof over black burns, soot round them and up the cabin's
# end, the cabin's first skylight and the amber panels dead, a rail of the slide flattened and treads gone, a brace
# missing, one ceiling strip dark, a bulb and the relief bulb gone, debris on the apron, the chute-foot lamp broken (its
# effect point kept, tiny). Written beside the intact model as KEY_damaged.glb / KEY_damaged_lod1.glb (run_damaged).
DAMAGED = "--damaged" in sys.argv
if DAMAGED:
    sys.argv.remove("--damaged")
DAMAGE_SKIP = {(3, 1), (4, 1), (8, 0), (9, 0), (11, 2)}            # (rib row, course) torn off
SCORCH = []                                                        # [((x, y, z), r)] px: filled by the builders

# ------------------------------------------------------------------------------------------------
# The layout (the fitted proxy's numbers; tools/models/wind_trap_check/ordos_light_factory_iou.py measures the result)

ANG = 35.0                           # the shell's axis: the ribs and the east eave run along it
UX, UY = unit(ANG)                   # along the axis (to the north-east)
NX, NY = -UY, UX                     # across it (to the north-west)
# the eave (the open side's edge) west -> east; z over it (x <= Z_E_X1), tapering to Z_E_TIP at the tip
EAVE = ((-22.0, -12.0), (-8.0, -13.5), (-4.5, -12.5), (-3.5, -3.0), (0.0, 5.0), (12.0, 9.0), (24.0, 18.0), (32.0, 25.5), (38.0, 31.5), (44.0, 33.5))
# the floor's front edge south of the eave (an apron on the west span and in front of the cabin, a short one at the exit)
APRON = ((-60.0, 4.6), (-4.6, 4.6), (-4.4, 1.0), (-0.2, 1.0), (0.0, 4.0), (9.0, 4.0), (12.0, 1.0), (27.0, 1.0), (31.0, 6.0), (33.5, 6.0))
Z_E, Z_E_X1, Z_E_X2, Z_E_TIP = 9.0, 28.0, 38.0, 1.2
# the rim (x, y, z) west end -> tail tip
RIM = ((-46.5, 21.0, 1.8), (-44.0, 24.0, 2.8), (-38.0, 27.5, 7.7), (-33.0, 28.5, 10.2), (-29.0, 30.0, 11.2), (-26.5, 33.0, 14.2),
       (-24.0, 36.0, 19.5), (-21.0, 38.0, 19.2), (-18.0, 39.0, 19.8), (-14.0, 40.5, 21.0), (-10.0, 41.0, 21.2), (0.0, 41.0, 21.2),
       (8.0, 42.0, 18.5), (12.0, 39.0, 14.0), (18.0, 39.5, 11.5), (26.0, 39.5, 11.8), (30.0, 38.5, 8.5), (33.0, 37.5, 5.5),
       (36.0, 36.0, 2.5), (40.0, 35.0, 1.5), (44.5, 34.5, 0.8))
# the nose: the foot from the eave's west end round to the rim's west end
WEST = ((-22.0, -14.0), (-28.0, -5.0), (-34.0, -3.0), (-36.0, 0.0), (-38.0, 7.0), (-40.0, 11.0), (-44.0, 16.0), (-47.5, 21.0))
RISE = 0.8                           # the cross-section: z = z_e + (z_r - z_e) sin(q pi/2) ** RISE
TH = 1.6                             # the shell's thickness (the hangar's ceiling is the roof minus this)
DEPTH = 18.0                         # the hangar's depth behind the eave (x -22 .. 30; closes towards the tail)
CAB_A, CAB_B, CAB_HW, CAB_Z = (-6.5, 36.5), (10.0, 17.0), 5.8, 21.0     # the cabin's ridge, half width, roof
MAST = (4.0, 25.0, 40.0)             # on the cabin roof: x, y, top z
CHUTE = dict(x0=-26.0, x1=-25.0, tip=-21.0, eave=-12.5, top=-8.0, z_tip=0.35, z_eave=9.6, z_top=11.2, hw0=7.0, hw1=5.2, taper=-16.3)
RIB_PITCH, RIB_HW, RIB_S0 = 4.5, 1.55, -11.0     # the ribs: pitch, half width, the first rib's s (across the axis)
FLANGES = (-14.0, 31.0)              # transverse bolted flanges at these t (along the axis)
STRUTS = ((14.5, 6.5, 4.4), (21.0, 7.0, 4.4), (25.0, 8.5, 5.5), (33.0, 7.5, 4.4), (-17.0, 1.0, 0.0), (-9.0, 1.0, 0.0))   # (x, how far south of the eave, bollard height): east = braces on stone bollards, west = slim posts
KNOLL = (41.0, 43.5)                 # the sandstone knoll's centre
TANK = ((-42.0, 29.0, 22.5), (-28.0, 29.0, 22.5), 3.3)     # the west machinery: a horizontal boiler on two posts (ends, radius)
BULBS = (((-36.0, 24.5), 16.0, 3.2, 6.5), ((-43.5, 21.5), 12.0, 2.9, 5.8))   # (x, y), bottom z, r, h: onion bulbs on posts
ORB_W, ORB_E = ((-6.5, -10.0), 6.0, 2.8), ((11.0, 17.0), 18.0, 2.5)          # glass orbs: (x, y), centre z, r
INLAYS = ((-37.5, 25.0), (-33.5, 20.0), (-29.5, 15.5), (-25.5, 10.5))        # the house plates on the west span (x, v = y + z)
EXIT_PATH = ((0.0, 32.0), (32.0, 0.0))                                      # spawn cell (1, 0) -> exit cell (2, 1)

NODES = dict(
    main="everything that does not move",
    base="the hangar floor, the apron with its studs, the struts' foot plates (2D: drawn under units)",
    glow="the hangar's ceiling light strips (not baked: real emission)",
    fan_0="the extractor fan on the cabin roof (vertical axis)",
    vane="the wind vane on the cabin's weather mast",
    anemometer="its cup anemometer",
)
ANCHOR_DOC = dict(
    fx_weld_0="welding frame at the back of the east bay (the working flashes, render/weld_fx.hpp)",
    fx_weld_1="second welding point, east bay", fx_weld_2="third welding point, east bay", fx_weld_3="welding point, west bay",
    fx_light_0="the lamp over the cabin's service door", fx_light_1="the lamp post at the chute's foot",
    fx_light_2="the lamp post at the east end of the apron",
    fx_vent_0="the cabin roof's extractor", fx_beacon_0="the red beacon on the mast",
    fx_smoke_0="the open top of the boiler's flue (the west machinery)",
)

# ------------------------------------------------------------------------------------------------
# Palette (sRGB; (metallic, roughness, kind)): this building's own materials; the fittings are factory_v2_common's
# Ordos dress (door, door_fr, rail, o_tip, o_pale, o_plinth, o_kiosk, barrel, crate, grating, concrete, ...)

COL = dict(
    lf_core=(0.110, 0.068, 0.034),      # the dark bronze core: grooves, underside, back wall, hangar
    lf_core_dk=(0.075, 0.048, 0.026),
    lf_rib_a=(0.900, 0.600, 0.220),     # the rib courses: amber gold near the eave ...
    lf_rib_b=(0.740, 0.460, 0.175),
    lf_rib_c=(0.560, 0.340, 0.135),
    lf_rib_d=(0.340, 0.200, 0.085),
    lf_rib_e=(0.240, 0.140, 0.062),     # ... to dark brown bronze near the rim (the sprite: dark courses, gold crests)
    lf_rib_x=(0.520, 0.380, 0.220),     # a replaced course now and then: paler, duller
    lf_gold=(1.000, 0.760, 0.300),      # polished gold: the rim, bulbs, rails, trim
    lf_gold_dk=(0.720, 0.500, 0.190),   # the nose plates, flanges
    lf_bronze=(0.480, 0.310, 0.145),    # bronze: struts, machinery, pipes
    lf_bronze_dk=(0.260, 0.165, 0.080),
    lf_wall=(0.700, 0.460, 0.190),      # the cabin's brass walls
    lf_wall_dk=(0.550, 0.360, 0.150),
    lf_sky=(0.960, 0.900, 0.700),       # the skylights: pale cream glass (lit)
    lf_amber=(0.950, 0.560, 0.160),     # the amber panels on the cabin's end wall (lit)
    lf_chute=(1.000, 0.830, 0.180),     # the slide: signal yellow paint
    lf_chute_dk=(0.760, 0.580, 0.160),  # its treads
    lf_floor=(0.165, 0.180, 0.210),     # the hangar floor, the apron: dark grey-blue stone
    lf_floor_dk=(0.105, 0.115, 0.140),
    lf_orb=(0.020, 0.090, 0.085),       # the teal-black glass orbs
    lf_rock=(0.780, 0.470, 0.230),      # the orange sandstone knoll
    lf_rock_dk=(0.520, 0.300, 0.150),
    lf_plinth=(0.330, 0.245, 0.150),    # the stone plinth under the machinery and round the nose
    lf_burnt=(0.060, 0.050, 0.045),     # the damaged variant: the black burn where courses are gone
    lf_sky_dead=(0.300, 0.280, 0.240),  # the damaged variant: a dead skylight / panel
    lf_amber_dead=(0.280, 0.200, 0.140),
)
SPEC = dict(
    lf_core=(0.50, 0.62, "steel"), lf_core_dk=(0.45, 0.70, "steel"),
    lf_rib_a=(0.68, 0.26, "steel"), lf_rib_b=(0.68, 0.28, "steel"), lf_rib_c=(0.68, 0.31, "steel"), lf_rib_d=(0.66, 0.34, "steel"),
    lf_rib_e=(0.64, 0.38, "steel"), lf_rib_x=(0.40, 0.50, "steel"),
    lf_gold=(0.85, 0.24, "steel"), lf_gold_dk=(0.55, 0.38, "steel"), lf_bronze=(0.60, 0.42, "steel"), lf_bronze_dk=(0.50, 0.52, "steel"),
    lf_wall=(0.25, 0.46, "paint"), lf_wall_dk=(0.25, 0.52, "paint"),
    lf_sky=(0.0, 0.12, "glass"), lf_amber=(0.0, 0.14, "glass"),
    lf_chute=(0.0, 0.50, "paint"), lf_chute_dk=(0.0, 0.60, "paint"),
    lf_floor=(0.0, 0.85, "paint"), lf_floor_dk=(0.0, 0.90, "paint"),
    lf_orb=(0.3, 0.10, "glass"), lf_rock=(0.0, 0.88, "paint"), lf_rock_dk=(0.0, 0.92, "paint"), lf_plinth=(0.0, 0.85, "paint"),
    lf_burnt=(0.0, 0.95, "dark"), lf_sky_dead=(0.0, 0.5, "glass"), lf_amber_dead=(0.0, 0.5, "glass"),
)
RIB_TONES = ("lf_rib_a", "lf_rib_b", "lf_rib_c", "lf_rib_d", "lf_rib_e")
# the surface pass sees the ribs, walls and gold as brass (polished worn edges, verdigris streaks), the floor and the
# rock as their own kinds (little dust film on the yellow: it stays signal yellow)
KIND = dict({m: "brass" for m in RIB_TONES + ("lf_rib_x", "lf_wall", "lf_wall_dk", "lf_gold_dk")}, lf_gold="brass", lf_core="groove",
            lf_chute="yellow", lf_chute_dk="yellow", lf_floor="stone", lf_floor_dk="stone", lf_rock="stone", lf_rock_dk="stone",
            lf_plinth="stone")
# (the brass row: less dust film, top dust and sand than the Ordos yard's - the sprite's courses stay dark bronze with
# gold crests; the grooves ("groove": the core between the courses) take no film, sand and grime through leaf_streaks)
#            mottle film  soft  cavity wear chips grime streak dust  sand
WEAR = dict(brass=(0.050, 0.08, 0.34, 0.60, 0.50, 0.04, 0.26, 0.22, 0.08, 0.18),
            groove=(0.040, 0.00, 0.12, 0.45, 0.10, 0.00, 0.10, 0.05, 0.06, 0.15),
            yellow=(0.060, 0.08, 0.34, 0.60, 0.35, 0.20, 0.20, 0.16, 0.08, 0.30),
            stone=(0.090, 0.30, 0.36, 0.60, 0.20, 0.10, 0.30, 0.20, 0.30, 0.50))
#              blotch run-off low  soot  rust  recess sand
GRIME_W = dict(brass=(0.70, 0.50, 0.45, 0.80, 0.60, 0.15), groove=(0.25, 0.45, 0.30, 0.50, 0.35, 0.60),
               yellow=(0.50, 0.35, 0.40, 0.50, 0.00, 0.20), stone=(0.80, 0.40, 0.60, 0.70, 0.00, 0.50))
EMIT = dict(lf_sky=(0.36, 0.31, 0.19), lf_amber=(0.60, 0.24, 0.05))
UV_SCALE = dict(lf_core=0.45, lf_core_dk=0.3, lf_floor=0.6, lf_floor_dk=0.4, lf_orb=0.4, lf_sky=0.8, lf_amber=0.7, lf_rock=0.7, lf_rock_dk=0.5)
MAT_GRIME = dict(lf_gold=0.45, lf_chute=0.35, lf_chute_dk=0.35, lf_sky=0.3, lf_amber=0.3)
DETAIL = dict(FC.DETAIL, dent=0.28, wear=0.55)                       # more surface wear in the bake's normal / roughness maps


# ------------------------------------------------------------------------------------------------
# The shell's geometry: a height field over the leaf, in the axis frame for the ribs


def xy_of(t, s):
    return (t * UX + s * NX, t * UY + s * NY)


def ts_of(x, y):
    return (x * UX + y * UY, x * NX + y * NY)


class Leaf:
    """The roof surface: for every x the eave y_e / z_e and the rim y_r / z_r, the section between them.
    Shell coordinates for building_common.plate / bolt / stencil: t along the axis (px), ang = s across it (px),
    D = 1 px per unit of t."""
    D = 1.0

    def __init__(self):
        e, r, w = np.array(EAVE), np.array(RIM), np.array(WEST)
        self.xw, self.xt, self.xe0 = float(w[-1, 0]), float(e[-1, 0]), float(e[0, 0])
        self.e, self.r, self.w = e, r, w[::-1]

    def edges(self, x):
        """-> (y_e, y_r, z_e, z_r, depth) at x."""
        x = float(x)
        if x >= self.xe0:
            ye = float(np.interp(x, self.e[:, 0], self.e[:, 1]))
            ze = Z_E if x <= Z_E_X1 else Z_E + (Z_E_TIP - Z_E) * min(1.0, (x - Z_E_X1) / (Z_E_X2 - Z_E_X1))
        else:
            ye = float(np.interp(x, self.w[:, 0], self.w[:, 1]))
            ze = float(np.interp(x, (self.xw, self.xe0), (1.0, Z_E)))
        yr = float(np.interp(x, self.r[:, 0], self.r[:, 1]))
        zr = float(np.interp(x, self.r[:, 0], self.r[:, 2]))
        depth = 0.0 if x < self.xe0 else (DEPTH if x <= 30.0 else max(0.0, DEPTH * (1.0 - (x - 30.0) / 8.0)))
        return ye, yr, ze, zr, depth

    @staticmethod
    def rise(q):
        return math.sin(max(0.0, min(1.0, q)) * math.pi / 2) ** RISE

    def z_at(self, x, y):
        ye, yr, ze, zr, _ = self.edges(x)
        q = (y - ye) / max(0.1, yr - ye)
        return ze + (zr - ze) * self.rise(q)

    def q_at(self, x, y):
        ye, yr, _, _, _ = self.edges(x)
        return (y - ye) / max(0.1, yr - ye)

    def inside(self, t, s, margin=0.8, margin_e=None):
        x, y = xy_of(t, s)
        if not (self.xw + margin < x < self.xt - margin):
            return False
        ye, yr, _, _, _ = self.edges(x)
        return ye + (margin if margin_e is None else margin_e) < y < yr - margin

    def S(self, t, s, lift=0.0):
        x, y = xy_of(t, s)
        p = Vector((x, y, self.z_at(x, y)))
        return p + self.N(t, s) * lift if lift else p

    def N(self, t, s):
        e = 0.3
        dt = self.S(t + e, s) - self.S(t - e, s)
        ds = self.S(t, s + e) - self.S(t, s - e)
        n = dt.cross(ds)
        if n.length < 1e-9:
            return Vector((0, 0, 1))
        n.normalize()
        return n if n.z >= 0 else -n

    def point_at_v(self, x, v):
        """The surface point whose picture row is v (= y + z) in the column x: (y, z)."""
        ye, yr, _, _, _ = self.edges(x)
        lo, hi = ye, yr
        for _ in range(40):
            m = (lo + hi) / 2
            if m + self.z_at(x, m) < v:
                lo = m
            else:
                hi = m
        return lo, self.z_at(x, lo)


LEAF = Leaf()


def sweep_section(name, pts, section, material, close=True):
    """A solid swept along the 3D polyline pts: section = [(side, up)] in the frame of each point (side = horizontal,
    perpendicular to the tangent; up = (0, 0, 1) made perpendicular). Ends capped."""
    P = [Vector(p) for p in pts]
    rings = []
    for i, p in enumerate(P):
        a = P[max(0, i - 1)]
        b = P[min(len(P) - 1, i + 1)]
        d = (b - a)
        if d.length < 1e-6:
            d = Vector((1, 0, 0))
        d.normalize()
        side = d.cross(Vector((0, 0, 1)))
        if side.length < 1e-6:
            side = Vector((1, 0, 0))
        side.normalize()
        up = side.cross(d)
        rings.append([tuple(p + side * sx + up * sy) for (sx, sy) in section])
    bm = bmesh.new()
    rings_solid(bm, rings, cap=close)
    return new_obj(name, bm, material)


def circle_section(r, segs=10):
    return [(r * math.cos(2 * math.pi * i / segs), r * math.sin(2 * math.pi * i / segs)) for i in range(segs)]


# ------------------------------------------------------------------------------------------------
# Part builders


def shell(main, moving, anchors):
    """The core: two closed lofts along x (the nose; the main part with the hangar), the rim roll, the eave fascia,
    the nose plinth, the back's ladder and vents."""
    N, M = 14, 6
    # ---- the main loft: x from the eave's west end to the tail tip
    rings = []
    xs = list(np.arange(LEAF.xe0, LEAF.xt - 0.4, 1.25)) + [LEAF.xt - 0.4, LEAF.xt + 0.2]
    for x in xs:
        xx = min(x, LEAF.xt)
        ye, yr, ze, zr, depth = LEAF.edges(xx)
        pts = [(ye, max(0.4, ze - 0.9)), (ye, ze)]
        for k in range(1, N + 1):
            q = k / N
            pts.append((ye + q * (yr - ye), ze + (zr - ze) * LEAF.rise(q)))
        pts.append((yr + 0.7, max(0.3, zr - 1.0)))
        pts.append((yr + 0.7, 0.0))
        yb = min(ye + depth, yr - 1.0) if depth > 0.3 else ye + 0.3
        pts.append((yb, 0.0))
        for k in range(M, 0, -1):
            y = ye + (yb - ye) * k / M
            q = (y - ye) / max(0.1, yr - ye)
            pts.append((y, max(0.4, ze + (zr - ze) * LEAF.rise(q) - TH)))
        rings.append([(x, y, z) for (y, z) in pts])
    bm = bmesh.new()
    rings_solid(bm, rings)
    main.append(new_obj("core", bm, "lf_core"))
    # ---- the nose loft: x from the west end to just west of the main loft (no coplanar caps)
    rings = []
    for x in list(np.arange(LEAF.xw + 0.8, LEAF.xe0 - 0.3, 1.25)) + [LEAF.xe0 - 0.3]:
        ye, yr, ze, zr, _ = LEAF.edges(x)
        pts = [(ye, 0.0), (ye, ze)]
        for k in range(1, N + 1):
            q = k / N
            pts.append((ye + q * (yr - ye), ze + (zr - ze) * LEAF.rise(q)))
        pts.append((yr + 0.7, max(0.3, zr - 1.0)))
        pts.append((yr + 0.7, 0.0))
        rings.append([(x, y, z) for (y, z) in pts])
    bm = bmesh.new()
    rings_solid(bm, rings)
    main.append(new_obj("nose", bm, "lf_core"))
    # ---- the gold rolled rim along the whole north-west edge (a tube; thicker over the west span where the sprite's
    # lip is widest)
    pts = []
    for x in np.arange(LEAF.xw + 1.0, LEAF.xt + 0.3, 1.5):
        ye, yr, ze, zr, _ = LEAF.edges(min(x, LEAF.xt))
        pts.append((float(x), yr - 0.1, zr - 0.85))
    main.append(sweep_section("rim_w", [p for p in pts if p[0] <= -6.0], circle_section(1.2, 10), "lf_gold"))
    main.append(sweep_section("rim_e", [p for p in pts if p[0] >= -7.5], circle_section(0.9, 8), "lf_gold"))
    for k, x in enumerate(np.arange(-44.0, 44.0, 3.2)):                 # rivets under the roll, on the face the camera sees
        ye, yr, ze, zr, _ = LEAF.edges(float(x))
        rr = 1.2 if x <= -6.0 else 0.9
        main.append(BC.bolt(f"rim_b{k}", (float(x), yr - 0.1 - rr * 0.7, zr - 0.85 - rr * 0.6), (0.0, -0.76, -0.65), 0.3, 0.2, "lf_gold_dk"))
    # ---- the eave fascia: a riveted bronze bar along the open side's edge
    pts = []
    for x in np.arange(LEAF.xe0, LEAF.xt - 2.0, 1.0):
        ye, yr, ze, zr, _ = LEAF.edges(x)
        pts.append((float(x), ye + 0.1, ze - 0.4))
    main.append(sweep_section("fascia", pts, [(-0.75, -0.5), (0.75, -0.5), (0.75, 0.5), (-0.75, 0.5)], "lf_bronze"))
    rnd = random.Random(5)
    for x in np.arange(LEAF.xe0 + 1.5, 36.0, 3.0):
        ye, yr, ze, zr, _ = LEAF.edges(x)
        main.append(BC.bolt(f"fascia_b{int(x)}", (float(x), ye - 0.62, ze - 0.4), (0.0, -1.0, 0.0), 0.34, 0.2, "lf_gold_dk"))
    # ---- the plinth round the nose's foot (a low stone kerb along the west curve)
    wp = [(x, y, 0.0) for (x, y) in WEST][::-1]
    main.append(sweep_section("nose_plinth", [(max(x, -46.6) + 0.8, y + 0.5, 0.5) for (x, y, _) in wp], [(-0.9, -0.5), (0.9, -0.5), (0.7, 0.5), (-0.7, 0.5)], "lf_plinth"))
    # ---- the back wall: a ladder up to the rim's crown, two louvred vents, plating seams
    ye, yr, ze, zr, _ = LEAF.edges(-14.0)
    BC.ladder(main, "back_ladder", [(-14.6, yr + 1.6, 0.2), (-14.6, yr + 1.6, zr + 0.4)], [(-13.4, yr + 1.6, 0.2), (-13.4, yr + 1.6, zr + 0.4)])
    for i, x in enumerate((-30.0, 4.0)):
        ye, yr, ze, zr, _ = LEAF.edges(x)
        main.extend(K.vent(f"back_vent{i}", (x, yr + 0.72), 0.0, 2.2, 2.0, min(zr - 2.0, 7.0), 0.4, 3, "lf_bronze"))
    for i, x in enumerate((-38.0, -22.0, -6.0, 18.0, 30.0)):
        ye, yr, ze, zr, _ = LEAF.edges(x)
        main.append(beam(f"back_seam{i}", (x, yr + 0.72, 0.3), (x, yr + 0.72, max(0.8, zr - 1.4)), 0.5, 0.25, "lf_core_dk"))


def ribs(main, moving, anchors):
    """Longitudinal rib plates on the core (chamfered strips with real joints, amber to brown, gold at the nose),
    the two transverse bolted flanges, the four house-colour plates at the west span's edge."""
    rnd = random.Random(17)
    t_lo, t_hi = -60.0, 70.0
    k = 0
    s = RIB_S0
    ribs_s = []
    while s < 48.0:
        # the rib's t-intervals inside the leaf
        ts = np.arange(t_lo, t_hi, 0.5)
        ins = [LEAF.inside(t, s, 1.0, 0.5) for t in ts]
        runs, start = [], None
        for t, i in zip(ts, ins):
            if i and start is None:
                start = t
            if not i and start is not None:
                runs.append((start, t - 0.5))
                start = None
        if start is not None:
            runs.append((start, ts[-1]))
        for (t0, t1) in runs:
            if t1 - t0 < 3.0:
                continue
            ribs_s.append(s)
            # continuous courses: a joint (0.4 px) only under each flange and where the gold nose plates begin
            cuts = [t0 + 0.3] + [tf for tf in FLANGES if t0 + 3.0 < tf < t1 - 3.0]
            t_nose = (-36.0 - s * NX) / UX                           # the t where this rib crosses x = -36
            if t0 + 3.0 < t_nose < t1 - 3.0:
                cuts.append(t_nose)
            cuts = sorted(cuts) + [t1 - 0.3]
            for j, (ta, tb) in enumerate(zip(cuts[:-1], cuts[1:])):
                tm = (ta + tb) / 2
                x, y = xy_of(tm, s)
                q = LEAF.q_at(x, y)
                # amber near the eave, brown near the rim; gold on the nose; a duller replaced course now and then
                if x < -36.0:
                    tone = "lf_gold_dk" if rnd.random() < 0.75 else "lf_rib_b"
                elif rnd.random() < 0.07:
                    tone = "lf_rib_x"
                else:
                    idx = int(max(0, min(4, round(q * 3.4 + rnd.uniform(-0.7, 0.7)))))
                    tone = RIB_TONES[idx]
                if DAMAGED and (k, j) in DAMAGE_SKIP:                 # torn off: the black burn on the core, soot around
                    main.append(BC.plate(f"burn{k}_{j}", LEAF, ta + 0.6, tb - 0.6, s - 1.9, s + 1.9, 0.1, 0.18, "lf_burnt", na=2, nt=4))
                    SCORCH.append((tuple(LEAF.S(tm, s)), 9.0))
                    continue
                main.append(rib_plate(f"rib{k}_{j}", ta + (0.2 if j else 0.0), tb - 0.2, s, tone))
        k += 1
        s += RIB_PITCH
    log(f"  ribs: {k} rows")
    # ---- transverse flanges across the ribs, bolted on the flank the camera sees
    for i, tf in enumerate(FLANGES):
        ss = np.arange(-20.0, 48.0, 0.5)
        ins = [LEAF.inside(tf, s_, 1.0) for s_ in ss]
        if not any(ins):
            continue
        s_in = [s_ for s_, ok in zip(ss, ins) if ok]
        s0, s1 = s_in[0], s_in[-1]
        main.append(BC.plate(f"flange{i}", LEAF, tf - 0.55, tf + 0.55, s0, s1, 1.45, 0.45, "lf_gold_dk", na=max(4, int((s1 - s0) / 3)), nt=1))
        for s_ in np.arange(s0 + 1.5, s1 - 1.0, 3.6):
            p = LEAF.S(tf, s_, 1.45)
            main.append(BC.bolt(f"flange{i}_b{int(s_ * 10)}", p, LEAF.N(tf, s_), 0.42, 0.3, "lf_bronze_dk"))
    # ---- the house-colour plates at the ends of four ribs on the west span (positions read from the sprite: x, v)
    for i, (x, v) in enumerate(INLAYS):
        y, z = LEAF.point_at_v(x, v)
        t, s = ts_of(x, y)
        s = min(ribs_s, key=lambda r: abs(r - s))                      # on the nearest rib
        main.append(BC.plate(f"inlay{i}_fr", LEAF, t - 4.3, t + 4.3, s - 2.0, s + 2.0, 1.35, 0.4, "lf_gold", na=2, nt=2))
        main.append(K.house(BC.plate(f"inlay{i}", LEAF, t - 3.9, t + 3.9, s - 1.6, s + 1.6, 1.55, 0.3, "HOUSE", na=3, nt=3), 0.52))
        for j, (dt, ds) in enumerate(((-4.0, -1.75), (4.0, -1.75), (-4.0, 1.75), (4.0, 1.75))):
            main.append(BC.bolt(f"inlay{i}_b{j}", LEAF.S(t + dt, s + ds, 1.4), LEAF.N(t + dt, s + ds), 0.3, 0.22, "lf_bronze_dk"))


def rib_plate(name, t0, t1, s, material):
    """One chamfered rib plate from t0 to t1 about s: a strip 2 * RIB_HW wide standing 0.95 px proud, its lower
    edges 0.15 px into the core (no coplanar faces)."""
    hw = RIB_HW
    sec = [(-hw, -0.15), (-hw, 0.42), (-hw * 0.55, 0.78), (hw * 0.55, 0.78), (hw, 0.42), (hw, -0.15)]
    nt = max(2, int(round((t1 - t0) / 2.0)))
    rings = []
    for i in range(nt + 1):
        t = t0 + (t1 - t0) * i / nt
        rings.append([tuple(LEAF.S(t, s + ds, lift)) for (ds, lift) in sec])
    bm = bmesh.new()
    rings_solid(bm, rings)
    return new_obj(name, bm, material)


def cabin(main, moving, anchors):
    """The cabin across the shell: brass walls down into the roof, a trimmed flat roof with the skylights, the house
    dashes along the south-west foot, the service door with a lamp and the number, amber panels and a house plate on
    the south-east end, the weather mast and the extractor on the roof."""
    a, b = Vector((*CAB_A, 0.0)), Vector((*CAB_B, 0.0))
    c = (a + b) / 2
    ang = math.degrees(math.atan2(b.y - a.y, b.x - a.x))              # about -54 deg: the ridge, north-west -> south-east
    hl = (b - a).length / 2
    ex, ey = unit(ang)                                                  # along the ridge towards the south-east end
    nx, ny = unit(ang + 90.0)                                           # across, towards the north-east side
    hw, zc = CAB_HW, CAB_Z

    def at(e, d, z=None):
        q = (c.x + ex * e + nx * d, c.y + ey * e + ny * d)
        return q if z is None else (q[0], q[1], z)
    main.append(obox("cab", (c.x, c.y), ang, hl, hw, 0.0, zc, "lf_wall"))
    main.append(obox("cab_roof", (c.x, c.y), ang, hl + 0.35, hw + 0.35, zc - 0.1, zc + 0.7, "lf_bronze"))
    main.append(obox("cab_roof_in", (c.x, c.y), ang, hl - 0.6, hw - 0.6, zc + 0.6, zc + 0.85, "lf_wall_dk"))
    # the ridge: two long skylights (lit pale glass) in gold frames, a house plate between them, a short third one
    for i, (e0, e1) in enumerate(((-hl + 1.6, -1.8), (3.2, hl - 3.6))):
        em, eh = (e0 + e1) / 2, (e1 - e0) / 2
        main.append(K.house(obox(f"sky{i}_fr", at(em, -0.9), ang, eh + 0.3, 2.4, zc + 0.8, zc + 1.25, "HOUSE"), 0.52))
        main.append(obox(f"sky{i}", at(em, -0.9), ang, eh, 1.65, zc + 0.85, zc + 1.45, "lf_sky_dead" if DAMAGED and i == 0 else "lf_sky"))
        for k in range(1, int(eh)):                                     # glazing bars
            main.append(obox(f"sky{i}_bar{k}", at(e0 + 2.0 * k, -0.9), ang, 0.12, 1.7, zc + 1.3, zc + 1.5, "lf_gold_dk"))
    main.append(K.house(obox("sky_house", at(0.7, -0.9), ang, 1.9, 1.6, zc + 0.85, zc + 1.4, "HOUSE"), 0.5))
    main.append(K.house(obox("sky_house_fr", at(0.7, -0.9), ang, 2.2, 1.9, zc + 0.8, zc + 1.0, "HOUSE"), 0.5))
    # wall seams, a gold eaves band, the house dashes along the south-west foot (7, where the wall meets the roof)
    for k, e in enumerate(np.arange(-hl + 3.0, hl - 2.0, 4.0)):
        for side in (-1, 1):
            main.append(obox(f"cab_seam{k}{side}", at(e, side * (hw + 0.02)), ang, 0.18, 0.12, 1.0, zc - 0.4, "lf_core_dk"))
    for side in (-1, 1):
        main.append(obox(f"cab_band{side}", at(0.0, side * (hw + 0.12)), ang, hl + 0.1, 0.16, zc - 1.6, zc - 0.9, "lf_gold_dk"))
        for k, e in enumerate(np.arange(-hl + 1.5, hl - 1.0, 2.2)):
            q = at(e, side * (hw + 0.3))
            main.append(BC.bolt(f"cab_rivet{side}_{k}", (q[0], q[1], zc - 1.25), (nx * side, ny * side, 0.0), 0.26, 0.18, "lf_bronze_dk"))
    for k in range(7):
        e = -hl + 3.4 + k * 3.4
        q = at(e, -(hw + 0.35))
        z0 = LEAF.z_at(*q) + 0.7
        main.append(obox(f"dash{k}_fr", q, ang, 1.4, 0.22, z0 - 0.3, z0 + 2.0, "lf_gold"))
        main.append(K.house(obox(f"dash{k}", at(e, -(hw + 0.5)), ang, 1.15, 0.12, z0 - 0.1, z0 + 1.8, "HOUSE"), 0.5))
    # the service door on the south-west wall near the south-east end (where the wall stands tallest), the number
    dq = at(hl - 4.6, -hw)
    zd = LEAF.z_at(*dq) + 0.4
    lamp = BC.door(main, "cab_door", at(hl - 4.6, -(hw + 0.05)), ang - 90.0, zd, 2.4, 4.6)
    anchors.append(("fx_light_0", lamp, 0.6))
    HC.number(main, "cab_num", HC.Flat(at(hl - 9.2, -(hw + 0.02)), ang, ang - 90.0, zd + 5.4), "02", w=1.1, h=1.8, lift=0.12)
    # the south-east end wall: two amber panels in bronze frames over a house plate
    for i, d in enumerate((-2.6, 1.4)):
        z0 = LEAF.z_at(*at(hl + 0.3, d)) + 1.2
        main.append(obox(f"amber{i}_fr", at(hl + 0.1, d), ang + 90.0, 1.6, 0.25, z0 + 1.6, zc - 2.6, "lf_bronze_dk"))
        main.append(obox(f"amber{i}", at(hl + 0.2, d), ang + 90.0, 1.3, 0.2, z0 + 1.9, zc - 2.9, "lf_amber_dead" if DAMAGED else "lf_amber"))
        if DAMAGED and i == 0:
            SCORCH.append((at(hl + 0.3, d, zc - 2.0), 7.0))
    zp = LEAF.z_at(*at(hl + 0.3, -1.0)) + 0.5
    main.append(obox("end_plate_fr", at(hl + 0.1, -0.6), ang + 90.0, 2.4, 0.22, zp - 0.2, zp + 2.6, "lf_gold"))
    main.append(K.house(obox("end_plate", at(hl + 0.2, -0.6), ang + 90.0, 2.0, 0.2, zp, zp + 2.3, "HOUSE"), 0.5))
    # the north-west end: a gold gable trim meeting the rim
    main.append(obox("cab_gable", at(-hl - 0.1, 0.0), ang + 90.0, hw + 0.4, 0.3, zc - 2.2, zc + 0.75, "lf_gold_dk"))
    # the weather mast (vane, anemometer, beacon) and the extractor on the roof
    HC.weather_mast(main, moving, anchors, (MAST[0], MAST[1], zc + 0.7), MAST[2], (nx, ny), fin="o_tip", mast="door_fr")
    fq = at(-hl + 3.6, 2.6)
    HC.fan(main, moving, anchors, "cab_fan", fq, zc + 0.85, "fan_0", 0, lambda objs, label, origin=(0, 0, 0): objs, r=1.25,
           cowl="o_kiosk", guard="door_fr", base="o_plinth", tip_mat="o_tip")


def chute(main, moving, anchors):
    """The slide out of the west span's flank: a yellow trough with gold rails and treads, a rounded tongue at the
    ground, a gold-collared mouth where it leaves the roof."""
    C = CHUTE
    ys = list(np.arange(C["tip"], C["top"] + 0.01, 1.0))

    def frame(y):
        f = (y - C["tip"]) / (C["top"] - C["tip"])
        cx = C["x0"] + (C["x1"] - C["x0"]) * f
        if y <= C["eave"]:
            z = C["z_tip"] + (C["z_eave"] - C["z_tip"]) * (y - C["tip"]) / (C["eave"] - C["tip"])
        else:
            z = C["z_eave"] + (C["z_top"] - C["z_eave"]) * (y - C["eave"]) / (C["top"] - C["eave"])
        hw = C["hw0"] + (C["hw1"] - C["hw0"]) * max(0.0, (y - C["eave"]) / (C["top"] - C["eave"]))
        if y < C["taper"]:
            hw *= max(0.07, (y - C["tip"]) / (C["taper"] - C["tip"])) ** 0.9
        return cx, z, hw
    # the trough: floor + rails as one loft (the section: floor slab with raised rails)
    rings = []
    for y in ys:
        cx, z, hw = frame(y)
        rh = 0.35 + 0.6 * min(1.0, max(0.0, (y - C["tip"]) / (C["taper"] - C["tip"])))       # the rails: low on the tongue
        rhe = 0.3 if DAMAGED and -16.0 < y < -10.0 else rh                                   # (damaged: the east rail flattened)
        rings.append([(cx - hw, y, z - 0.5), (cx + hw, y, z - 0.5), (cx + hw, y, z + rhe), (cx + hw - 0.6, y, z + rhe),
                      (cx + hw - 0.6, y, z + 0.25), (cx - hw + 0.6, y, z + 0.25), (cx - hw + 0.6, y, z + rh), (cx - hw, y, z + rh)])
    bm = bmesh.new()
    rings_solid(bm, rings)
    main.append(new_obj("chute_rails", bm, "lf_gold"))
    rings = []
    for y in ys:
        cx, z, hw = frame(y)
        rings.append([(cx - hw + 0.55, y, z + 0.2), (cx + hw - 0.55, y, z + 0.2), (cx + hw - 0.55, y, z + 0.4), (cx - hw + 0.55, y, z + 0.4)])
    bm = bmesh.new()
    rings_solid(bm, rings)
    main.append(new_obj("chute_floor", bm, "lf_chute"))
    for i, y in enumerate(np.arange(C["tip"] + 2.0, C["top"] - 0.5, 1.6)):
        if DAMAGED and i in (2, 3, 6):
            continue
        cx, z, hw = frame(y)
        main.append(beam(f"tread{i}", (cx - hw + 0.7, y, z + 0.5), (cx + hw - 0.7, y, z + 0.5), 0.45, 0.2, "lf_chute_dk"))
    # the mouth: a gold collar standing on the roof round the slide's exit, a dark throat behind the floor's end
    cx, z, hw = frame(C["top"])
    yt = C["top"]
    arch = []
    for k in range(13):
        a = math.pi * k / 12
        arch.append((cx - (hw + 0.5) * math.cos(a), yt + 0.9 + 0.3 * math.sin(a), z - 0.2 + 2.6 * math.sin(a)))
    main.append(sweep_section("mouth_arch", arch, circle_section(0.55, 8), "lf_gold"))
    bm = bmesh.new()
    rings_solid(bm, [[(cx - (hw + 0.2) * math.cos(math.pi * k / 12), yt + 1.1, z - 0.3 + 2.3 * math.sin(math.pi * k / 12)) for k in range(13)],
                     [(cx - (hw + 0.2) * math.cos(math.pi * k / 12), yt + 1.6, z - 0.3 + 2.3 * math.sin(math.pi * k / 12)) for k in range(13)]])
    main.append(new_obj("mouth_dk", bm, "recess"))
    # hazard chevrons at the tongue's foot
    for i in range(4):
        cx_, z_, hw_ = frame(C["tip"] + 1.2)
        main.append(obox(f"tongue_hz{i}", (cx_ - 1.5 + i * 1.0, C["tip"] + 1.0), 0.0, 0.45, 0.5, 0.35, 0.5, "hz_y" if i % 2 else "hz_k"))


def hangar(main, moving, anchors):
    """The open side: the floor and the apron with teal studs (node base), the struts with foot plates and capitals,
    the welding frame, racks and drums at the back wall, the lit ceiling strips (node glow)."""
    base, glow = [], []
    # ---- the floor: the apron 5.5 px south of the eave (6.5 on the west span) and the hangar floor behind it
    pts_s, pts_n = [], []
    for x in np.arange(LEAF.xe0 - 1.0, 34.0, 1.0):
        ye, yr, ze, zr, depth = LEAF.edges(max(LEAF.xe0, min(x, 33.5)))
        pts_s.append((float(x), ye - float(np.interp(x, [a[0] for a in APRON], [a[1] for a in APRON]))))
        pts_n.append((float(x), min(ye + max(depth, 1.0) + 0.5, yr - 1.5)))
    base.append(K.prism("floor", pts_s + pts_n[::-1], 0.0, 0.5, "lf_floor"))
    for x in np.arange(LEAF.xe0 + 1.0, 31.0, 1.5):                    # the apron's dark edge kerb
        pass
    base.append(sweep_section("apron_edge", [(x, y + 0.45, 0.35) for (x, y) in pts_s], [(-0.45, -0.3), (0.45, -0.3), (0.45, 0.3), (-0.45, 0.3)], "lf_floor_dk"))
    for i, x in enumerate(np.arange(LEAF.xe0 + 2.5, -3.5, 4.5)):      # teal edge studs (lit glass) along the west apron
        ye, yr, ze, zr, _ = LEAF.edges(x)
        y = ye - 4.6 + 1.2
        base.append(K.cyl(f"stud{i}_s", (float(x), y), 0.5, 0.5, 0.6, "lf_bronze_dk", 8))
        base.append(K.ball(f"stud{i}", (float(x), y, 0.62), 0.36, "o_tip", 8))       # (tops at 1 px: the units drive over them)
    # ---- the struts: bronze columns with foot plates and flared capitals under the fascia
    for i, (x, out, hb) in enumerate(STRUTS):
        ye, yr, ze, zr, _ = LEAF.edges(x)
        if x > 0:                                                       # stone bollards out in front, a bronze brace up to the eave
            foot = (x - 0.3, ye - out)
            base.append(obox(f"strut{i}_bollard", foot, ANG, 1.6, 1.25, 0.0, hb, "lf_plinth", 0.12, 0.88))
            base.append(K.cyl(f"strut{i}_shoe", foot, 1.05, hb, hb + 0.7, "lf_core", 10))
            top = (x + 0.3, ye - 0.8, ze - 0.9)
            if DAMAGED and i == 1:                                      # the brace is gone (its bollard stays)
                continue
            main.append(tube(f"strut{i}", (foot[0], foot[1] + 0.3, hb + 0.4), top, 0.5, "lf_bronze", 8))
            main.append(tube(f"strut{i}_cap", (top[0] - 0.2, top[1] + 0.25, top[2] - 1.0), (top[0] + 0.1, top[1] - 0.1, top[2] + 0.05), 0.95, "lf_gold_dk", 8))
            main.append(obox(f"strut{i}_head", (x + 0.2, ye - 0.4), ANG, 1.7, 1.2, ze - 1.3, ze - 0.4, "lf_bronze_dk"))
        else:                                                           # slim upright posts under the west span's low eave
            y = ye - out
            base.append(K.cyl(f"strut{i}_foot", (x, y), 1.4, 0.0, 0.7, "lf_core", 10))
            main.append(K.cyl(f"strut{i}", (x, y), 0.7, 0.6, ze - 1.6, "lf_bronze", 10))
            main.append(K.cyl(f"strut{i}_cap", (x, y), 0.7, ze - 1.7, ze - 1.1, "lf_gold_dk", 10, r1=1.3))
            main.append(obox(f"strut{i}_head", (x, y + 0.4), 0.0, 1.0, 1.0, ze - 1.2, ze - 0.4, "lf_bronze_dk"))
    # ---- inside the east bay: the welding frame (a gantry) and racks at the back wall; drums in the west bay
    def ceil(x, dy):
        yy = LEAF.edges(x)[0] + dy
        return (x, yy, LEAF.z_at(x, yy) - TH)
    r0, r1 = ceil(5.0, 5.5), ceil(27.0, 5.5)                            # a rail under the ceiling along the bay
    main.append(beam("crail", (r0[0], r0[1], r0[2] - 0.4), (r1[0], r1[1], r1[2] - 0.4), 0.7, 0.6, "lf_bronze"))
    for i, x in enumerate((9.0, 16.0, 23.0)):                           # short overhead welding arms, tips above a tank
        cx_, cy_, cz_ = ceil(x, 5.5)
        main.append(tube(f"weld_arm{i}", (cx_, cy_, cz_ - 0.6), (cx_ + 0.6, cy_ - 0.8, 7.4), 0.3, "steel_dk", 6))
        main.append(K.ball(f"weld_tip{i}", (cx_ + 0.6, cy_ - 0.8, 7.2), 0.4, "door_fr", 6))
        anchors.append((f"fx_weld_{i}", (cx_ + 0.6, cy_ - 0.8, 6.8), 1.0 if i != 1 else 0.9))
    ye_w = LEAF.edges(-14.0)[0]
    anchors.append(("fx_weld_3", (-14.0, ye_w + 9.0, 3.0), 0.8))
    main.append(obox("rack", (30.0, LEAF.edges(30.0)[0] + DEPTH - 3.5), ANG, 3.2, 0.9, 0.5, 5.0, "lf_bronze_dk"))
    for k in range(3):
        main.append(obox(f"rack_shelf{k}", (30.0, LEAF.edges(30.0)[0] + DEPTH - 3.5), ANG, 3.0, 1.1, 1.2 + 1.5 * k, 1.45 + 1.5 * k, "grating"))
    for k, (x, dy) in enumerate(((-18.0, 7.0), (-15.8, 8.6), (-11.0, 7.5))):
        HC.barrel(main, f"bay_drum{k}", (x, LEAF.edges(x)[0] + dy), "barrel" if k != 1 else "lf_bronze_dk", 0.5, hoop="lf_gold_dk")
    HC.crate(main, "bay_crate", (-7.5, LEAF.edges(-7.5)[0] + 8.0), ANG + 10.0, 1.3, 1.0, 1.8, z0=0.5)
    # ---- the lit ceiling strips under the roof in both bays (real emission, kept out of the bake)
    for i, (x0, x1) in enumerate(((2.0, 30.0), (-20.0, -6.0))):
        xm = (x0 + x1) / 2
        ye, yr, ze, zr, _ = LEAF.edges(xm)
        yy = ye + 4.5
        zz = LEAF.z_at(xm, yy) - TH - 0.25
        o = obox(f"glow_strip{i}", (xm, yy), math.degrees(math.atan2(LEAF.edges(x1)[0] - LEAF.edges(x0)[0], x1 - x0)), (x1 - x0) / 2 / math.cos(math.radians(ANG)) * 0.95 if i == 0 else (x1 - x0) / 2, 0.45, zz - 0.3, zz, "recess")
        if DAMAGED and i == 0:                                           # the east bay's strip is dark
            main.append(o)
            continue
        o.data.materials.clear()
        o.data.materials.append(HF.glow_material("GLOW_bay", (1.0, 0.86, 0.62), 2.2))
        glow.append(o)
    moving.append((base, "base", (0.0, 0.0, 0.0), "fixed"))
    moving.append((glow, "glow", (0.0, 0.0, 0.0), "fixed"))


def machinery(main, moving, anchors):
    """The west end: a horizontal boiler tank on two posts behind the low nose, with gold hoops, a vent cap and a
    relief pipe with a small bulb, two onion bulbs on posts standing on the nose, pipes with flanges, a hand wheel
    and a gauge, on a stone slab; the orbs; the lamp posts; the knoll."""
    a, b, r = TANK
    ta, tb = Vector(a), Vector(b)
    main.append(K.prism("mach_slab", [(-44.0, 27.0), (-26.5, 27.0), (-26.5, 31.5), (-44.0, 31.5)], 0.0, 1.0, "lf_plinth", 0.1))
    main.append(K.tank("tank", a, b, r, "lf_bronze_dk", 20, 0.4))
    for k, t in enumerate((0.22, 0.5, 0.78)):
        main.append(K.hoop(f"tank_hoop{k}", a, b, t - 0.015, t + 0.015, r + 0.3, "lf_gold", 20))
    for k, x in enumerate((-39.5, -30.5)):                               # the posts (slim: the sprite shows none), on saddles
        main.append(K.cyl(f"tank_post{k}", (x, a[1]), 0.55, 1.0, a[2] - r + 0.3, "lf_bronze", 8))
        main.append(K.cyl(f"tank_post{k}_foot", (x, a[1]), 1.1, 1.0, 1.6, "lf_core", 8))
        main.append(obox(f"tank_saddle{k}", (x, a[1]), 0.0, 1.0, r + 0.3, a[2] - r - 0.3, a[2] - r + 0.8, "lf_core_dk"))
    cap = (-35.5, a[1])
    main.append(K.cyl("tank_capcol", cap, 1.5, a[2] + r - 0.6, a[2] + r + 0.5, "lf_bronze_dk", 12))
    main.extend(K_bulb("tank_cap", cap, 2.3, a[2] + r + 0.3, 5.4))      # the vent cap: an onion with an open crown
    main.append(K.cyl("tank_cap_mouth", cap, 0.7, a[2] + r + 5.2, a[2] + r + 5.9, "soot", 8))
    anchors.append(("fx_smoke_0", (cap[0], cap[1], a[2] + r + 6.0), 0.45))
    main.append(K.cyl("tank_valve_e", (-30.5, a[1]), 1.3, a[2] + r - 0.2, a[2] + r + 0.9, "lf_gold_dk", 10))   # a valve cap near the east end
    main.append(K.ball("tank_valve_e_k", (-30.5, a[1], a[2] + r + 1.2), 0.5, "lf_gold", 8))
    # the relief pipe out of the west end with its small bulb
    BC.flanged_pipe(main, "relief", [(a[0] + 0.3, a[1], a[2] - 0.6), (-43.5, a[1] - 2.0, a[2] - 0.8), (-44.5, a[1] - 3.5, a[2] - 1.0)], 0.5, "lf_bronze", flange="lf_gold_dk")
    if not DAMAGED:
        main.extend(K_bulb("relief_bulb", (-44.5, a[1] - 3.5), 1.5, a[2] - 1.0, 3.0))
    # the onion bulbs on posts standing on the nose
    for i, (c, z0, rb, h) in enumerate(BULBS):
        zs = LEAF.z_at(*c)
        main.append(K.cyl(f"bulb{i}_post", c, 0.6, zs - 0.5, z0 + 0.5, "lf_bronze_dk", 8))
        main.append(K.cyl(f"bulb{i}_foot", c, 1.4, zs - 0.4, zs + 0.5, "lf_gold_dk", 12))
        main.append(K.cyl(f"bulb{i}_collar", c, 1.4, z0 - 0.6, z0 + 0.1, "lf_gold_dk", 12))
        if DAMAGED and i == 1:                                           # the west bulb is gone: the post and collar stay
            continue
        main.extend(K_bulb(f"bulb{i}", c, rb, z0, h))
    if DAMAGED:
        main.extend(K.rocks("debris", (-12.0, -7.5), 2.6, 61, 4, 0.5))
        for o in main[-4:]:
            o.data.materials.clear()
            o.data.materials.append(V3.mat("lf_rock_dk"))
        SCORCH.append(((-26.0, -9.0, 11.0), 6.0))
    # pipes: a feed from the tank down into the roof, the bulbs' posts to the tank, a hand wheel, a gauge
    BC.flanged_pipe(main, "feed", [(-33.0, a[1], a[2] - r + 0.2), (-33.0, a[1] - 1.5, 15.0), (-33.0, 27.0, LEAF.z_at(-33.0, 27.0) - 0.5)], 0.7, "lf_bronze", flange="lf_gold_dk")
    main.append(K.cyl("valve", (-33.0, a[1] - 1.5), 1.0, 13.5, 15.5, "lf_bronze_dk", 10))
    BC.handwheel(main, "valve_w", (-33.0, a[1] - 1.5), 16.2, 0.9)
    main.append(K.cyl("gauge", (-37.5, a[1] - r - 0.1), 0.65, a[2] - 0.5, a[2] + 0.5, "door_fr", 8))
    # ---- the teal glass orbs: on a pump block at the chute's foot, on a stalk beside the cabin's south-east end
    (ox, oy), oz, orr = ORB_W
    main.append(obox("pump", (ox, oy), 20.0, 1.9, 1.7, 0.0, oz - orr * 0.9, "lf_bronze", 0.1))
    main.append(obox("pump_lid", (ox, oy), 20.0, 2.1, 1.9, oz - orr * 0.9, oz - orr * 0.7, "lf_gold_dk"))
    orb(main, "orb_w", (ox, oy, oz), orr)
    (ox, oy), oz, orr = ORB_E
    zs = LEAF.z_at(ox, oy)
    main.append(tube("orb_e_stalk", (ox, oy, zs - 0.5), (ox, oy, oz - orr * 0.8), 0.6, "lf_bronze_dk", 8))
    main.append(K.cyl("orb_e_foot", (ox, oy), 1.3, zs - 0.4, zs + 0.5, "lf_gold_dk", 10))
    orb(main, "orb_e", (ox, oy, oz), orr)
    # ---- lamp posts: at the chute's foot, at the apron's east end
    HC.lamp_post(main, anchors, "post_w", (-10.0, -8.5), 0.0, 9.0, "fx_light_1", material="door_fr")
    ye, yr, ze, zr, _ = LEAF.edges(35.0)
    main.append(obox("lamp_bollard", (35.0, ye - 9.5), ANG, 1.6, 1.25, 0.0, 3.2, "lf_plinth", 0.12, 0.88))
    HC.lamp_post(main, anchors, "post_e", (35.0, ye - 9.5), 3.2, 6.0, "fx_light_2", material="door_fr")
    # ---- the sandstone knoll at the north-east corner: a lofted crag with boulders at its foot
    kx, ky = KNOLL
    rnd = random.Random(23)
    n = 18
    ribs_ = [rnd.uniform(-0.2, 0.22) for _ in range(n)]                # vertical ribs: a radius variation per meridian
    rings = []
    for k in range(13):
        t = k / 12
        r = 7.4 * (1.0 - t ** 1.7) ** 0.5 + 0.3
        z = 19.5 * t
        band = 1.0 + 0.07 * math.sin(t * 11.0 + 1.0)                   # the strata
        cx_, cy_ = kx + 1.0 * math.sin(t * 4.5) - 0.5 * t, ky + 0.6 * math.cos(t * 3.5)
        ring = []
        for i in range(n):
            a = 2 * math.pi * i / n
            rr = r * (1.0 + ribs_[i] * (1.0 - 0.45 * t)) * band
            x, y = cx_ + rr * math.cos(a), cy_ + rr * math.sin(a)
            ring.append((min(max(x, kx - 8.4), kx + 5.6), min(max(y, 38.2 if x > 41.5 else 40.8), 47.8), z))
        rings.append(ring)
    bm = bmesh.new()
    rings_solid(bm, rings)
    main.append(new_obj("knoll", bm, "lf_rock", 0.22))
    for i, (dx, dy, r) in enumerate(((-7.6, -1.5, 1.5), (4.6, -4.4, 1.3), (-3.5, 3.4, 1.1))):
        st = BC.K.star((kx + dx, ky + dy), r, 40 + i, 7)
        bm = bmesh.new()
        rings_solid(bm, [[(x, min(y, 47.7), 0.0) for (x, y) in st], [(kx + dx + (x - kx - dx) * 0.55, min(ky + dy + (y - ky - dy) * 0.55, 47.7), r * 1.1) for (x, y) in st]])
        main.append(new_obj(f"boulder{i}", bm, "lf_rock_dk" if i == 1 else "lf_rock", 0.15))


def K_bulb(name, c, r, z0, h):
    """An onion bulb (after ordos_kit.bulb): the gold lathe with a bronze ring at its waist."""
    prof = [(r * 0.45, z0), (r * 0.9, z0 + h * 0.22), (r, z0 + h * 0.45), (r * 0.8, z0 + h * 0.7), (r * 0.42, z0 + h * 0.9), (0.05, z0 + h)]
    return [K.lathe(f"{name}_b", c, prof, "lf_gold", 14),
            K.lathe_loop(f"{name}_r", c, [(r * 1.0, z0 + h * 0.4), (r * 1.06, z0 + h * 0.45), (r * 1.0, z0 + h * 0.5), (r * 0.95, z0 + h * 0.45)], "lf_bronze_dk", 14)]


def orb(parts, name, p, r):
    parts.append(K.ball(f"{name}_g", p, r, "lf_orb", 12))
    parts.append(K.cyl(f"{name}_c", (p[0], p[1]), r * 0.95, p[2] - r * 0.95, p[2] - r * 0.45, "lf_bronze_dk", 10))
    parts.append(K.ball(f"{name}_h", (p[0] - r * 0.42, p[1] - r * 0.30, p[2] + r * 0.62), r * 0.4, "o_tip", 6))


# ------------------------------------------------------------------------------------------------
# The game's constraints


def check_plan(main, moving, anchors):
    """Stops the build if the plan would make fitToFootprint move the model (a vertex outside the 3 x 3 cells), if
    anything but the slide's run-out and the floor stands on the walkable front row (y < -16, z > 1.6), or if a part
    other than a strut stands in the vehicles' way out (within 9 px of the spawn -> exit line, 1 < z < 8.5)."""
    objs = list(main) + [o for mv in moving for o in mv[0]]
    bad = []
    (ax, ay), (bx, by) = EXIT_PATH
    dx, dy = bx - ax, by - ay
    ll = dx * dx + dy * dy
    for o in objs:
        if o.type != "MESH":
            continue
        nm = o.name
        for v in o.data.vertices:
            x, y, z = v.co
            if not (-48.2 <= x <= 48.2 and -48.2 <= y <= 48.2):
                bad.append((nm, "outside the cells", round(x, 1), round(y, 1), round(z, 1)))
            elif y < -16.0 and z > 1.6 and not nm.startswith(("chute", "tread", "tongue")):   # (the slide reaches the ground as the original's)
                bad.append((nm, "on the walkable row", round(x, 1), round(y, 1), round(z, 1)))
            elif 1.0 < z < (6.5 if nm.startswith(("weld", "crail")) else 8.5) and \
                    not nm.startswith(("strut", "core", "nose", "fascia", "cab", "dash", "end_plate", "amber", "glow")):
                tt = max(0.0, min(1.0, ((x - ax) * dx + (y - ay) * dy) / ll))
                px_, py_ = ax + tt * dx, ay + tt * dy
                if math.hypot(x - px_, y - py_) < 9.0 and y < LEAF.edges(x)[0] + DEPTH - 4.0 and x > -2.0:
                    bad.append((nm, "in the vehicles' way", round(x, 1), round(y, 1), round(z, 1)))
    if bad:
        names = sorted({(b[0], b[1]) for b in bad})
        raise SystemExit(f"check_plan: {len(bad)} vertices misplaced: {names[:12]}; e.g. {bad[:3]}")
    if DAMAGED:
        anchors[:] = [(n, p, 0.01) if n == "fx_light_1" else (n, p, sz) for (n, p, sz) in anchors]
        for o in main:
            if o.name.startswith("post_w_lamp"):                          # the lamp's globe is gone
                o.hide_render = True
                o.scale = (0.001, 0.001, 0.001)
        log(f"  damaged: {len(SCORCH)} scorch marks, {len(DAMAGE_SKIP)} courses torn off")
    xs = [v.co.x for o in objs if o.type == "MESH" for v in o.data.vertices]
    ys = [v.co.y for o in objs if o.type == "MESH" for v in o.data.vertices]
    log(f"plan x {min(xs):.1f}..{max(xs):.1f} y {min(ys):.1f}..{max(ys):.1f} (inside the cells: no footprint fit)")


# ------------------------------------------------------------------------------------------------
# This shell's own weathering: tarnish along the ribs' upslope edges, dirt and sand gathered in the grooves


def leaf_streaks(T, name, pos, cur, rough_s, g_rust, g_run):
    """SHELL_STREAKS in the shell's coordinates (s across the ribs): on the rib plates a dark verdigris tarnish on
    the north-west (upslope) edge of each rib and a bright worn crest; in the grooves (the core) sand and dirt."""
    rgb, noise, remap, mix, mixf, mul, opf = T.rgb, T.noise, T.remap, T.mix, T.mixf, T.mul, T.opf
    px_x, px_y = opf("DIVIDE", pos.outputs["X"], PX), opf("DIVIDE", pos.outputs["Y"], PX)
    s_w = opf("ADD", opf("MULTIPLY", px_x, NX), opf("MULTIPLY", px_y, NY))
    f = opf("FRACT", opf("DIVIDE", opf("SUBTRACT", s_w, RIB_S0 - RIB_HW), RIB_PITCH))      # 0 at a rib's south-east edge
    streak = remap(noise(26.0, 3.0, mapping=(1.0, 1.0, 0.08), offset=51.0), 0.40, 0.72, 0.0, 1.0)
    if name in RIB_TONES or name in ("lf_rib_x", "lf_gold_dk"):
        upslope = remap(f, 0.30, 0.62, 0.0, 1.0)                        # the plate's north-west half
        tarn = mul(mul(upslope, remap(streak, 0.0, 1.0, 0.35, 1.0)), min(0.85, g_rust * 0.9))
        cur = mix(tarn, cur, rgb(BC.RUST))
        rough_s = mixf(tarn, rough_s, 0.78)
        dirt = mul(mul(remap(f, 0.50, 0.64, 0.0, 1.0), remap(noise(9.0, 3.0, offset=57.0), 0.3, 0.7, 0.3, 1.0)), min(0.8, g_run))
        cur = mix(dirt, cur, rgb(BC.RUNOFF))
    elif name == "lf_core":
        groove = remap(f, 0.66, 0.76, 0.0, 1.0)                         # between the ribs
        sand = mul(mul(groove, remap(noise(7.0, 3.0, offset=61.0), 0.42, 0.78, 0.0, 1.0)), min(0.7, g_run * 0.8))
        cur = mix(sand, cur, rgb(BC.SAND))
        rough_s = mixf(sand, rough_s, 0.92)
        grime = mul(mul(groove, streak), min(0.7, g_rust * 0.9))
        cur = mix(grime, cur, rgb(BC.CAVITY))
    return cur, rough_s


def scorch_extra(inner):
    """SURFACE_EXTRA of the damaged variant: the floor stains, then soot round every SCORCH point (black, rough, not
    metallic), with a ragged edge."""
    def extra(T, name, kind, ctx, cur, rough_s, metal_s, W):
        cur, rough_s, metal_s = inner(T, name, kind, ctx, cur, rough_s, metal_s, W)
        if kind == "glass" or not SCORCH:
            return cur, rough_s, metal_s
        near = None
        for (p, r) in SCORCH:
            dist = T.nodes.new("ShaderNodeVectorMath")
            dist.operation = "DISTANCE"
            T.links.new(T.geo.outputs["Position"], dist.inputs[0])
            dist.inputs[1].default_value = (p[0] * PX, p[1] * PX, p[2] * PX)
            n_ = T.remap(dist.outputs["Value"], r * PX, r * 0.3 * PX, 0.0, 1.0)
            near = n_ if near is None else T.op("MAXIMUM", near, n_)
        so = T.mul(near, T.remap(T.noise(9.0, 3.0, offset=77.0), 0.3, 0.7, 0.35, 1.0))
        so = T.mul(so, 0.9)
        cur = T.mix(so, cur, T.rgb((0.05, 0.045, 0.04)))
        return cur, T.mixf(so, rough_s, 0.92), T.mixf(so, metal_s, 0.0)
    return extra


# ------------------------------------------------------------------------------------------------

PREVIEW_VIEWS = ((-60, 30, 4.2, (0.0, 0.3, 0.3)), (-130, 28, 4.2, (-0.3, 0.4, 0.3)), (-90, 85, 4.4, (0.0, 0.4, 0.2)),
                 (30, 30, 4.2, (0.3, 0.6, 0.3)), (130, 30, 4.2, (-0.3, 0.7, 0.3)))
REVIEW = dict(dist=6.8, target=(0.0, 0.35, 0.35),
              closeups=[("closeup_front", -70, 28, 4.0, 70, (0.0, 0.1, 0.3)), ("closeup_flank", -125, 26, 3.6, 70, (-0.6, 0.3, 0.3)),
                        ("closeup_game", -90, 50, 5.4, 60, (0.0, 0.3, 0.3))])

FC.setup(KEY, [("shell", shell), ("ribs", ribs), ("cabin", cabin), ("chute", chute), ("hangar", hangar), ("machinery", machinery),
               ("check", check_plan)],
         house="ORDOS", col=COL, spec=SPEC, kind=KIND, wear=WEAR, grime_w=GRIME_W, emit=EMIT, uv_scale=UV_SCALE,
         NODES=NODES, ANCHOR_DOC=ANCHOR_DOC, SHELL_MATS=RIB_TONES + ("lf_rib_x", "lf_gold_dk", "lf_core"), SHELL_STREAKS=leaf_streaks,
         FLUE_TOP=(-35.5, TANK[0][1], TANK[0][2] + TANK[2] + 5.6), MAT_GRIME=dict(FC.STYLES["ORDOS"]["settings"]["MAT_GRIME"], **MAT_GRIME),
         SURFACE_EXTRA=(scorch_extra if DAMAGED else (lambda f: f))(
             FC.floor_stains(drives=[EXIT_PATH, ((-14.0, 2.0), (-14.0, -18.0))], drive_r=7.0, grit=FC.STYLES["ORDOS"]["grit"])),
         REVIEW=REVIEW, PREVIEW_VIEWS=PREVIEW_VIEWS, PREVIEW_DIST=6.2, DETAIL=DETAIL)
BC.WEATHERING, BC.MOTTLE = 2.0, 2.0          # between the refinery v2 (1.6 / 1.8) and the Ordos barracks v3 (3.0)

def run_damaged():
    """--damaged: the variant is built into a folder of its own inside --out and then put beside the intact model as
    KEY_damaged.glb / KEY_damaged_lod1.glb (stats/KEY_damaged.json), so its root node keeps the model's name."""
    import shutil
    out = None
    if "--out" in sys.argv:
        i = sys.argv.index("--out") + 1
        out = sys.argv[i]
        sys.argv[i] = os.path.join(out, "_damaged")
    BC.main()
    if out:
        tmp = os.path.join(out, "_damaged")
        for sub, a, b in (("models/building", KEY + ".glb", KEY + "_damaged.glb"), ("models/building", KEY + "_lod1.glb", KEY + "_damaged_lod1.glb"),
                          ("stats", KEY + ".json", KEY + "_damaged.json")):
            src = os.path.join(tmp, sub, a)
            if os.path.exists(src):
                os.makedirs(os.path.join(out, sub), exist_ok=True)
                shutil.move(src, os.path.join(out, sub, b))
        shutil.rmtree(tmp, ignore_errors=True)
        log(f"the damaged variant: {os.path.join(out, 'models', 'building', KEY + '_damaged.glb')}")


if __name__ == "__main__":
    if DAMAGED:
        run_damaged()
    else:
        BC.main()
