"""Wind erosion and deposited sand for the industrial building atlases.

All distances in this pass are in footprint pixels. Flow continues over UV cuts.
Only baked material channels change, including the relief and gloss of the deposits.
"""


class Sand:
    def __init__(self, floor, house):
        self.floor = floor
        self.offset = 9 + house * 7 + (12 if floor == "LIGHT" else 0)
        self.reflectance = (1, .34, .57)[house] if floor == "LIGHT" else 1

    def __call__(self, point, normal, ao, edge, solid, livery, lattice, colour, rough, metal):
        import numpy as np
        from reimagined_industrial import _field

        def smooth(x, start, end):
            a = np.clip((x - start) / (end - start), 0, 1)
            return a * a * (3 - 2 * a)

        def tint(target, amount):
            colour[:] += (np.asarray(target, np.float32) - colour) * amount[..., None]

        p = point * 32
        x, y, z = p.transpose(2, 0, 1)
        nx, ny, nz = normal.transpose(2, 0, 1)
        sky = smooth(nz, .06, .98)
        wind = .8 * nx - .6 * ny
        top = smooth(z, 8, 41)
        porous = solid * (1 - .68 * livery)
        flow = np.stack((.6 * x + .8 * y, .8 * x - .6 * y, z), axis=-1)
        stain = _field(lattice, p, (6.2, 7.7, 5.2), self.offset)
        streak = _field(lattice, flow, (1.14, 14.3, 1.57), 46)
        trail = _field(lattice, p, (1.49, 1.49, 13.8), 52)
        grains = _field(lattice, p, .64, 59)

        # Dry porous cladding has a broad diffuse response, even between
        # fittings. Preserve the depth of the recesses and the working floor.
        grade = 1 - (1 - self.reflectance) * smooth(z, 2, 15)
        bounce = grade * porous * smooth(ao, .1, .77) * smooth(nz, -.62, 0) * (.5 + .5 * top)
        tint((1, .92, .792), bounce * .22)
        colour[:] += (solid * grade * (.095 * sky + .041) * smooth(ao, .18, .85))[..., None]
        # Sun-bleached crowns and the dull face turned into the prevailing wind.
        gust = .32 * stain + .39 * streak + .29 * grains
        erosion = smooth(.72 * sky + .49 * wind + .39 * edge + gust, .04, 1.23)
        scour = porous * grade * (.32 + .68 * top) * (.36 + .64 * ao) * erosion
        tint((1, .923, .781), .33 * scour)
        # Mineral streaks below exposed seams. Keep direct light emitters,
        # open louvres and glazing clear, including the assembly bay interior.
        runs = smooth(trail + .38 * stain + .23 * grains, .19, .85)
        oxide = (1 - sky) * (.13 + .39 * top) * runs * porous
        tint((.48, .286, .151), oxide)

        # Vary deposits at the foot of the wall and on the lee side of raised ribs.
        foot = 1 - smooth(z + 4.7 * gust, 1, 13.7)
        pocket = smooth(1 - ao, .035, .6) * smooth(ao, .1, .53)
        shelf = (.4 + .6 * sky) * pocket
        dust = (.08 + .42 * foot + .19 * sky + .61 * shelf) * (1 - .24 * wind)
        dust *= smooth(.41 + gust - .28 * edge, -.13, .82)
        dust *= (.65 + .35 * grade) * porous * smooth(ao, .07, .46) * smooth(nz, -.7, .07)
        dust = np.minimum(.77, dust)

        # Thin, uneven fans of windblown sediment. Their leading edges catch
        # on raised seams and their tails break into streaks well past the seam.
        sweep = _field(lattice, flow, (3.45, 16.4, 3.2), self.offset + 13)
        bank = smooth(sweep + .48 * gust + .54 * pocket + .29 * foot, .23, .79)
        bank *= porous * (.32 + .68 * sky) * (.59 + .41 * grade) * smooth(ao, .13, .57)
        dust += (.85 - dust) * bank * .81
        # An intermittent salt line, following ground level rather than the UV.
        line = smooth(z + 4.12 * gust + 1.57 * stain, 1, 5.7)
        line *= 1 - smooth(z + 4.12 * gust + 1.57 * stain, 4.4, 7.8)
        tint((.55, .341, .198), .47 * line * porous * (1 - sky))

        # Vehicles polish two broad, broken paths through the loose sand.
        if self.floor == "HEAVY":
            across, along, half_width = (x - y + 25.6) * .707107, (x + y - 25.6) * .707107, 9.7
        else:
            across, along, half_width = (x + y - 32) * .707107, (y - x - 32) * .707107, 5.8
        path = np.abs(np.abs(across + .79 * gust) - half_width)
        apron = (1 - smooth(z, 1, 1.9)) * sky * (1 - smooth(along, -35, -7))
        traffic = apron * (1 - smooth(path, 1.1, 4.3)) * (.67 + .31 * stain + .24 * grains) * porous
        dust *= 1 - .91 * traffic
        tint((.43, .352, .272), .54 * traffic)
        tint((.867, .654, .393), dust)
        colour[:] += (bank * (.076 + .113 * streak))[..., None]
        colour[:] += (porous * (.065 * grains + .093 * stain + sky * .095 * streak))[..., None]
        rough[:] += (.69 - rough) * scour + (.9 - rough) * dust - .25 * traffic
        metal[:] *= 1 - .9 * dust
        return .29 * dust + grains * (.19 * dust + .073 * scour) + .17 * bank - .081 * traffic


