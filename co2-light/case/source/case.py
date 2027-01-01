#!/usr/bin/env python3
"""The case of the CO2 light: four printed parts for an ordinary FDM printer (0.4 mm nozzle, PETG, no supports) and four screws M2 x 6.

  body        wall, light chamber, rim with the scale, posts for the board            prints upside down
  light ring  white, 1.0 mm thin where it glows                                       prints upside down
  lid         the button: a disc with a sloping rim, feet, and two soft springs       prints upside down
  base        floor with the sensor's collar and four snap arms                       prints as it stands

How it goes together: the body lies on its face, then lid, light ring, board. Four short screws hold the board in the body.
The base clicks on last. A coin in the slot beside the USB socket lifts it off again.

How the base holds. Four arms lie along its wall and bend sideways, in the plane of the layers. Their hooks catch in four windows
of the body's skirt. When it is closed the arms are relaxed: skirt and wall take what pushes sideways, the edge takes what
presses down, and a key in front keeps the base from turning or going on the wrong way round. Skirt and key guide the base
before its collar reaches the sensor.

What a finger does. The board hangs from the body's inner wall, and that is joined to the outer wall in front only, because the light
ring goes in everywhere else. So four supports in the base stand 0.2 mm under the board. A press on the lid goes through
the board into them and on to the desk, long before the board could sink onto the collar.

How the lid works. The hole in the body gets wider below, at 45 degrees, and so does the lid. The lid is put into the body
from inside, before the board. Two soft springs that stand on the board push it up into the slope: that centres it, holds it
flat and keeps it quiet. Its rim is 1.2 mm wider than the hole all round, so it can't leave while the board is in place.
A press tips it over its two front feet, and the plunger pushes the switch. The plunger hangs on a thin beam, so that it can give
way: the lid comes to rest on one foot right behind the switch before the switch gets more than it may take. With the two feet
in front that makes a tripod, so a finger that lands far to the right or left still makes it click.

  python case.py board.step                the checks (case_fit.py)
  python case.py board.step --faults       builds five wrong cases and looks whether the checks catch them
  python case.py board.step --files DIR    writes STL, STEP and 3MF
Needs cadquery, and manifold3d for the checks. Millimetres; x to the right, y to the back (plug), z up. The board's underside
is at 12.5; the case stands on feet from -0.1 to 2.9. Heights that matter are whole layers of 0.2 mm from the side that lies on the printer.
"""

import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, "..", "calc")]
sys.dont_write_bytecode = True
import cadquery as cq  # noqa: E402
import geometry as g  # noqa: E402

