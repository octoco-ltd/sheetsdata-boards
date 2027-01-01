"""DIN-rail case for the 24 V fan controller, revision B. CadQuery, millimetres.

    python case.py          writes every part as STL (as it is printed) and STEP (as it stands in the case, the clip
                            with its springs bent by the rail), and lid and lettering together as one 3MF
    python case.py --fit    also puts board, case, clip and rail together, moves each part along its way in,
                            and stops with an error if anything touches. It needs
                            fan-controller-rev-b-board.step, from the 3D download, beside this file.

Frame: the board's lower left corner is (0, 0), z = 0 is the case's underside, z points at the reader.
On the rail x points down and y to the right. HOWTO.txt says how to print it and put it together.
In the closed case keep the 5 V output to 1 A, in cabinet air of 0 to 40 °C.
The full 2 A needs the open board or forced air.
"""
import math
import os
import sys

import cadquery as cq
import numpy as np
from shapely.affinity import translate
from shapely.geometry import Polygon

# ── sizes ────────────────────────────────────────────
BX, BY, BT = 76.0, 56.0, 1.6     # board
GAP, WALL = 0.8, 2.2             # air around the board; walls
FLOOR, STAND = 2.4, 6.0          # floor; room below the board for trimmed leads
ZB = FLOOR + STAND; ZT = ZB + BT # board's underside and top
CAN = 22.0                       # C3 at its tallest: 20 + 2.0 in its datasheet
VENT = 2.0                       # free above its pressure vent, from the same datasheet
LOW = ZT + 11.2                  # inside height over the terminals (they are 10.0)
HIGH = ZT + CAN + VENT + 0.8     # over the tall parts; 0.8 for the printer and a bowed roof
ROOF, R = 2.0, 4.0
RIM = ZT + 0.4                   # upper edge of the base
PLAY = 0.25                      # to each side, between lip and base
TONGUE = 1.05                    # the base's thin edge outside the lid's lip
X0, X1, Y0, Y1 = -GAP - WALL, BX + GAP + WALL, -GAP - WALL, BY + GAP + WALL
XC = (X0 + X1) / 2
HOLES = [(4, 52), (72, 52), (4, 4), (25, 4)]   # the board's screws, from the front
CLIP = [(33.5, 18), (33.5, 45), (26, 36.5)]    # the rail clip's screws, from the back: the same M3 x 8
WP = cq.Workplane


def box(x0, x1, y0, y1, z0, z1):
    return WP('XY').box(x1 - x0, y1 - y0, z1 - z0, centered=False).translate((x0, y0, z0))


def rbox(x0, x1, y0, y1, z0, z1, r):
    return box(x0, x1, y0, y1, z0, z1).edges('|Z').fillet(r)


def inset(o, z0, z1):
    """The case's outline, o further in."""
    return rbox(X0 + o, X1 - o, Y0 + o, Y1 - o, z0, z1, R - o)


def cyl(x, y, d, z0, z1):
    return WP('XY', origin=(x, y, z0)).circle(d / 2).extrude(z1 - z0)


def cone(x, y, d0, d1, z0, z1):
    return WP('XY', origin=(x, y, z0)).circle(d0 / 2).workplane(offset=z1 - z0).circle(d1 / 2).loft()


def plate(points, z0, z1):
    return WP('XY', origin=(0, 0, z0)).polyline(points).close().extrude(z1 - z0)


def together(parts):
    s = parts[0]
    for q in parts[1:]: s = s.union(q)
    return s


# ── base ─────────────────────────────────────────────
# The lid hooks in at the upper end (LUGS) and clicks shut at the lower one. The latch is a strip of the base's own
# wall, free along the floor and at one end. It bends in the plane of the printed layers, and it carries no load while
# the lid is closed. A pull on the lid presses its tip up against the wall beside it (SHELF45), not against its root.
LEDGE = RIM - 1.9                # the lid's lip ends 0.6 above it
LUGS = [4.6, 27.2, 48.8]         # three tabs at the upper end, 6.6 wide, each with a window 3.6 wide; the lid's lugs sit in them
LUG_TOP, LUG_TAB = ZT + 6.4, ZT + 8.65
LUG_IN, LUG_TIP = X0 + WALL + 0.3, X0 + 1.1    # the lug: from its root to its tip
FALL = math.tan(math.radians(30))              # its upper side falls outwards, so it prints without support
ARM_T, ARM_IN = 2.0, X1 - 2.0    # the latch's thickness; its inner face
ARM_ROOT, SLIT = 40.0, 2.0       # where it starts; the slit between it and the floor, round at the root
TAB0, TAB1, TAB_TOP = 12.8, 22.8, ZT + 6.4     # the tab that stands up at its end
WIN0, WIN1, WIN_TOP = 15.0, 19.6, ZT + 4.15    # the window in the tab
CATCH, CATCH_TOP = 1.0, ZT + 3.9 # how far the lid's nose reaches into the window; its upper face
FREE_X = 0.3                     # between the tab and the lid
GAP45 = 0.35


def tip(g):
    """The latch's free end, seen along x, g away from the wall beside it."""
    return [(10.5 + g, -1), (10.5 + g, 4.35 - g), (12.45 + g, 6.3 - g), (12.45 + g, 40)]


def side(points, x0, x1):
    """A shape drawn in (y, z), from x0 to x1."""
    return WP('YZ', origin=(x0, 0, 0)).polyline(points).close().extrude(x1 - x0)


base = inset(0, 0, RIM).faces('<Z').edges().chamfer(0.5)
base = base.cut(inset(WALL, FLOOR, RIM + 1)).cut(inset(TONGUE, LEDGE, RIM + 1))
base = base.cut(inset(TONGUE - 0.3, RIM - 0.3, RIM + 1).faces('<Z').edges().chamfer(0.299))   # leads the lip in
for x, y in HOLES: base = base.union(cyl(x, y, 7.4, FLOOR - 0.1, ZB))
base = base.intersect(inset(0, 0, RIM))
for x, y in CLIP: base = base.union(cyl(x, y, 6.6, FLOOR - 0.1, FLOOR + 3.6)).cut(cyl(x, y, 2.6, -1, FLOOR + 3.6))
for x, y in HOLES: base = base.cut(cyl(x, y, 2.6, 1.2, ZB + 1)).cut(cone(x, y, 2.6, 3.4, ZB - 0.4, ZB + 0.001))
# air in: low slots in both long sides and at the sensor's end
IN0, IN1 = FLOOR + 1.2, LEDGE - 0.9
for i in range(9):
    x = 14 + i * 6.2
    for y in (Y0 - 1, Y1 - WALL - 1): base = base.cut(box(x, x + 2.6, y, y + WALL + 2, IN0, IN1))