class Foundry(Sand):
    """Deposits in the sheltered grooves, scoured faces and hot flue stains.

    Everything is baked into the same atlas as Sand. The roof and the movable
    mechanisms share the weathering field even when split across UV islands.
    """

    def __init__(self, house):
        super().__init__("HEAVY", house)
        self.reflectance = (0.89, 0.34, 0.62, 0.39, 0.58)[house]
        self.porcelain = house == 0
        self.cupolas = house == 2
        self.stacks = []

    def __call__(self, point, normal, ao, edge, solid, livery, lattice, colour, rough, metal):
        import numpy as np
        from reimagined_industrial import _field

        def smooth(x, start, end):
            a = np.clip((x - start) / (end - start), 0, 1)
            return a * a * (3 - 2 * a)

        def deposit(rgb, amount):
            colour[:] += (np.asarray(rgb, np.float32) - colour) * amount[..., None]

        # Fired pigment and copper keep their hue under a thin film of grit.
        undercoat = colour.copy()
        baked = smooth(undercoat[..., 0] - undercoat[..., 2], 0.24, 0.61) * solid * (1 - livery)
        base = super().__call__(point, normal, ao, edge, solid, livery, lattice, colour, rough, metal)
        p = point * 32
        x, y, z = p.transpose(2, 0, 1)
        u, v = (x - y + 25.6) * 0.707107, (x + y - 25.6) * 0.707107
        nz = normal[..., 2]
        sky = smooth(nz, -0.04, 0.82)
        porous = solid * (1 - 0.73 * livery)
        flow = np.stack((0.56 * x + 0.83 * y, 0.83 * x - 0.56 * y, z), axis=-1)
        mass = _field(lattice, flow, (6.61, 11.38, 4.27), self.offset + 7)
        scale = _field(lattice, p, 2.4, self.offset + 17)
        grain = _field(lattice, p, 0.51, self.offset + 8)
        pits = _field(lattice, p, 0.26, self.offset + 23)
        scour = _field(lattice, flow, (0.86, 8.07, 1.02), self.offset + 33)
        streaks = _field(lattice, p, (0.83, 0.87, 13.4), self.offset + 41)
        broken = 0.5 * scale + 0.32 * grain + 0.23 * pits
        foot = 1 - smooth(z + 2 * mass + 3 * broken, 1.3, 14)
        # Pigment is thin on the windward faces. Weather paints and metals,
        # leaving the glazing and luminous elements intact.
        stone = smooth(mass * 0.74 + broken + scour * 0.37 + 0.11 * sky, 0.06, 0.65) * porous
        deposit((0.971, 0.767, 0.526), stone * (0.22 + 0.25 * sky))
        dry = smooth(0.43 * scour + 0.44 * scale + 0.23 * pits + 0.43 * edge, 0.21, 0.76) * porous
        deposit((0.89, 0.731, 0.528), dry * 0.43)
        dark = smooth(0.23 * mass + 0.68 * broken - 0.42 * streaks, 0.04, 0.61) * porous
        vertical = smooth(0.54 * streaks + 0.29 * mass + 0.35 * grain, 0.09, 0.77) * (1 - sky)
        flake = smooth(0.41 * grain + 0.53 * pits + 0.23 * mass + 0.48 * edge - 0.2 * ao, 0.37, 0.79)
        rust = porous * np.minimum(0.81, 0.38 * dark + 0.38 * vertical + 0.44 * flake)
        deposit((0.342, 0.201, 0.105), rust)
        # Keep the nozzles sooty. The leeward side of each stack also stains
        # the roof under it. The two plumes can share a trail but not a seam.
        soot = np.zeros_like(ao)
        for sx, sy, foot_z, top in self.stacks:
            du, dv = u - sx, v - sy
            radius2 = du * du + dv * dv
            below = smooth(z, foot_z - 9, foot_z - 2) * (1 - smooth(z, foot_z + 3, foot_z + 9))
            wake = (
                (1 - smooth(np.abs(dv + 0.22 * du + 1.52 * scale), 0.9, 5.63))
                * smooth(du, -4, 1)
                * (1 - smooth(du, 5, 14))
            )
            outlet = smooth(z, top - 12 + 2 * broken, top - 1) * (1 - smooth(radius2, 10, 19))
            scorching = (1 - smooth(radius2, 11, 56)) * 0.78 + 0.32 * wake
            soot = np.maximum(soot, np.maximum(scorching * below, outlet))
        deposit((0.156, 0.128, 0.097), np.clip(soot * (0.72 + 0.41 * broken) * porous, 0, 0.84))
        # Wind-drifted sand has a pale crest, a rusty bed and an irregular
        # termination. Keep the centre of the travelled apron swept.
        lee = smooth(1 - ao, 0.051, 0.61) * smooth(ao, 0.03, 0.38)
        verge = smooth(np.abs(u), 12, 23)
        fill = foot * (0.27 + 0.63 * verge) + (0.39 + 0.52 * sky) * lee + sky * 0.13
        bank = smooth(fill + 0.42 * mass + 0.78 * broken + 0.32 * scour - 0.28 * edge, 0.32, 1.12)
        bank *= porous * smooth(nz, -0.53, 0.1) * smooth(ao, 0.05, 0.54)
        deposit((0.744, 0.487, 0.281), bank * 0.79)
        crest = smooth(0.29 * scour + 0.39 * grain + 0.38 * scale + bank, 0.72, 1.46)
        deposit((0.979, 0.774, 0.518), bank * crest * 0.69)
        colour[:] *= (1 + (0.089 * mass + 0.127 * grain + 0.091 * pits + 0.087 * scour - 0.16 * vertical) * porous)[
            ..., None
        ]
        weight = baked * (0.59 - 0.37 * bank) * (1 - 0.82 * np.minimum(soot, 1))
        if self.porcelain:
            glaze = smooth(undercoat.min(axis=-1), 0.55, 0.9) * solid * (1 - livery)
            weight += 0.31 * glaze * (1 - 0.76 * bank) * (1 - np.minimum(soot, 1))
        colour[:] += (undercoat - colour) * weight[..., None]
        if self.cupolas:
            # Exposed copper greens first on the leeward side of each dome.
            # Keep the transition irregular, leaving the forward edge gold.
            axis = u + 8.42
            high = z + 0.39 * axis + 1.3 * broken + 0.76 * mass + 0.31 * scour
            oxide = smooth(high, 63.1, 68.3) * smooth(z, 60.8, 63.4)
            oxide *= (1 - smooth(abs(axis), 8.3, 10.6)) * porous * (1 - 0.27 * edge)
            deposit((0.095, 0.51, 0.409), oxide * 0.87)
        # Matte patches alternate with bright exposed edges.
        eroded = np.minimum(0.93, 0.22 + foot * 0.34 + stone * 0.36 + rust * 0.61 + dry * 0.25 + bank * 0.74)
        eroded *= solid * (1 - 0.64 * livery) * (1 - 0.32 * edge)
        rough[:] += (0.94 - rough) * eroded
        metal[:] *= 1 - 0.82 * eroded
        return base + 0.39 * bank - 0.25 * rust + (0.23 * pits + 0.24 * grain + 0.12 * scale + 0.31 * scour) * porous