# ---- heights
FLOOR, ZB, ZT, TOP = 2.9, 12.5, 14.1, 23.9  # underside of the case; board: underside, top; top of the case
SEAM = 14.1  # the base ends here, the body's outer wall begins
SCREW = 6.0  # length of the screws under their heads
FEET = 3.0  # rubber feet, stuck on
# ---- radii
RI, RO = g.R_IN, g.R_OUT  # wall 32.0 to 34.5
SK0, SK1, SKZ = 31.4, 32.85, 5.3  # the body's skirt goes down inside the base's wall: radii, lower edge
WALL0 = 33.1  # inside of the base's wall
CH0, CH1 = 22.8, 24.6  # inner wall of the light chamber, 1.8 mm: thick, so that little light gets through
GLOW0, GLOW1 = 25.3, 30.6  # the slot that the light ring shows through
HOLE = 18.4  # the lid's hole
POST_IN = 18.8  # the posts for the screws come no closer to the middle than this, 0.4 mm behind the edge of the hole
A_L = 134.0  # half the arc of the light ring, degrees from the back
PLAY = 0.25  # on each side, between parts that slide into each other
# ---- the base's snap arms
ARM_T, ARM_L, ARM_R, ARM_TOP = 1.6, 17.0, 31.15, 10.1  # thickness; root to hook; radius of the outer face; height it ends at
HOOK, HOOK_W, HOOK_A = 1.05, 5.0, (36, -36, 144, -144)  # how far a hook stands out; width; where they are, degrees from the back
LEAD, HOLD = 30.0, 45.0  # slopes of the hook against the way in: going on, coming off
HOOK_Z = 6.65  # where the hook begins
BAR = 6.7  # upper edge of the bar that the hook catches under; the hook has 0.2 mm of air there
USB_W = 14.4  # width of the opening for the plug
KEY = 3.0  # width of the key in front
SLOT = (19.0, 33.0)  # slot for a coin, degrees from the back: 3 mm away from the opening for the plug, close to a hook
EDGE_BELOW, EDGE_ABOVE = 4.5, 3.4  # radii of the round edges of the case
MARK, MARK_DEEP = (0.0, -13.5), 0.4  # the SheetsData mark in the underside: half way between the sensor's opening and the front foot, clear of supports and arms
SHADE = (30.2, 31.1, 17.0)  # a curtain on the light ring, above the USB socket, that keeps the light in: radii, half its arc in degrees
PADS, PAD_R, PAD_AIR = [(5.6, 17.4), (-5.6, 17.4), (10.2, -10.0), (-10.2, -10.0)], 1.5, 0.2  # supports under the board, where it has no parts
# ---- the lid
LID, PLATE = 18.05, 1.6  # radius of what you see; thickness
LID_TOP = TOP - 0.2  # a little lower than the rim: lying on its face, the light doesn't press its own button
RIM, RIM_DEEP = 19.6, 0.4  # the sloping rim ends here, 1.2 mm outside the hole; near its edge it is this much thicker than the plate
NOTCH = 2.9  # radius of the room that the rim leaves for a post; it stays behind the edge of the hole, so nobody sees it
SLOPE = HOLE + TOP - 0.8  # the body's slope is r + z = SLOPE
GAP_PLUNGER, GAP_STOP, GAP_FRONT = 0.4, 1.0, 0.4  # plunger to switch; the stop behind it, the front feet to the board
SWITCH_H = 1.6  # B3U-1000P, +0.15 / -0.10
STOP, STOP_X, STOP_Y = (0.0, 18.0), 3.2, 2.0  # the stop for a hard press: middle, width, depth
WALL, WALL_SLANT, GAP_WALL = (13.8, 1.8, 2.6, 16.0), 0.1, 1.8  # two walls carry the beam: x at the back, thickness, y from, to; if somebody leans on the lid they reach the board too
BEAM_T, BEAM_GAP, BEAM_Y0, BEAM_Y1, SPREAD = 0.8, 3.2, 5.0, 15.8, 0.8  # the flat beam between them that carries the plunger, and a rib along it
WEB = (2.6, 4.2, 17.3)  # a wall across, in front of the beam: it keeps the lid stiff where a finger lands; y0, y1, lower edge
LOW_R = 22.3  # nothing under the lid is wider than this
BEAM_K, BEAM_STRAIN, LID_STRAIN = 4.5, 1.18, 0.052  # from lid_fe.py: N/mm; % strain for each millimetre the beam gives; % strain in the plate for each newton on the lid
TIP = (1.2, 3.2)  # the plunger
FRONT = [(-7.0, -15.2), (7.0, -15.2)]
SPRING_T, SPRING_W, SPRING_A, PRELOAD = 0.5, 6.0, 52.0, 0.3  # thickness, width, degrees from upright, how far they are pushed in
SPRINGS = [(-12.8, 0.8), (12.8, 0.8)]  # where they stand on the board, outside the slot round the sensor's island
DOT = (0.0, 12.0)  # press here


def cyl(r, z0, z1, x=0.0, y=0.0):
    return cq.Workplane("XY", origin=(x, y, z0)).circle(r).extrude(z1 - z0)


def cone(r0, r1, z0, z1, x=0.0, y=0.0):
    return cq.Workplane("XY", origin=(x, y, z0)).circle(r0).workplane(offset=z1 - z0).circle(r1).loft()


