"""Surface finishes for the porcelain workshops and iron foundries."""


def palette(house):
    heavy = house == 1
    skin = "584d44" if heavy else "f4e1b4"
    shade = "443930" if heavy else "c5ae85"
    paint = "daac9a" if heavy else "bfd1ed"
    return dict(west_shell=(skin, .75, .21, "steel"),
                east_shell=(shade, .77, .23, "steel"),
                west_paint=(paint, .69, .11, "team"),
                east_paint=(paint, .71, .12, "team"),
                airfoil=("5a4031" if heavy else "b4a68f", .69, .31, "steel"),
                visor=("162934", .41, .18, "glass", .127, "40809a"),
                louvre=("324a58", .59, .38, "steel"),
                sill=("574431", .79, .19, "steel"),
                buttress=("6d5847" if heavy else "7d6a53", .69, .39, "steel"),
                shoulder=("99734c" if heavy else "98896a", .65, .41, "steel"),
                bearing=("342c27", .78, .32, "steel"),
                join=("ae9167" if heavy else "ac8958", .61, .47, "steel"),
                ceramic=("f4e4bc", .72, .11, "paint"),
                coaming=("77492b", .57, .51, "steel"),
                shield=("a88964", .69, .26, "steel"),
                slag=("494140", .77, .37, "steel"),
                rake=("84593a", .58, .48, "steel"),
                brushed=("d1b480", .61, .52, "steel"),
                suspension=("62513b", .71, .27, "steel"),
                hearth=("e5883b", .62, .13, "glass", .327),
                step=("c5a070" if heavy else "f4e7c7", .76, .12, "paint"))


def unwarp(bay, x, y):
    """Invert the design sweep for shading in material space, across UV seams."""
    import numpy as np
    u, v = x, y
    if bay.house == 0:
        for _ in range(8):
            inside = u if bay.open_bay else 1.-u
            v = y + .11*np.sin(np.pi*v)*np.sin(.96*np.pi*inside)
            u = x - (.037 if bay.open_bay else -.037)*np.sin(np.pi*u)*np.sin(2*np.pi*y)
    elif not bay.open_bay:
        for _ in range(6):
            u = x - .043*np.sin(np.pi*u)*np.sin(np.pi*v)
    return u, v


def coverage(bay, u, v):
    """Signed distance to the enamel. Both sides of the boundary see the same chips."""
    import numpy as np
    s, t = u*40., v*24.
    if bay.house == 0:
        if not bay.open_bay:
            s = 40.-s
        # The pale bands taper above the eaves and turn into the centre flashing.
        end = 26. if bay.open_bay else 33.
        rail = np.minimum.reduce([s-5., 8.-s, t-2., 20.-t])
        reach = np.clip((s-4.)/(end-4), 0., 1.)
        width = 1.49-.74*reach
        rings = width-np.abs(np.minimum(np.abs(t-8.), np.abs(t-17.)))
        return 1.4*np.maximum(rail, np.minimum.reduce([rings, end-s, s-4.]))
    # Broken lengths of red oxide run right up to the ribs. Keeping the
    # cut lines on the panel boundaries makes each section part of the skin.
    if bay.open_bay:
        a = np.minimum.reduce([s-8.29+.48*t, 15.41-s-.22*t, 5.19-t, t-.72])
        b = np.minimum.reduce([s-6.12, 8.44-s, 17.-t, t-8.37])
        c = np.minimum.reduce([s-23.35, 25.11-s, 15.01-t, t-10.])
        return 1.35*np.maximum.reduce([a, b, c])
    middle = np.minimum(s-17., 23.-s)
    span = np.maximum.reduce([np.minimum(t-.837, 4.65-t),
                              np.minimum(t-10.04, 13.78-t),
                              np.minimum(t-15.09, 18.33-t)])
    a = np.minimum.reduce([middle, span, 23.73-s-.726*(t % 5.)])
    b = np.minimum.reduce([s-6., 8.16-s, 4.84-t, t-.995])
    return 1.32*np.maximum(a, b)