for y in [1.0 + i * 2.9 for i in range(3)] + [43.2 + i * 3.2 for i in range(4)]:
    base = base.cut(box(X1 - WALL - 1, X1 + 1, y, y + 1.9, IN0, IN1))
base = base.union(box(56.0, 57.2, Y0 + 0.6, 12.6, FLOOR - 0.1, ZB - 0.4))   # below the root of the sensor's arm
# the tabs for the lid's lugs
def lug(gap):
    """The lug, or the window for it, seen along y as (x, z): gap wider above and below."""
    reach = LUG_IN - LUG_TIP; far = reach + (0.3 if gap else 0)          # 0.8 of wall stays outside the window
    top, low_ = LUG_TOP + gap, LUG_TOP - reach * FALL - 0.5 - gap
    return [(LUG_IN + 1, top), (LUG_IN, top), (LUG_IN - far, top - far * FALL), (LUG_IN - far, low_ if not gap else low_ - gap),
            (LUG_IN, low_ - reach), (LUG_IN + 1, low_ - reach)]


def along(points, y0, y1):
    """A shape drawn in (x, z), from y0 to y1."""
    return WP('XZ', origin=(0, y1, 0)).polyline(points).close().extrude(y1 - y0)


for y in LUGS:
    tab = along([(X0, RIM - 0.5), (X0, LUG_TAB - 0.4), (X0 + 0.4, LUG_TAB), (X0 + WALL - 0.8, LUG_TAB), (X0 + WALL, LUG_TAB - 0.8),
                 (X0 + WALL, LEDGE - 0.1), (X0 + TONGUE - 0.1, LEDGE - 0.1), (X0 + TONGUE - 0.1, RIM - 0.5)], y, y + 6.6)
    base = base.union(tab).cut(along(lug(0.25), y + 1.5, y + 5.1))
# the latch
base = base.cut(side(tip(0) + [(ARM_ROOT, 40), (ARM_ROOT, -1)], ARM_IN - SLIT, X1 + 1))
base = base.union(box(ARM_IN - SLIT, ARM_IN, ARM_ROOT - SLIT / 2, ARM_ROOT + 0.1, 0, FLOOR)
                  .cut(cyl(ARM_IN - SLIT / 2, ARM_ROOT - SLIT / 2, SLIT, -1, 9)))
base = base.union(box(ARM_IN - 0.21, ARM_IN + 0.1, ARM_ROOT - SLIT / 2, ARM_ROOT + 0.1, FLOOR - 0.1, RIM - GAP45)
                  .cut(cyl(ARM_IN - SLIT / 2, ARM_ROOT - SLIT / 2, SLIT, -1, 40)))
arm = side(tip(GAP45) + [(TAB1 + 9, 40), (TAB1 + 9, RIM - GAP45), (ARM_ROOT + 0.1, RIM - GAP45), (ARM_ROOT + 0.1, -1)], ARM_IN, X1)
arm = arm.intersect(box(0, X1, 0, 60, 0, TAB_TOP).faces('<Z').edges('>X').chamfer(0.5))
arm = arm.cut(box(ARM_IN - 1, X1 + 1, TAB1, 60, RIM - GAP45, 60)).cut(box(ARM_IN - 1, X1 + 1, WIN0, WIN1, ZT + 0.6, WIN_TOP))
arm = arm.cut(box(ARM_IN - 1, X1 + 1, 0, 10.5 + GAP45 + 0.35, -1, 0.6))        # so that a squashed first layer doesn't weld it
arm = arm.edges(cq.selectors.BoxSelector((ARM_IN - 1, TAB0 - 1, TAB_TOP - 0.1), (X1 + 1, TAB1 + 1, TAB_TOP + 0.1))).edges('|Y').chamfer(0.7)
fixed = base


def base_at(d):
    """The base with its latch bent out by d, measured at the window: 0 is closed."""
    if not d: return fixed.union(arm)
    reach = ARM_ROOT - 1 - (WIN0 + WIN1) / 2; parts = []
    ys = [10.0, TAB1 + 0.01] + [TAB1 + (ARM_ROOT + 0.1 - TAB1) * i / 8 for i in range(1, 9)]
    for a, b in zip(ys, ys[1:]):
        u = max(0.0, (ARM_ROOT - 1 - (a + b) / 2) / reach)
        parts.append(arm.intersect(box(0, 90, a, b, -1, 40)).translate((d * (3 * u * u - u ** 3) / 2, 0, 0)))
    return WP(obj=cq.Compound.makeCompound([q for p in parts + [fixed] for q in p.solids().vals()]))


base = base_at(0)

# ── lid ──────────────────────────────────────────────
XL, STEP = 13.2, 1.8             # the step over J1, J3 and D6: its inner face, its wall
XR, YR = 65.2, 35.4              # the step over J2


XS, SHELF, FACE = XL - STEP, LOW + ROOF, HIGH + ROOF   # the step's outer face; the outside of low and high roofs


def shell(o, z0, low, high, xs, xr, yr):
    """The low box over everything and the high one, without the corners over the terminals: (low, high)."""
    s = inset(o, z0, high)
    s = s.cut(box(X0 - 1, xs, Y0 - 1, Y1 + 1, z0 - 1, high + 1)).cut(box(xr, X1 + 1, yr, Y1 + 1, z0 - 1, high + 1))
    return inset(o, z0, low), s


low, high = shell(0, RIM, SHELF, FACE, XS, XR + WALL, YR)
corners = [e for e in high.edges('|Z').vals() if any(abs(e.Center().x - x) + abs(e.Center().y - y) < 0.1 for x, y in
                                                     ((XS, Y0), (XS, Y1), (XR + WALL, Y1), (X1, YR)))]
high = high.newObject(corners).fillet(2.0).faces('>Z').edges().chamfer(1.4)
low = low.faces('>Z').edges().chamfer(1.0).faces('<Z').edges().chamfer(0.3)
lid = low.union(high.faces('<Z').edges().chamfer(0.3))           # no sharp edge where a hand works at the terminals
low, high = shell(WALL, RIM - 5, LOW, HIGH, XL, XR, YR - WALL)
lid = lid.cut(low.union(high))
# the lip that sits in the base
LIP = RIM - 1.3
lip = inset(TONGUE + PLAY, LIP, RIM + 1.2).faces('<Z').edges().chamfer(0.4).cut(inset(WALL, LIP - 1, RIM + 4))
lid = lid.union(lip.cut(box(X1 - WALL - 1, X1 + 1, 10.2, 48.0, LIP - 1, RIM - 0.001)).cut(box(X0, 0, -0.5, BY + 0.5, LIP - 1, RIM - 0.001)))
# the lugs that hook into the base's three tabs
for y in LUGS:
    lid = lid.union(box(X0 + WALL - 0.1, LUG_IN + 1.2, y - 1.5, y + 8.1, LUG_TOP - 2.9, LOW + 0.1))
    lid = lid.cut(box(X0 - 1, LUG_IN, y - 0.3, y + 6.9, RIM - 1, LUG_TAB + 0.4)).union(along(lug(0), y + 1.8, y + 4.8))