def box(x0, y0, z0, x1, y1, z1):
    w = cq.Workplane("XY", origin=((x0 + x1) / 2, (y0 + y1) / 2, z0))
    return w.rect(x1 - x0, y1 - y0).extrude(z1 - z0)


def square(w, r, z0, z1):
    return cq.Workplane("XY", origin=(0, 0, z0)).rect(w, w).extrude(z1 - z0).edges("|Z").fillet(r)


def turn(profile, a0=0.0, a1=360.0):
    """A profile of (r, z) points turned about the middle, from a0 to a1 degrees clockwise from the back. A pair of points is an arc: middle, end."""
    w = cq.Workplane("XZ").moveTo(*profile[0])
    for p in profile[1:]:
        w = w.threePointArc(*p) if isinstance(p[0], tuple) else w.lineTo(*p)
    s = w.close().revolve(a1 - a0, (0, 0, 0), (0, 1, 0))
    return s.rotate((0, 0, 0), (0, 0, 1), 90 - a1)


def tube(r0, r1, z0, z1, a0=0.0, a1=360.0):
    return turn([(r0, z0), (r1, z0), (r1, z1), (r0, z1)], a0, a1)


def shoulder(z, radius, up):
    """A round edge of the case that prints without supports: it leaves the printer's bed at 45 degrees and runs into the wall without a corner.
    The point where it starts at height z, and the arc from there; up is 1 for an edge below, -1 for one above."""
    p = [(RO - radius * (1 - math.cos(math.radians(b))), z + up * radius * (math.sin(math.pi / 4) - math.sin(math.radians(b)))) for b in (45, 22.5, 0)]
    return p[0], (p[1], p[2])


def at(r, a):
    """The point at radius r, a degrees clockwise from the back."""
    return r * math.sin(math.radians(a)), r * math.cos(math.radians(a))


# ---------------------------------------------------------------- the scale


def bow(x, y, r, a0, a1, n=6):
    """Points along an arc, for the letters."""
    return [(x + r * math.cos(math.radians(a0 + (a1 - a0) * i / n)), y + r * math.sin(math.radians(a0 + (a1 - a0) * i / n))) for i in range(n + 1)]


LETTERS = {  # middle lines of the strokes, 3 mm high; the widths are in WIDE
    "0": [[*bow(1.0, 2.25, 0.65, 0, 180), *bow(1.0, 0.75, 0.65, 180, 360), (1.65, 2.25)]],
    "1": [[(0.6, 2.35), (1.15, 2.9), (1.15, 0.1)]],
    "2": [[*bow(1.0, 2.25, 0.65, 170, -35), (0.35, 0.1), (1.7, 0.1)]],
    "4": [[(1.25, 0.1), (1.25, 2.9), (0.25, 0.9), (1.75, 0.9)]],
    "C": [[*bow(1.0, 2.25, 0.65, 15, 180), *bow(1.0, 0.75, 0.65, 180, 345)]],
    "O": [[*bow(1.0, 2.15, 0.75, 0, 180), *bow(1.0, 0.85, 0.75, 180, 360), (1.75, 2.15)]],
    "low 2": [[*bow(0.8, 0.9, 0.5, 170, -35, 5), (0.3, -0.65), (1.35, -0.65)]],
    "p": [[(0.35, 2.0), (0.35, -0.8)], [(0.35, 1.05), *bow(1.0, 1.35, 0.65, 180, 0), *bow(1.0, 0.75, 0.65, 0, -180), (0.35, 1.05)]],
    "m": [[(0.35, 2.0), (0.35, 0.1)], [*bow(0.875, 1.475, 0.525, 180, 0), (1.4, 0.1)], [*bow(1.925, 1.475, 0.525, 180, 0), (2.45, 0.1)]],
}
WIDE = {"low 2": 1.6, "m": 2.8, " ": 1.0}  # the others are 2 wide
STROKE, DEEP = 0.55, 0.4
STEP = 2.4  # from figure to figure: a wall as wide as the nozzle stays between two of them
TEXT_R = 21.35  # the middle of the letters
TICK = (23.78, 24.6, 0.55)  # from, to, width: clear of the number below and of the slot for the light ring
# a light covers 100 ppm: the arc passes a mark when the air passes that number
MARKS = {400: -132.6, 1000: -58.05, 2000: 70.95, 2400: 122.55}