def finish(bays, lookup, ids, pos, ao, lattice, field, colour, tint, rough, metal):
    """Baked colour, metal, roughness and normal relief on the curved cladding."""
    import numpy as np
    from reimagined_ordos_hangar import coordinates
    from reimagined_house_hangars import joints

    def ease(t, a, b):
        s = np.clip((t-a)/(b-a), 0., 1.)
        return s*s*(3.-2.*s)

    def mix(a, b, t):
        a, b = np.asarray(a, np.float32), np.asarray(b, np.float32)
        return a + (b-a)*t[:, None]

    def group(*names):
        return np.isin(ids, [lookup[n] for n in names if n in lookup])

    heavy = bays[0].house == 1
    relief = np.zeros_like(ao)
    # Vertical sand streaks run through the cut surfaces of the rocks.
    stone = group("sunstone", "mesa", "redstone")
    if np.any(stone):
        p = pos[stone]*32.
        x, y, z = p.T
        wash = field(lattice, p[None, ...], (.69, .611, 3.91), 46)[0]
        sand = field(lattice, p[None, ...], (.184, .244, .146), 21)[0]
        strata = field(lattice, p[None, ...], (2.31, 2.67, .82), 39)[0]
        q = z-.214*x+.17*y+.56*strata+.17*wash+.143*sand
        layer = np.sin(q*1.17+.44*np.sin(q*2.563))
        vein = ease(-layer+.24*sand, .73, 1.21) * ease(strata-.64*wash, -.68, .51)
        pigment = mix((.463, .265, .168), (.967, .632, .341),
                      np.clip(.38+.147*layer+.185*strata+.176*wash+.19*sand-.254*vein, 0, 1))
        pigment = mix(pigment, (.859, .582, .373), .46*(1.-ease(z+strata, .68, 4.1)))
        colour[stone] = pigment*(.48+.52*ao[stone, None])
        metal[stone] = .012
        rough[stone] = np.clip(.886+.064*sand+.071*vein, .79, .955)
        relief[stone] = .16*sand+.086*layer-.19*vein+.084*wash
    # Grime and warm highlights on bevels, edge bindings, pressure castings
    # and the yard. Keep the blue glass, lamps and moving gear separate.
    for name, dark, sun, alloy in (
            ("ceramic", (.553, .427, .317), (1., .941, .738), .11),
            ("step", (.334, .239, .169) if heavy else (.624, .468, .272),
             (.904, .664, .397) if heavy else (1., .962, .794), .232),
            ("join", (.284, .158, .081), (.967, .807, .53), .426),
            ("coaming", (.164, .128, .093), (.693, .461, .276), .46),
            ("shoulder", (.174, .128, .082), (.834, .642, .397), .47),
            ("buttress", (.136, .111, .094), (.682, .508, .344), .426),
            ("bearing", (.103, .096, .078), (.379, .286, .184), .36),
            ("louvre", (.054, .081, .119), (.337, .443, .503), .426),
            ("brushed", (.319, .211, .104), (.968, .796, .511), .48),
            ("slag", (.127, .099, .088), (.479, .376, .304), .376),
            ("shield", (.238, .194, .147), (.843, .683, .48), .282),
            ("rake", (.158, .109, .073), (.583, .471, .344), .436)):
        if name not in lookup:
            continue
        take = ids==lookup[name]
        if not np.any(take):
            continue
        p = pos[take][None, ...]*32.
        noise = field(lattice, p, (1.37, 1.71, 2.97), 21)[0]
        grain = field(lattice, p, (.19, 1.016, .284), 32)[0]
        wear = field(lattice, p, (.74, .82, .45), 10)[0]
        value = .608 + .23*noise + .171*grain + .244*wear
        if heavy:
            # The raised edges of the armoured ribs abrade to warm steel.
            value += .104
        if name in ("ceramic", "step", "brushed"):
            value += .127
        if name == "step":
            # Broad marks along the threshold, with less dust under the lip.
            x, y = p[0, :, :2].T
            s = np.abs((x-bays[0].start[0])*np.cos(bays[0].yaw)+(y-bays[0].start[1])*np.sin(bays[0].yaw))
            value += .183*(1.-ease(np.abs(s-7.03)+.211*grain, .42, 1.72))
        pigment = mix(dark, sun, np.clip(value, 0, 1))
        colour[take] = pigment*(.51+.49*ao[take, None])
        metal[take] = alloy+.098*wear-.043*noise
        rough[take] = .799-.262*alloy+.082*grain+.073*noise
        relief[take] = .085*grain+.153*wear

    for bay in bays:
        names = ("east_shell", "east_paint", "airfoil") if bay.open_bay else ("west_shell", "west_paint")
        take = group(*names)
        if not np.any(take):
            continue
        p = pos[take]*32.
        x, y = coordinates(bay, p[:, 0], p[:, 1])
        u, v = unwarp(bay, x.astype(np.float32), y.astype(np.float32))
        across = u*(bay.radius+bay.rise)*np.pi*.5
        length = v*bay.length
        sheet = np.stack((across, length, p[:, 2]), axis=-1)[None, ...]
        def noise(a, b, seed):
            return field(lattice, sheet, (a, b, 13.), seed+17*int(bay.open_bay))[0]

        cloud = noise(6.11, 6.46, 6)
        patch = noise(2.07, 2.836, 12)
        scale = noise(.61, .78, 4)
        grit = noise(.146, .229, 2)
        streak = noise(4.69, .413, 33)
        scour = noise(2.47, .119, 17)
        grain = .47*cloud+.31*patch+.183*streak+.17*scale
        pale = ease(.46*scale-.32*grain+.18*grit-.27*streak, .137, .62)
        flakes = ease(.53*scale+.433*grit+.29*streak+.32*grain, .421, .763)
        rust = ease(.31*grit+.319*scale+.453*patch+.42*cloud, .19, .72)
        wear = .092*grit+.087*scour+.144*streak+.284*grain
        inner = u if bay.open_bay else 1.-u
        near = 1.-ease(inner+.012*streak, .04, .229)
        # Float32 sin(pi) is just below zero on the last row of eave texels.
        sunny = np.maximum(0., np.sin(np.clip(u, 0., 1.)*np.pi))**.873
        # Draw the standing seam, the worn land and the sand on its lee
        # side in the same coordinates used to press the geometric rib.
        line = np.zeros_like(v)
        drift = np.zeros_like(v)
        shine = np.zeros_like(v)
        heads = np.zeros_like(v)
        drip = np.zeros_like(v)
        for k, j in enumerate(joints(bay)):
            offset = length-j*bay.length/24
            foot = .73 if heavy else .33
            line += 1.-ease(abs(offset), foot-.04, foot+.35+.124*grit)
            drift += ease(offset, foot-.04, foot+.15)*(1.-ease(offset, foot+.19, foot+1.23+.46*patch))
            shine += (1.-ease(abs(offset+.65+foot), .033, .63))*ease(.23*patch+.29*streak, -.39, .44)
            station = (across + .71*k) % (3.99 if heavy else 4.72)
            track = offset+foot+.56
            dist = np.hypot(station-1.89, track)
            heads += 1.-ease(dist, .064, .213 if heavy else .163)
            drip += (1.-ease(abs(track+.084*scale), .019, .236))*ease(station, .19, 1.83)*(station<1.88)
        # A continuous wear field, including the areas under the pigment.
        if heavy:
            # Hot rolled sheet with a lighter, abraded crown.
            high = np.exp(-((u-.391-.127*v)/.211)**2)
            value = np.clip(.19+.307*sunny+.191*high+.143*grain+.112*scale+.093*shine, 0., 1.)
            if bay.open_bay:
                value *= .941-.159*ease(u, .55, .81)
            body = mix((.193, .168, .143), (.687, .587, .473), value)
            body = mix(body, (.661, .351, .182), .531*rust)
            body = mix(body, (.703, .573, .428), .239*pale+.142*shine)
            body = mix(body, (.147, .118, .096), .74*flakes)
            alloy = .337+.06*sunny-.126*rust
            primer = mix((.226, .176, .152), (.876, .688, .553), np.clip(.536+wear+.07*high, .2, .88))
        else:
            # Sun-scoured ceramic cools to a steely tan behind the air intake.
            high = np.exp(-((u-.371-.191*v)/.219)**2)
            value = np.clip(.296+.418*sunny+.216*high+.097*grain+.046*scale+.183*shine, 0., 1.)
            if bay.open_bay:
                value *= 1.-.541*ease(u+.021*streak+.021*cloud, .355, .731)*ease(v+.036*scale, .04, .536)
            body = mix((.466, .394, .294), (1., .996, .844), value)
            body = mix(body, (.968, .838, .548), .252*pale)
            body = mix(body, (.584, .307, .126), .394*rust)
            body = mix(body, (.27, .218, .171), .658*flakes)
            alloy = .117+.069*(1.-sunny)+.116*flakes
            primer = mix((.228, .252, .337), (.866, .957, .989), np.clip(.516+wear+.051*high, .14, .87))
        enamel = coverage(bay, u, v)
        edge = enamel+.11*scale+.128*grit+.132*cloud
        paint = ease(edge, -.14, .162)*(1.-.77*flakes)
        # A fine unpainted land catches sand and scouring at the paint edge.
        border = 1.-ease(abs(edge+.309), .059, .231)
        body = mix(body, (.159, .133, .107) if heavy else (.624, .428, .225), border*.487)
        if "airfoil" in lookup and bay.open_bay:
            hood = ids[take]==lookup["airfoil"]
            paint[hood] = 0.
            body = mix(body, (.203, .179, .162) if heavy else (.451, .454, .412), .56*hood)
        body = mix(body, primer, paint)
        body = mix(body, (.147, .116, .092), .44*near)
        body = mix(body, (.811, .617, .382), drift*(.285+.133*scale))
        body = mix(body, (.452, .199, .071), .361*drip)
        body = mix(body, (.195, .147, .076), heads*.839)
        body *= (1.+.04*grit+.039*scour+.052*grain-.421*line-.109*rust)[:, None]
        colour[take] = body*(.723+.277*ao[take, None])
        tint[take] = paint*(.997-.173*rust-.107*drift-.043*line)
        rough[take] = np.clip(.749+.095*scale+.123*rust-.081*shine+.07*grit, .474, .931)
        metal[take] = alloy*(1.-.54*paint)
        relief[take] = .079*scour+.113*scale-.337*flakes+.158*drift-.289*line-.371*heads+.169*shine
    return relief