# terminals: the wires go in from the side, the screwdriver from the front through one slot for both screws
MOUTH = ZT + 10.4
for y0, y1, left in ((36.0, 46.8, True), (14.0, 25.0, True), (37.0, 48.0, False)):
    hole = box(X0 - 1, 1.2, y0, y1, RIM - 2, MOUTH) if left else box(74.8, X1 + 1, y0, y1, RIM - 2, MOUTH)
    brow = (box(X0 - 1, X0 + 0.5, y0 - 0.5, y1 + 0.5, RIM - 2, MOUTH + 0.5).faces('>X') if left else
            box(X1 - 0.5, X1 + 1, y0 - 0.5, y1 + 0.5, RIM - 2, MOUTH + 0.5).faces('<X')).edges().chamfer(0.499)
    lid = lid.cut(hole).cut(brow)
SCREWS = [(4.85, 39, 44), (4.85, 17, 22), (71.0, 40, 45)]     # x, and the two screws' y: right over the pins
SLOT = 4.8


def capsule(x, ya, yb, w, z0, z1):
    return WP('XY', origin=(x, (ya + yb) / 2, z0)).slot2D(yb - ya + w, w, 90).extrude(z1 - z0)


for x, ya, yb in SCREWS:
    lid = lid.cut(capsule(x, ya, yb, SLOT, LOW - 1, HIGH))
    lid = lid.cut(capsule(x, ya, yb, SLOT + 1.4, SHELF - 0.7, SHELF + 1).faces('<Z').edges().chamfer(0.699))
# trimmer: a guide for a 2.5 mm screwdriver
TX, TY, BORE = 46.98, 1.89, 4.0
lid = lid.union(cyl(TX, TY + 0.6, 7.2, ZT + 12.2, HIGH + 0.2).intersect(box(X0 + 1, X1 - 1, Y0 + 1, Y1 - 1, 0, 99)))
lid = lid.cut(cyl(TX, TY, BORE, ZT + 11, HIGH + 9)).cut(cone(TX, TY, BORE, BORE + 1.6, FACE - 0.8, FACE + 0.001))
# lights: a clear rod of 3 mm drops in from the front and stops on a cone just above its LED
ROD, WELL, STOP = 3.0, 3.4, ZT + 2.7
LED = ((9.4, 7.0, LOW, 10.5), (55.0, 47.0, HIGH, 24.0))        # x, y, roof, the rod's length
for x, y, z, _ in LED:
    lid = lid.union(cyl(x, y, 5.4, ZT + 1.7, z + 0.2)).cut(cyl(x, y, 2.4, ZT, z))
    lid = lid.cut(cone(x, y, 2.4, WELL, STOP - 0.3, STOP + 0.2)).cut(cyl(x, y, WELL, STOP + 0.2, z + 9))
rods = [cyl(x, y, ROD, STOP, STOP + n).faces('<Z or >Z').edges().chamfer(0.2) for x, y, _, n in LED]
lights = rods[0].union(rods[1])
# the sensor's chamber: a wall through the board's slot, one across the arm
END = X1 - WALL
fin = box(57.7, END - 1.2, 10.5, 11.5, FLOOR + 0.6, RIM + 0.3).edges('|Z or <Z').chamfer(0.3)
fin = fin.union(box(57.7, END + 0.2, 10.5, 11.5, RIM, HIGH + 0.3)).union(box(56.0, 57.8, 10.5, 11.5, ZT + 0.8, HIGH + 0.3))
lid = lid.union(fin).union(box(56.0, 57.2, Y0 + 0.6, 11.5, ZT + 0.8, HIGH + 0.3))
AIR = HIGH - 3
for i in range(3): lid = lid.cut(box(END - 1, X1 + 1, 1.4 + i * 3.2, 3.2 + i * 3.2, RIM + 1.9, AIR))
for i in range(4): lid = lid.cut(box(59.4 + i * 4.1, 61.4 + i * 4.1, Y0 - 1, Y0 + WALL + 0.6, RIM + 1.9, AIR))
# air in from below, beside the latch and over J2; out through the roof above regulator, diodes and inductor, high in the
# right long side, and up through the step
for i in range(7): lid = lid.cut(capsule(24.6 + i * 4.4, 19.5, 45.5, 2.0, HIGH - 1, HIGH + 9))
for i in range(9): lid = lid.cut(box(17.2 + i * 4.4, 19.2 + i * 4.4, Y1 - WALL - 1, Y1 + 1, AIR - 6, AIR))
for i in range(3): lid = lid.cut(box(END - 1, X1 + 1, 24.8 + i * 3.2, 26.8 + i * 3.2, RIM + 1.9, AIR))
for i in range(4): lid = lid.cut(box(XR - 1, XR + WALL + 1, 38.4 + i * 4.4, 40.4 + i * 4.4, SHELF + 1.2, AIR))
for i in range(10): lid = lid.cut(box(XS - 1, XL + 1, 8.0 + i * 4.4, 10.0 + i * 4.4, SHELF + 1.2, AIR))
for i in range(4): lid = lid.cut(box(14.5 + i * 4.4, 16.5 + i * 4.4, Y1 - WALL - 1, Y1 + 1, ZT + 2.4, ZT + 9))
# the latch's side of the lid: a groove from the front for the screwdriver, and at its end the nose the latch clicks over
BACK, SEAT = X1 - 4.1, CATCH_TOP
GR0, GR1 = WIN0, WIN1            # the groove is as wide as the window: 4.6 for a 3.5 mm screwdriver
FACE_IN = ARM_IN - FREE_X
lid = lid.union(box(BACK - 1.0, X1 - WALL + 0.1, GR0 - 1.2, GR1 + 1.2, ZT + 0.6, FACE - 0.5).edges('|Z and <X').chamfer(0.9))
lid = lid.union(box(FACE_IN - 1.4, X1 - WALL + 0.1, TAB0 - 1.6, TAB1 + 1.6, ZT + 0.6, TAB_TOP + 1.8))
lid = lid.cut(box(FACE_IN, X1 + 1, TAB0 - 0.3, TAB1 + 0.3, RIM - 5, TAB_TOP + 0.4))
lid = lid.cut(box(ARM_IN - 1, X1 + 1, TAB1, ARM_ROOT + 0.5, RIM - 5, RIM))
lid = lid.cut(box(BACK, X1 + 1, GR0, GR1, SEAT, FACE + 1))
lid = lid.cut(box(BACK - 0.6, X1 + 1, GR0 - 0.6, GR1 + 0.6, FACE - 0.6, FACE + 1).faces('<Z').edges('not >X').chamfer(0.599))
NOSE = ARM_IN + CATCH            # its lower side leads the latch out at 30 degrees; its upper side is square, so no pull opens it
lid = lid.union(WP('XZ', origin=(0, GR1 - 0.3, 0)).polyline([(FACE_IN - 1, SEAT), (NOSE, SEAT), (NOSE, SEAT - 0.5),
                (FACE_IN, SEAT - 0.5 - (NOSE - FACE_IN) * math.sqrt(3)), (FACE_IN - 1, ZT + 0.8)]).close().extrude(GR1 - GR0 - 0.6))