def stroke(points, width, z0, z1):
    s = None
    for (x0, y0), (x1, y1) in zip(points, points[1:]):
        n, a = math.hypot(x1 - x0, y1 - y0), math.degrees(math.atan2(y1 - y0, x1 - x0))
        q = cq.Workplane("XY", origin=((x0 + x1) / 2, (y0 + y1) / 2, z0)).transformed(rotate=(0, 0, a))
        q = q.slot2D(n + width, width).extrude(z1 - z0)
        s = q if s is None else s.union(q)
    return s


def scale(grow=0.0):
    """Marks, numbers and the unit, as the tool that cuts them into the rim (grow 0) or as the ink in them (grow < 0)."""
    z0, z1, done, pieces = TOP - DEEP, TOP + (1 if grow == 0 else -0.1), {}, []

    def letter(ch):
        if ch not in done:
            q = None
            for line in LETTERS[ch]:
                k = stroke(line, STROKE + 2 * grow, z0, z1)
                q = k if q is None else q.union(k)
            done[ch] = q
        return done[ch]

    def write(text, middle, step=None):
        over = abs(middle) > 90  # in front the words stand on their heads, so that you can read them from there
        wide = [step or WIDE.get(ch, 2.0) + 0.35 for ch in text]
        for i, ch in enumerate(text):
            k = math.degrees((sum(wide[:i]) + wide[i] / 2 - sum(wide) / 2) / TEXT_R)
            b = middle + (-k if over else k)
            if ch != " ":
                x, y = at(TEXT_R, b)
                q = letter(ch).translate((-WIDE.get(ch, 2.0) / 2, -1.5, 0))
                pieces.append(q.rotate((0, 0, 0), (0, 0, 1), -b + (180 if over else 0)).translate((x, y, 0)))

    for ppm, a in MARKS.items():
        pieces.append(stroke([at(TICK[0], a), at(TICK[1], a)], TICK[2] + 2 * grow, z0, z1))
        write(str(ppm), a, STEP)
    write(["C", "O", "low 2", " ", "p", "p", "m"], 180.0)  # what the numbers are
    return cq.Workplane(obj=cq.Compound.makeCompound([v for p in pieces for v in p.solids().vals()]))


# ---------------------------------------------------------------- the maker's mark


def mark():
    """The SheetsData mark, 10 mm, as the tool that presses it into the underside of the base: the frame sinks and its S stays.
    Mirrored, because it is read from below; its top points to the USB socket. The outline is sheetsdata-mark-mono.dxf."""
    face = cq.importers.importDXF(os.path.join(HERE, "sheetsdata-mark-mono.dxf")).faces().val().mirror("YZ")
    return cq.Workplane(obj=cq.Solid.extrudeLinear(face, cq.Vector(0, 0, MARK_DEEP + 1)).translate(cq.Vector(*MARK, FLOOR - 1)))


# ---------------------------------------------------------------- the parts


def usb():
    """Room for a plug of 12.35 x 6.5 mm, the largest that USB-C allows, with 1 mm on each side; the socket's middle is at z = 10.77."""
    q = box(-USB_W / 2, 28, 7.0, USB_W / 2, 40, 14.5).edges("|Y").fillet(0.8)
    # a bevel outside, which leads the plug in
    y = math.sqrt(RO**2 - (USB_W / 2 + 0.6) ** 2) - 0.6
    bevel = cq.Workplane("XZ", origin=(0, y, 0)).center(0, (7.0 + 14.5) / 2).rect(USB_W, 7.5)
    return q.union(bevel.workplane(offset=-3.0).rect(USB_W + 6.0, 7.5 + 6.0).loft())


def sector(r0, r1, z0, z1, a0, a1):
    return tube(r0, r1, z0, z1, min(a0, a1), max(a0, a1))


def coin():
    return sector(SK1 + 0.05, 40, SEAM - 1.0, SEAM + 1.0, *SLOT)


def arm(a):
    """A snap arm whose hook is at angle a: the arm itself, its slit, its hook. It starts on the print bed, so it needs no support."""
    s, r = (1 if a > 0 else -1) * (1 if abs(a) < 90 else -1), ARM_R - ARM_T / 2  # the root lies towards the side of the case
    deg = lambda mm: s * math.degrees(mm / r)  # noqa: E731
    tip, root = a - deg(HOOK_W / 2), a + deg(ARM_L)
    solid = sector(ARM_R - ARM_T, ARM_R, FLOOR, ARM_TOP, tip, root + deg(1)).union(sector(26.9, ARM_R, FLOOR, ARM_TOP, root, root + deg(5)))
    slit = sector(27.95, ARM_R - ARM_T, 0, 12, tip - deg(1), root).union(sector(ARM_R, ARM_R + 0.6, 0, 12, tip - deg(1), root))
    slit = slit.union(sector(27.95, ARM_R + 0.6, 0, 12, tip - deg(1), tip))
    for q in (27.95 + 0.8, ARM_R + 0.8):  # round ends, radius 0.8: half the arm's thickness
        slit = slit.union(cyl(0.8, 0, 12, *at(q, root)))
    lead = HOOK / math.tan(math.radians(LEAD))
    top = HOOK_Z + HOOK + 0.4 + lead
    hook = turn([(ARM_R - 0.3, HOOK_Z), (ARM_R, HOOK_Z), (ARM_R + HOOK, HOOK_Z + HOOK), (ARM_R + HOOK, top - lead), (ARM_R, top), (ARM_R - 0.3, top)], *sorted((tip, tip + deg(HOOK_W))))
    return solid, slit, hook


def make_base(arms=True):
    b = turn([(0, FLOOR), *shoulder(FLOOR, EDGE_BELOW, 1), (RO, SEAM - 0.4), (RO - 0.4, SEAM), (WALL0 + 0.3, SEAM), (WALL0, SEAM - 0.3), (WALL0, 4.9), (0, 4.9)])
    # the collar round the sensor's square cap: 0.4 mm of air, bevelled above so that it slides over the cap, flared below
    b = b.union(square(11.9, 2.9, 4, 11.2)).cut(square(9.5, 1.9, 2, 12))
    b = b.cut(cq.Workplane("XY", origin=(0, 0, FLOOR)).rect(13.5, 13.5).workplane(offset=2).rect(9.5, 9.5).loft())
    b = b.cut(cq.Workplane("XY", origin=(0, 0, 10.6)).rect(9.4, 9.4).workplane(offset=0.6).rect(10.7, 10.7).loft())
    for y in (-1.7, 1.7):  # two bars: no finger on the membrane
        b = b.union(box(-7, y - 0.6, FLOOR, 7, y + 0.6, FLOOR + 1.2))
    b = b.union(box(-KEY / 2, -WALL0 - 0.2, 4.8, KEY / 2, -31.7, SEAM - 0.6))  # the key
    for x, y in PADS:
        b = b.union(cyl(PAD_R, 4.8, ZB - PAD_AIR, x, y)).union(cone(PAD_R + 0.8, PAD_R, 4.8, 5.7, x, y))
    for a in (0, 90, 180, 270):  # a groove shows where each foot goes; inside it the floor is as smooth as the printer's bed
        x, y = at(26.2, a)
        b = b.cut(cyl(5.9, 2, FLOOR + 0.4, x, y).cut(cyl(5.3, 1, 5, x, y)))
    for a in HOOK_A:
        solid, slit, hook = arm(a)
        b = b.cut(slit)
        if arms:
            b = b.union(solid.cut(slit).union(hook))
        else:  # without the arms' free ends, for the checks
            b = b.union(solid.cut(slit).intersect(cyl(29.0, 0, 20)))
    return b.cut(usb()).cut(coin()).cut(mark())