# ── words ────────────────────────────────────────────
# All on the high roof, which lies on the printer's bed: clean letters, and all of them in the first 0.6 mm.
# The rail runs along y and the sensor's end hangs down, so "up" for a reader is -x and the lines run along y.
# No stroke, and no strip of lid between or inside letters, is narrower than one printed line of 0.45: a slicer drops
# such a strip or prints it torn. Inter Bold is thinner than that wherever two strokes meet in a notch, the join of the
# 5 is 0.27 at 2.7 mm capitals, so every notch narrower than 2 x NOTCH is filled, as the printer would fill it anyway,
# which thickens the joins. The words also grow BOLD on each side, and each letter moves along until it lies APART from
# the two before it. 3.2 mm is the smallest size at which the open sides of the 5 and the S stay wider than
# 2 x (BOLD + NOTCH), so that filling notches cannot close them; at it the old words no longer fit, so they are fewer.
WORD, SIGN, INK = 3.2, 3.6, 0.6     # height of the capitals: words and signs; how deep
NOTCH, BOLD, APART = 0.25, 0.02, 0.55
FONT = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'font', 'Inter-Bold.ttf')  # free (SIL Open Font License), as on Gander's case
MID, LEFT, RIGHT = 'center', 'left', 'right'
T = [('FAN', 15.4, 7.0, WORD, MID), ('–', 15.4, 17, SIGN, MID), ('+', 15.4, 22, SIGN, MID), ('0V', 15.4, 38.5, WORD, MID),
     ('+', 15.4, 44, SIGN, MID), ('1.5 A', 20.2, 19.5, WORD, MID), ('18–30 V DC', 20.2, 41.5, WORD, MID),
     ('SET', 46.4, 8.4, WORD, LEFT), ('HOTTER', 54.8, 0.2, WORD, LEFT), ('POWER', 54.8, 43.8, WORD, RIGHT),
     ('OUT 5 V 1 A', 59.2, 42.6, WORD, MID), ('+', 63.6, 40, SIGN, MID), ('0V', 63.6, 45.6, WORD, MID),
     ('SENSOR', 66.6, 0.2, WORD, LEFT), ('OPEN', 71.4, (GR0 + GR1) / 2, WORD, MID)]


def outline(face, step=0.02):
    """The letter's face as a polygon with its holes."""
    def ring(w): return [(v.x, v.y) for v in w.positions([i * step / w.Length() for i in range(int(w.Length() / step))])]
    return Polygon(ring(face.outerWire()), [ring(w) for w in face.innerWires()])


def printable(g, bold):
    """The letter bold bolder on each side and its notches under 2 x NOTCH filled; it keeps its holes and openings."""
    p = g.buffer(bold + NOTCH, quad_segs=16).buffer(-NOTCH, quad_segs=16)
    assert p.geom_type == 'Polygon' and len(p.interiors) == len(g.interiors), 'filling a notch closed an opening'
    return p


def cross(a, b):
    return a[..., 0] * b[..., 1] - a[..., 1] * b[..., 0]