def make_body(ribs=True):
    skirt = [(SK0 + 0.4, SKZ), (SK1 - 0.4, SKZ), (SK1, SKZ + 0.4), (SK1, SEAM)]
    (r0, z0), (half, (r1, z1)) = shoulder(TOP, EDGE_ABOVE, -1)
    edge = (r1, z1), (half, (r0, z0))
    b = turn([*skirt, (RO - 0.4, SEAM), (RO, SEAM + 0.4), *edge, (RI, TOP), (RI, 15.0), (SK0, 14.4), (SK0, SKZ + 0.4)])
    for a in HOOK_A:  # the windows for the hooks
        w = math.degrees((HOOK_W / 2 + 0.6) / SK0)
        b = b.cut(sector(30, SK1 + 0.1, BAR, 10.1, a - w, a + w))
    b = b.cut(box(-KEY / 2 - PLAY, -33.0, 0, KEY / 2 + PLAY, -30, SEAM - 0.2)).cut(box(-USB_W / 2 - 0.8, 28, 0, USB_W / 2 + 0.8, 33.0, SEAM))
    for s in (-1, 1):  # room for the two corners of the antenna
        b = b.cut(sector(30, RI, 0, ZT, s * 162.8, s * 172.8))
    for a in (-22, 62, -62, 90, -90, 155, -155) if ribs else ():  # thin ribs on the skirt that give way: nothing rattles
        b = b.union(turn([(SK1 - 0.2, SKZ + 0.6), (SK1, SKZ + 0.6), (SK1 + 0.3, SKZ + 1.8), (SK1 + 0.3, SEAM - 0.5), (SK1 - 0.2, SEAM - 0.5)], a - 0.6, a + 0.6))
    # outer lip: it holds the light ring from above, sloping at 45 degrees
    b = b.union(turn([(RI + 0.1, TOP), (GLOW1, TOP), (GLOW1, TOP - 0.6), (RI + 0.1, TOP - 0.7 - (RI - GLOW1))], -A_L, A_L))
    # the rim round the lid and the inner wall of the light chamber
    hole = [(HOLE + 0.4, TOP), (HOLE, TOP - 0.4), (HOLE, SLOPE - HOLE), (SLOPE - (TOP - 2.2), TOP - 2.2), (CH0, TOP - 2.2)]
    b = b.union(turn([*hole, (CH0, ZT + 0.2), (CH1, ZT + 0.2), (CH1, TOP - 1.3), (GLOW0, TOP - 0.6), (GLOW0, TOP)], -A_L - 2, A_L + 2))
    # in front: closed above the antenna
    b = b.union(turn([*hole, (CH0, 17.2), (CH1, 17.2), (CH1, TOP - 1.6), (RI + 0.1, TOP - 1.6), (RI + 0.1, TOP)], A_L, 360 - A_L))
    for s in (-1, 1):  # the two ends of the light chamber
        b = b.union(tube(CH1 - 0.1, RI + 0.1, ZT + 0.2, TOP, s * (A_L + 1) - 1, s * (A_L + 1) + 1))
    for x, y in g.HOLES:  # posts from the rim down to the board; the lid passes between them
        d = math.hypot(x, y)
        web = cq.Workplane("XY", origin=(x + x / d * 1.5, y + y / d * 1.5, ZT))
        web = web.transformed(rotate=(0, 0, math.degrees(math.atan2(y, x)))).rect(3.0, 5.0).extrude(TOP - 1 - ZT)
        p = cyl(2.5, ZT, TOP - 1, x, y).union(web).intersect(cyl(CH0 + 0.4, ZT, 30).cut(cyl(POST_IN, ZT - 1, 30)))
        b = b.union(p).cut(cyl(0.85, ZT - 1, ZB + SCREW + 1.0, x, y)).cut(cone(1.25, 0.85, ZT, ZT + 0.4, x, y))
    return b.cut(usb()).cut(coin()).cut(scale())


RIBS = (-110, -58, 0, 58, 110)


def make_ring(ribs=True):
    f0, f1, w0, w1, low = GLOW0 + PLAY, GLOW1 - PLAY, 24.85, 31.1, TOP - 2.0
    face = [(f0, TOP), (f1, TOP), (f1, TOP - 0.5), (w1, TOP - 0.5 - (w1 - f1))]
    inner = [(w0, TOP - 0.5 - (f0 - w0)), (f0, TOP - 0.5)]
    r = turn([*face, (w1, low), (w1 - 1.3, low), (w1 - 1.3, TOP - 1.0), (w0 + 1.3, TOP - 1.0), (w0 + 1.3, low), (w0, low), *inner], -A_L + 0.8, A_L - 0.8)
    for s in (-1, 1):
        r = r.union(turn([*face, (w1, low), (w0, low), *inner], *sorted((s * (A_L - 0.8), s * (A_L - 2.3)))))
    for a in (-122.55, -83.85, -32.25, 32.25, 83.85, 122.55):  # legs down to 0.2 mm above the board, between the capacitors; thicker above them
        r = r.union(tube(w0, w0 + 0.9, ZT + 0.2, low + 0.1, a - 2.6, a + 2.6))
        r = r.union(turn([(w0, 15.6), (w0 + 0.9, 15.6), (w0 + 1.5, 16.2), (w0 + 1.5, low + 0.1), (w0, low + 0.1)], a - 3.6, a + 3.6))
    # the opening for the plug ends 0.4 mm above the board; without this curtain the lights would shine straight out through that gap
    r = r.union(tube(SHADE[0], SHADE[1], ZT + 0.2, low + 0.1, -SHADE[2], SHADE[2]))
    for a in RIBS if ribs else ():  # thin ribs on the inside that give way when the ring is pushed in, and hold it
        r = r.union(turn([(w0 + 0.2, TOP - 1.5), (w0 - 0.1, TOP - 1.5), (CH1 - 0.1, TOP - 1.65), (CH1 - 0.1, low), (w0 + 0.2, low)], a - 0.6, a + 0.6))
    return r


def spring(x, y, preload=PRELOAD):
    """A soft arm from the lid's plate down to the board, the same thickness all along; it stands at (x, y) and leans to the front."""
    a, z0, z1 = math.radians(SPRING_A), ZT - preload, LID_TOP - PLATE + 0.2
    half, run = SPRING_T / math.cos(a) / 2, (z1 - z0) * math.tan(a)
    p = [(y - half, z0), (y + half, z0), (y + half - run, z1), (y - half - run, z1)]
    return cq.Workplane("YZ", origin=(x - SPRING_W / 2, 0, 0)).polyline(p).close().extrude(SPRING_W)