def piece(q, tol):
    """A line (a, b), or an arc (a, m, b) through q's first, middle and last point, if all of q lies within tol of it."""
    a, b = q[0], q[-1]
    u, v = q[len(q) // 2] - a, b - a
    if np.hypot(*v) < 1e-9:
        return None
    if (abs(cross(v, q - a)) / np.hypot(*v)).max() <= tol:
        return a, b
    d = 2 * cross(u, v)
    if abs(d) < 1e-12:
        return None
    o = a + np.array([v[1] * (u @ u) - u[1] * (v @ v), u[0] * (v @ v) - v[0] * (u @ u)]) / d   # the circle's centre
    r = np.hypot(*(a - o))
    if r > 50 or abs(np.hypot(*(q - o).T) - r).max() > tol:
        return None
    turn = np.diff(np.unwrap(np.arctan2(*(q - o).T[::-1])))
    if not (np.all(turn > 0) or np.all(turn < 0)) or abs(turn.sum()) > math.pi:
        return None
    return a, a + u, b


def wire(ring, tol):
    """The ring as lines and arcs, each as long as it stays within tol, from its sharpest corner on."""
    p = np.array(ring.segmentize(0.05).coords[:-1])     # dense, so that no piece can bow out between two points
    out = np.roll(p, -1, 0) - p; into = np.roll(out, 1, 0)
    p = np.roll(p, -int(np.argmax(abs(cross(into, out)) / np.hypot(*out.T) / np.hypot(*into.T))), 0)   # a piece ends there anyway
    p, n, i, edges = np.vstack([p, p[:1]]), len(p), 0, []
    while i < n:
        j, f, k = i + 1, (p[i], p[i + 1]), i + 2
        while k <= n and (g := piece(p[i:k + 1], tol)):
            j, f, k = k, g, k + 1
        v = [cq.Vector(x, y, 0) for x, y in f]
        edges.append(cq.Edge.makeLine(*v) if len(v) == 2 else cq.Edge.makeThreePointArc(*v))
        i = j
    return cq.Wire.assembleEdges(edges)


def as_face(p, tol=0.005):
    """The polygon as a face of lines and arcs within tol of it, which STEP holds and slicers mesh with few pieces."""
    f = cq.Face.makeFromWires(wire(p.exterior, tol), [wire(r, tol) for r in p.interiors])
    assert f.isValid(); return f


def text(s, x, y, h, along):
    """The line s as solids in the roof's top INK: across centred on x, along from y as the font aligns it."""
    raw = WP('XY').text(s, h * 1.38, INK, combine=False, fontPath=FONT, kind='bold', halign=along, valign='center').solids().vals()
    assert len(raw) == len(s.replace(' ', '')), s       # one solid a letter, so that each moves as one
    drawn = sorted((outline(q.faces('<Z')) for q in raw), key=lambda g: g.bounds[0])
    bold = BOLD if h == WORD else 0.0         # the signs are thick enough without
    set_, shift = [], 0.0
    for g in drawn:
        p = printable(g, bold)
        while set_ and (d := min(translate(p, shift).distance(q) for q in set_[-2:])) < APART - 0.002:
            shift += APART - d
        set_.append(translate(p, shift))
    a0, b0 = min(g.bounds[0] for g in drawn), max(g.bounds[2] for g in drawn)
    a1, b1 = min(p.bounds[0] for p in set_), max(p.bounds[2] for p in set_)
    move = {LEFT: a0 - a1, RIGHT: b0 - b1, MID: (a0 + b0 - a1 - b1) / 2}[along]
    return [cq.Solid.extrudeLinear(as_face(translate(p, x + move, y)), cq.Vector(0, 0, INK)).moved(cq.Location(cq.Vector(0, 0, FACE - INK)))
            .rotate(cq.Vector(x, y, 0), cq.Vector(x, y, 1), 90) for p in set_]


def turn_arrow(x, y, r, w, a0, a1):
    """Clockwise for the reader, from a0 to a1; 0 degrees is up, 90 is right."""
    def at(a, q): a = math.radians(a); return x - q * math.cos(a), y + q * math.sin(a)
    n = 24; steps = [a0 + (a1 - a0) * i / n for i in range(n + 1)]
    ring = plate([at(a, r + w / 2) for a in steps] + [at(a, r - w / 2) for a in reversed(steps)], FACE - INK, FACE)
    return ring.union(plate([at(a1 - 1, r + 1.35), at(a1 - 1, r - 1.35), at(a1 + 27, r)], FACE - INK, FACE))


def down_arrow(x, y, h):
    return plate([(x - h / 2, y - h * 0.6), (x - h / 2, y + h * 0.6), (x + h / 2, y)], FACE - INK, FACE)


glyphs = [q for s, x, y, h, along in T for q in text(s, x, y, h, along)]
glyphs += turn_arrow(TX, TY, 4.7, 0.8, 72, 132).solids().vals() + down_arrow(71.4, 4.0, WORD).solids().vals()
labels = WP(obj=cq.Compound.makeCompound(glyphs))
blank = lid                      # before the lettering, for the checks
lid = lid.cut(labels)

# ── clip for a 35 mm rail; the rail runs along y ─────
P, XR0, XR1 = 5.0, XC - 17.5, XC + 17.5      # thickness; the rail's edges. Its flange, 1.0 thick, touches z = -P
CX0, CX1, CY0, CY1 = XR0 - 5.2, X1 + 6.5, Y0 + 0.8, Y1 - 0.8
CM = (CY0 + CY1) / 2
LOAD, TRAVEL, GRIP = 0.5, 2.1, 1.2           # on the rail the springs stay bent by LOAD; the latch stops at TRAVEL
LIP_UP = 2.4                                 # the upper hook's lip: longer than TRAVEL - LOAD, so a push up can't free it
THIN = P - 0.3                               # what moves is thinner than what is screwed on, so it slides
SPRING, ARM, HALF = 0.9, 3.2, 4.0            # the springs' thickness; the arms' width; half the tongue's
LEAF = [42.6, 47.6, 52.6]                    # three springs on each side: the middles
FREE = CM - HALF - (CY0 + ARM)               # their length
ROOT = 1.0                                   # radius at both ends of each spring
HEAD = 2.8                                   # deep enough for a pan head
BAR0, BAR1 = 54.9, 58.3                      # the latch's crossbar; it runs into the frame's two stops
STOPS = BAR1 + TRAVEL


def corner(x, y, sx, sy, r, z0):
    """The filling of an inner corner at (x, y) that opens towards (sx, sy)."""
    arc = [(x + sx * r * (1 - math.sin(a)), y + sy * r * (1 - math.cos(a))) for a in [math.pi / 2 * i / 8 for i in range(9)]]
    return plate([(x - sx * 0.05, y - sy * 0.05), (x + sx * r, y - sy * 0.05)] + arc[0:] + [(x - sx * 0.05, y + sy * r)], z0, 0)


def hook(face, s, grip, y0, y1, out, open_=0.0):
    """s: +1 at the rail's lower edge, -1 at the upper one; a gap of 1.25 for the flange, wider by open_ at the lip's end."""
    pts = [(face, -THIN + 0.4), (face, -P - 1.25), (face - s * grip, -P - 1.25 - open_), (face - s * grip, -P - 1.85 - open_),
           (face + s * 1.0, -P - 4.4), (face + s * out, -P - 4.4), (face + s * out, -THIN + 0.4)]
    return WP('XZ', origin=(0, y1, 0)).polyline(pts).close().extrude(y1 - y0)


def clip_at(d):
    """The clip with its latch pulled out by d: 0 as printed, LOAD on the rail, TRAVEL at the stops."""
    body = box(CX0, STOPS + 4.0, CY0, CY1, -P, 0).cut(box(39.0, STOPS, CY0 + ARM, CY1 - ARM, -P - 1, 1))
    body = body.cut(box(39.0, STOPS + 5, CY0 + ARM + 13, CY1 - ARM - 13, -P - 1, 1))
    body = body.edges('|Z').edges(cq.selectors.BoxSelector(
        (STOPS + 3, CY0 - 1, -9), (STOPS + 5, CY1 + 1, 9))).fillet(1.5)
    body = body.edges('|Z').edges(cq.selectors.BoxSelector((CX0 - 1, CY0 - 1, -9), (CX0 + 1, CY1 + 1, 9))).fillet(2.0)
    still, moving = [body], []
    for s in (-1, 1):
        inner = CY0 + ARM if s < 0 else CY1 - ARM
        still += [corner(STOPS, inner, -1, -s, 1.5, -P), corner(39.0, inner, 1, -s, 1.0, -P)]
        root = CM + s * HALF
        for x in LEAF:
            line = [(x + d * (3 * u * u - 2 * u ** 3), inner + (root - inner) * u) for u in [i / 24 for i in range(25)]]
            line = [(x, inner + s * 0.2)] + line + [(x + d, root - s * 0.2)]
            t = SPRING / 2
            still.append(plate([(a - t, b) for a, b in line] + [(a + t, b) for a, b in reversed(line)], -THIN, 0))
            for k in (-1, 1):
                still.append(corner(x + k * t, inner, k, -s, ROOT, -THIN))
                moving.append(corner(x + k * t, root, k, s, ROOT, -THIN))
    moving.append(rbox(40.2, 70.0, CM - HALF, CM + HALF, -THIN, 0, 1.0))
    moving.append(rbox(BAR0, BAR1, CY0 + ARM + 10.2, CY1 - ARM - 10.2, -THIN, 0, 0.6))
    moving.append(rbox(BAR0 + 1.5, CX1, CM - 5.5, CM + 5.5, -THIN, 0, 1.5).faces('<Z').edges().chamfer(0.5))
    moving.append(hook(XR1 - LOAD, 1, GRIP, CM - 10, CM + 10, BAR1 - XR1 + LOAD))
    tongue = together(moving).cut(rbox(CX1 - 4.9, CX1 - 2.8, CM - 3, CM + 3, -P - 1, 1, 0.6))   # a screwdriver pulls here
    if d: tongue = tongue.translate((d, 0, 0))
    c = together(still).union(tongue).union(hook(XR0, -1, LIP_UP, 12.0, CY1 - 2.5, 4.2, 0.3))
    for x, y in CLIP: c = c.cut(cyl(x, y, 3.4, -P + HEAD + 0.2, 1)).cut(cyl(x, y, 6.4, -P - 9, -P + HEAD))
    return c


clip, clipped = clip_at(0), clip_at(LOAD)
rail = box(XR0, XR1, -30, 86, -P - 1, -P).cut(box(XC - 12.5, XC + 12.5, -31, 87, -P - 2, -P + 1))
rail = rail.union(box(XC - 13.5, XC + 13.5, -30, 86, -P - 7.5, -P - 6.5))
rail = rail.union(box(XC - 13.5, XC - 12.5, -30, 86, -P - 7.5, -P)).union(box(XC + 12.5, XC + 13.5, -30, 86, -P - 7.5, -P))


# ── as it is printed, and the files ──────────────────
def bed(s, ref=None):
    """Turned over, with the lowest point on z = 0."""
    k = (ref or s).val().BoundingBox(); return s.rotate((0, 0, 0), (1, 0, 0), 180).translate((0, 0, k.zmax))


def stand():
    """The two rods upright, side by side."""
    return together([WP('XY', origin=(i * 12.0, 0, 0)).circle(ROD / 2).extrude(n).faces('<Z or >Z').edges().chamfer(0.2)
                     for i, (_, _, _, n) in enumerate(LED)])


PRINT = {'base': lambda: base, 'lid': lambda: bed(lid), 'labels': lambda: bed(labels, blank), 'clip': lambda: bed(clip),
         'lights': stand}


def both(name, parts):
    """A 3MF file with several parts that a slicer opens as one object, each part in its place."""
    import zipfile
    mesh, uses = '', ''
    for n, (title, shape) in enumerate(parts, 1):
        v, f = shape.val().tessellate(0.05, 0.2); seen, at = {}, []
        for p in v: at.append(seen.setdefault((round(p.x, 4), round(p.y, 4), round(p.z, 4)), len(seen)))
        f = [t for t in ((at[a], at[b], at[c]) for a, b, c in f) if len(set(t)) == 3]
        mesh += (f'<object id="{n}" name="{title}" type="model"><mesh><vertices>' + ''.join(f'<vertex x="{x}" y="{y}" z="{z}"/>' for x, y, z in seen)
                 + '</vertices><triangles>' + ''.join(f'<triangle v1="{a}" v2="{b}" v3="{c}"/>' for a, b, c in f) + '</triangles></mesh></object>')
        uses += f'<component objectid="{n}"/>'
    n += 1
    files = {'[Content_Types].xml': '<?xml version="1.0" encoding="UTF-8"?><Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">'
             '<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>'
             '<Default Extension="model" ContentType="application/vnd.ms-package.3dmanufacturing-3dmodel+xml"/></Types>',
             '_rels/.rels': '<?xml version="1.0" encoding="UTF-8"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
             '<Relationship Id="r1" Target="/3D/3dmodel.model" Type="http://schemas.microsoft.com/3dmanufacturing/2013/01/3dmodel"/></Relationships>',
             '3D/3dmodel.model': '<?xml version="1.0" encoding="UTF-8"?><model unit="millimeter" xml:lang="en-US" '
             f'xmlns="http://schemas.microsoft.com/3dmanufacturing/core/2015/02"><resources>{mesh}<object id="{n}" name="{name}" type="model"><components>{uses}'
             f'</components></object></resources><build><item objectid="{n}"/></build></model>'}
    with zipfile.ZipFile(name + '.3mf', 'w', zipfile.ZIP_DEFLATED) as z:
        for k, text_ in files.items(): z.writestr(zipfile.ZipInfo(k, (2026, 12, 27, 0, 0, 0)), text_, zipfile.ZIP_DEFLATED)


PARTS = {'base': (base, (.02, .42, .30)), 'lid': (lid, (.17, .18, .19)), 'labels': (labels, (.95, .96, .95)),
         'lights': (lights, (.75, .95, .86)), 'clip': (clipped, (.02, .42, .30)), 'rail': (rail, (.72, .73, .74))}


# ── checks ───────────────────────────────────────────
ASA = 2000.0                     # its stiffness, N/mm2


def springs(d):
    """The rail latch pulled out by d mm: (force in N, largest stretch of the plastic in %).

    Each spring is a beam held at both ends, thicker at its two round roots.
    """
    n = 2000; h = FREE / n; bend, worst = 0.0, 0.0
    for i in range(n):
        s = (i + 0.5) * h; e = min(s, FREE - s)
        t = SPRING + (2 * ROOT * (1 - math.sqrt(1 - (1 - e / ROOT) ** 2)) if e < ROOT else 0)
        arm_ = abs(FREE / 2 - s); stiff = THIN * t ** 3 / 12
        bend += arm_ * arm_ / (ASA * stiff) * h; worst = max(worst, arm_ * t / 2 / stiff)
    one = d / bend
    return one * 2 * len(LEAF), 100 * one * worst / ASA


def latch(d):
    """The lid's latch bent out by d mm at its window: (force in N, largest stretch in %). A strip held at one end."""
    free = ARM_ROOT - SLIT / 2 - (WIN0 + WIN1) / 2; high_ = RIM - GAP45
    return 3 * ASA * high_ * ARM_T ** 3 / 12 * d / free ** 3, 100 * 1.5 * ARM_T * d / free ** 2


# the lid's way in, seen from the end: angle in degrees, how far down the rail, how far from the base (mm)
PATH = [(0, 0, 0), (0.25, 0.05, 0), (0.5, 0.1, 0), (1.0, 0.1, 0), (1.5, 0.1, 0), (2.0, 0.2, 0), (2.5, 0.4, 0), (4.0, 0.75, 0),
        (4.0, 1.0, 0), (4.0, 1.25, 0.4), (4.0, 1.5, 0.9)] + [(4.0, 1.5, 1.4 + i) for i in range(10)]


def fit():
    bad = []

    def say(what, good, note=''):
        print('ok   ' if good else 'WRONG', what + (':' if note else ''), note, flush=True)
        if not good: bad.append(what)

    def near(a, b): return not (a.xmin > b.xmax or b.xmin > a.xmax or a.ymin > b.ymax or b.ymin > a.ymax or a.zmin > b.zmax or b.zmin > a.zmax)

    def meet(a, b):
        """Shared volume of two shapes, mm3."""
        return a.intersect(b).Volume() if near(a.BoundingBox(), b.BoundingBox()) else 0.0

    def clash(moving, still, move=(0, 0, 0)):
        return sum(meet(m.translate(cq.Vector(*move)), s) for m in moving for s in still)

    def way(what, moving, still, direction, far):
        """In a straight line from far away to its place, in steps."""
        steps = [0.0, 0.2, 0.5] + [1.0 + i for i in range(int(far))]
        hits = [(u, round(v, 2)) for u in steps if (v := clash(moving, still, tuple(k * u for k in direction))) > 0.02]
        say(what, not hits, f'{len(steps)} steps over {far:.0f} mm' + (f', touches at {hits[:4]}' if hits else ''))

    one = lambda s: s.solids().vals()
    board = cq.importers.importStep('fan-controller-rev-b-board.step').translate((-80, 116, ZB)).solids().vals()
    heads = [cyl(x, y, 6.0, ZT, ZT + 3.0).val() for x, y in HOLES]
    for n, (s, _) in PARTS.items():
        say(f'{n} is sound', s.val().isValid() and s.solids().size() == {'labels': len(glyphs), 'lights': 2}.get(n, 1))
    # in place
    names = {'base': one(base), 'lid': one(blank), 'lights': one(lights), 'clip on the rail': one(clipped),
             'rail': one(rail), 'board': board, 'heads of the board screws': heads}
    keys = list(names)
    for i, a in enumerate(keys):
        for b in keys[i + 1:]:
            v = clash(names[a], names[b]); say(f'{a} and {b} do not overlap', v < 0.05, f'{v:.3f} mm3')
    ink = sum(q.Volume() for q in glyphs)
    say('every letter lies in solid plastic', abs(sum(meet(q, blank.val()) for q in glyphs) - ink) < 0.01, f'{ink:.1f} mm3')
    say('room above the vent of C3 at its tallest', HIGH - ZT - CAN >= VENT + 0.5, f'{HIGH - ZT - CAN:.1f} mm, {VENT} asked for')
    # the ways in: board, rods, screws
    way('the board drops into the base', board, one(base), (0, 0, 1), 13)
    for q, name in zip(one(lights), ('FAN', 'POWER')): way(f'the {name} rod drops in from the front', [q], one(blank), (0, 0, 1), 30)
    for x, y in HOLES:
        say(f'board screw at ({x}, {y}): room for a 6 mm screwdriver', clash([cyl(x, y, 6.0, ZT + 0.1, 90).val()], board) < 0.01)
    say('board screws, M3 x 8, end inside their posts', ZT - 8 > 1.2 + 0.5, f'{ZB - ZT + 8:.1f} mm in plastic')
    say('clip screws, M3 x 8, end below the board', -P + HEAD + 8 < FLOOR + 3.6, f'{8 - P + HEAD:.1f} mm in plastic')
    # the lid: hooked in at its upper end, swung shut, and off again the same way. PATH holds angle, dx, dz of its upper lower edge
    whole = one(blank) + one(lights)

    def pose(q, a, dx, dz): return q.rotate(cq.Vector(X0, 0, RIM), cq.Vector(X0, 1, RIM), -a).translate(cq.Vector(dx, 0, dz))
    for d, what in ((CATCH + PLAY, f'with the latch bent out by {CATCH + PLAY:.2f} mm'),):
        still = one(base_at(d)) + board + heads
        hits = [(p, round(v, 2)) for p in PATH if (v := clash([pose(q, *p) for q in whole], still)) > 0.05]
        say(f'the lid swings shut and open {what}', not hits, f'{len(PATH)} steps' + (f', touches at {hits[:4]}' if hits else ''))
    nudged = [(q, i) for i, q in enumerate(board) if q.BoundingBox().zmax < ZT + 0.2 or q.BoundingBox().xmin > 55]
    wall_ = one(fin.intersect(box(50, X1, 0, 20, 0, 30)))
    for dx, dy in ((0.3, 0), (-0.3, 0), (0, 0.3), (0, -0.3)):
        v = max(clash([pose(q, *p) for q in wall_], [b.translate(cq.Vector(dx, dy, 0)) for b, _ in nudged]) for p in PATH[:14])
        say(f'the thin wall clears the slot with the board off by ({dx:+.1f}, {dy:+.1f})', v < 0.02)
    shut = one(base)
    nose = one(blank.intersect(box(FACE_IN - 1, X1, WIN0 - 2, WIN1 + 2, ZT + 0.7, SEAT + 0.01)))
    say('shut, the latch is not bent', clash(nose, shut) < 0.001)
    for dx in (-PLAY, 0, PLAY):
        say(f'shut, the latch holds the lid, pushed {dx:+.2f} mm down the rail', clash(nose, shut, (dx, 0, 0.6)) > 1.0,
            f'{NOSE + dx - ARM_IN:.2f} mm of hold')
    lugs = one(blank.intersect(box(X0, X0 + WALL, Y0, Y1, ZT + 2, LUG_TAB)).intersect(together([box(X0, 9, y + 1, y + 5.6, ZT, LUG_TAB) for y in LUGS])))
    say('shut, the three lugs hold the other end', len(lugs) == 3 and all(clash([q], shut, (PLAY, 0, 0.7)) > 0.2 for q in lugs), f'{X0 + WALL - LUG_TIP - PLAY:.2f} mm of hold')
    f, e = latch(CATCH + PLAY)
    say('latch, bent out by its hold and the play', e < 1.0, f'{CATCH + PLAY:.2f} mm, {f:.1f} N at the nose, stretched by {e:.2f} %')
    say('latch, length to thickness', (ARM_ROOT - TAB1) / ARM_T > 5, f'{(ARM_ROOT - 1 - (WIN0 + WIN1) / 2) / ARM_T:.1f}, root rounded by {SLIT / 2:.1f} mm')
    # 25 N straight up on the lid at the latch: tension and bending in the two bars beside the window, across the layers, and
    # bending of the bar above it and of the nose, in the layers. Prusa gives 11 N/mm2 for the hold between layers of its ASA;
    # about half of that is the limit here. The wires pull on the board and its screws, not on the lid
    pull = 25.0; lean = ((NOSE - ARM_IN) / 2 - ARM_T / 2)
    sides = (TAB1 - TAB0) - (WIN1 - WIN0)
    across = pull / (sides * ARM_T) + abs(pull * lean) / (sides * ARM_T ** 2 / 6)
    bar = pull * (WIN1 - WIN0) / 8 / (ARM_T * (TAB_TOP - WIN_TOP) ** 2 / 6)
    beak = pull * (FREE_X + CATCH / 2) / ((GR1 - GR0 - 0.6) * (0.5 + (NOSE - FACE_IN) * math.sqrt(3)) ** 2 / 6)
    say(f'a pull of {pull:.0f} N on the latch', across < 6 and max(bar, beak) < 15, f'{across:.1f} N/mm2 across the layers, {bar:.1f} and {beak:.1f} along them')
    swing = GAP45; bent = 100 * 3 * (RIM - GAP45) / 2 * swing / (ARM_ROOT - SLIT / 2 - 12) ** 2
    say('its tip is stopped by the wall beside it', clash(one(arm), one(fixed), (0, 0, swing + 0.4)) > 0.3, f'after {swing:.2f} mm, stretched by {bent:.2f} %')
    # tools
    mid = (GR0 + GR1) / 2; deep = SEAT + 0.05
    shaft = BACK + 0.02 + 1.75
    blade = box(shaft - 0.3, shaft + 0.3, mid - 1.75, mid + 1.75, deep, deep + 9)
    say('screwdriver, 3.5 mm, down the groove to the nose', clash([blade.val(), cyl(shaft, mid, 3.5, deep + 9, 120).val()], one(blank) + shut) < 0.01)
    say('a quarter turn frees the latch', shaft + 1.75 > NOSE + 0.2 and clash([blade.rotate((shaft, mid, 0), (shaft, mid, 1), 90).val()], one(blank)) < 0.01,
        f'it opens {shaft + 1.75 - ARM_IN:.2f} mm, {CATCH:.2f} needed, stretched by {latch(shaft + 1.75 - ARM_IN)[1]:.2f} %')
    for x, ya, yb in SCREWS:
        for y in (ya, yb): say(f'screwdriver, 4 mm, on the screw at ({x}, {y})', clash([cyl(x, y, 4.0, ZT + 9.5, 90).val()], one(blank)) < 0.01)
    say('screwdriver, 3 mm, on the trimmer', clash([cyl(TX, TY, 3.0, ZT + 12, 90).val()], one(blank)) < 0.01)
    down = cyl(X1 + 1.9 + LOAD, CM, 3.5, -1, 90)
    say('screwdriver, 3.5 mm, down to the rail latch, past the case', clash([down.val()], one(blank) + shut) < 0.01)
    # rail: hooked in at the top, turned in at the bottom, and off again with the latch pulled
    pulled = clip_at(TRAVEL - 0.05)
    say('the rail latch comes free before it stops', TRAVEL - LOAD - GRIP > 0.3, f'{TRAVEL - LOAD - GRIP:.1f} mm to spare, 0.3 of them for a wide rail')
    say('its stops hold it', clip_at(TRAVEL + 0.1).val().Volume() < pulled.val().Volume() - 1)
    for d in (0.0, 0.7, 1.4, TRAVEL - 0.05): say(f'the rail latch pulled out by {d:.2f} mm is one sound part', clip_at(d).val().isValid() and clip_at(d).solids().size() == 1)

    def turned(a, up=0.0, away=0.0):
        k = 1.3 * math.sin(math.radians(a)) + 0.02
        return pulled.rotate((XR0, 0, -P), (XR0, 1, -P), -a).val().translate(cq.Vector(-k - up, 0, away))
    off = [turned(a) for a in (0, 1, 2, 3, 4, 6, 8)] + [turned(8, u) for u in (0.5, 1.0, 1.6, 2.2, 2.8)] + [turned(8, 2.8, u) for u in (2, 5, 10, 15)]
    hits = [i for i, q in enumerate(off) if meet(q, rail.val()) > 0.05]
    say('on the rail and off it: latch pulled, bottom out by 8 degrees, up by 3 mm, away', not hits, f'{len(off)} steps' + (f', touches at {hits}' if hits else ''))
    up = TRAVEL - LOAD                                 # pushed up until the latch runs into its stops
    say('pushed up as far as the latch lets it, the upper hook still holds', meet(clip_at(TRAVEL - 0.05).val().translate(cq.Vector(-up, 0, 2)), rail.val()) > 5
        and LIP_UP - up > 0.6, f'{up:.1f} mm up at {springs(TRAVEL)[0]:.0f} N, {LIP_UP - up:.1f} mm of lip left')
    for d, what, most in ((LOAD, 'on the rail', 0.4), (LOAD + GRIP, 'as it comes free', 1.0), (TRAVEL, 'at the stops', 1.3)):
        f, e = springs(d); say(f'springs {what}', e < most, f'{d:.1f} mm, {f:.1f} N, plastic stretched by {e:.2f} %')
    print('all right' if not bad else f'{len(bad)} wrong: {bad}')
    return not bad


if __name__ == '__main__':
    for n, (s, colour) in PARTS.items():
        b = s.val().BoundingBox()
        print(f'{n:7} {b.xlen:5.1f} x {b.ylen:5.1f} x {b.zlen:5.1f} mm, {s.val().Volume() / 1000:5.1f} cm3')
        a = cq.Assembly(name=n); a.add(s, name=n + '_part', color=cq.Color(*colour)); a.export(n + '.step')
        if n in PRINT: cq.exporters.export(PRINT[n](), n + '.stl', tolerance=0.05, angularTolerance=0.2)
    both('lid-with-labels', [('lid', PRINT['lid']()), ('labels', PRINT['labels']())])
    if '--fit' in sys.argv: sys.exit(0 if fit() else 1)