def stops():
    """Two walls, the beam between them, the plunger and the stop. The walls lean outwards at 45 degrees down to the beam."""
    under, (x0, t, y0, y1), k = LID_TOP - PLATE, WALL, WALL_SLANT
    beam = under - BEAM_GAP
    q = None
    for s in (-1, 1):
        foot = [(s * (x0 + (y1 - y) * k + u), y) for y, u in ((y0, 0), (y0, t), (y1, t), (y1, 0))]
        head = [(x - s * BEAM_GAP, y) for x, y in foot]
        w = cq.Workplane("XY", origin=(0, 0, ZT + GAP_WALL)).polyline(foot).close().extrude(beam - ZT - GAP_WALL)
        w = w.union(cq.Workplane("XY", origin=(0, 0, beam)).polyline(foot).close().workplane(offset=BEAM_GAP).polyline(head).close().loft(ruled=True))
        q = w if q is None else q.union(w)
    x = x0 + (y1 - BEAM_Y0) * k + t / 2
    q = q.union(cq.Workplane("XY", origin=(0, 0, beam - BEAM_T)).polyline([(-x, BEAM_Y0), (x, BEAM_Y0), (x0 + t / 2, BEAM_Y1), (-x0 - t / 2, BEAM_Y1)]).close().extrude(BEAM_T))
    q = q.union(box(-TIP[0] / 2, BEAM_Y0 + 0.4, beam - BEAM_T - SPREAD, TIP[0] / 2, BEAM_Y1, beam - BEAM_T + 0.1))
    # the wall across: a trapezoid between the two leaning walls
    a, b, c_ = x0 + (y1 - WEB[0]) * k + 0.2, under - WEB[2], beam
    pts = [(-(a - BEAM_GAP), under), (-a, c_), (-a, WEB[2]), (a, WEB[2]), (a, c_), (a - BEAM_GAP, under)]
    q = q.union(cq.Workplane("XZ", origin=(0, WEB[1], 0)).polyline(pts).close().extrude(WEB[1] - WEB[0]))
    # nothing wider than the slope of the rim lets through, or than the light chamber's wall
    q = q.intersect(turn([(0, 12), (LOW_R, 12), (LOW_R, SLOPE - 0.5 - LOW_R), (SLOPE - 0.5 - under, under), (0, under)]))
    x, y = STOP
    q = q.union(box(x - STOP_X / 2, y - STOP_Y / 2, ZT + GAP_STOP, x + STOP_X / 2, y + STOP_Y / 2, under))
    y = g.BUTTON[1]
    return q.union(box(-TIP[0] / 2, y - TIP[1] / 2, ZT + SWITCH_H + GAP_PLUNGER, TIP[0] / 2, BEAM_Y1, beam - BEAM_T))


def make_lid(preload=PRELOAD, springs=True):
    under = LID_TOP - PLATE
    s = SLOPE - 0.1  # 0.1 mm of air in the slope as drawn: printed parts come out a little fat
    l = turn([(0, under), (RIM - 1.2, under), (RIM - 1.2, under - RIM_DEEP), (RIM, under - RIM_DEEP), (RIM, s - RIM), (LID, s - LID), (LID, LID_TOP - 0.3), (LID - 0.3, LID_TOP), (0, LID_TOP)])
    l = l.union(stops())
    for x, y in FRONT:
        l = l.union(cyl(1.5, ZT + GAP_FRONT, under, x, y)).union(cone(1.5, 2.3, under - 0.8, under, x, y))
    for x, y in SPRINGS if springs else ():
        l = l.union(spring(x, y, preload))
    for x, y in g.HOLES:  # the rim makes room for the posts, so the lid fits in one way only and can't turn
        l = l.cut(cyl(NOTCH, ZT, TOP, x, y).cut(cyl(HOLE, ZT - 1, TOP + 1)))
    return l.cut(cyl(1.2, LID_TOP - DEEP, TOP, *DOT))


def parts():
    return {"base": make_base(), "body": make_body(), "light ring": make_ring(), "lid": make_lid()}


def board_at(shape):
    """Where a board file has to go. Its origin may be anywhere, so the round edge of the bare board says it: middle of the circle to 0, 0."""
    b = max(shape.Solids(), key=lambda s: s.Volume()).BoundingBox()
    return cq.Vector(-(b.xmin + b.xmax) / 2, g.R_BOARD - b.ymax, ZB - b.zmin)


def as_printed(name, part):
    q = part if name == "base" else part.rotate((0, 0, 0), (1, 0, 0), 180)
    return q.translate((0, 0, -q.val().BoundingBox().zmin))


if __name__ == "__main__":
    if "--files" in sys.argv or "--meshes" in sys.argv:
        import case_files

        if "--files" in sys.argv:
            case_files.write(sys.argv[1], sys.argv[sys.argv.index("--files") + 1])
        else:  # as they sit in the light, for pictures
            case_files.meshes(sys.argv[sys.argv.index("--meshes") + 1])
    else:
        import case_fit

        if "--faults" in sys.argv:
            sys.exit(case_fit.faults(sys.argv[1]))
        sys.exit(case_fit.main(sys.argv[1], *sys.argv[3:4]))  # with --fault NAME: one of the wrong cases
