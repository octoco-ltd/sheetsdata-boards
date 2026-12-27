"""How the heat spreads on a real circuit board, and what a slot in it is worth.

    python heat.py check                                 the solver against two formulas
    python heat.py numbers <gerber folder> <kicad_pcb>   the three boards, about two minutes
    python heat.py pack    <gerber folder> <kicad_pcb> <out folder>
                                                         the same, with the pictures and heat.json

The board is our 24 V fan controller. Its sensor should feel the room and not the board, so it sits
on an arm behind a slot, and the big copper areas stop before the arm. We calculate three boards:

    built    the board as it was drawn
    filled   the slot filled with bare board
    copper   the slot filled and the copper carried on over the arm

1  read the factory files: copper, print, outline and holes. Read the pads from the KiCad board
2  cut the board and the air around it into 1.5 million small boxes
3  heat flows from a warm box to a cooler one like current through a resistor. So the board is a
   network of resistors, and one large set of equations gives the temperature of every box
4  draw the temperatures

Lengths are in mm, heat in W, temperatures in degrees C above the air around the board.
Positions are KiCad's: x to the right, y down, seen from the top.
"""

import argparse
import json
import math
import re
from dataclasses import dataclass
from pathlib import Path

import numpy as np
import pyamg
from PIL import Image, ImageDraw
from scipy import ndimage, sparse, special
from scipy.sparse.linalg import cg

# ------------------------------------------------------------------------------------------------
# What we assume

STATES = ("built", "filled", "copper")

# How well a material conducts heat, in W/(mm K). Copper is a thousand times better than the board.
COPPER = 0.385
BOARD_ALONG = 0.3e-3
BOARD_THROUGH = 0.25e-3
AIR = 0.026e-3
SOLDERED_LEG = 0.2  # a plated hole with a leg and solder in it

# How well a surface gives its heat away, in W/(mm2 K). Together 12 W/(m2 K), usual in a room.
CARRIED_OFF_BY_AIR = 6e-6
RADIATED = 6e-6
SURFACE = CARRIED_OFF_BY_AIR + RADIATED

COPPER_THICKNESS = 0.035
BOARD_THICKNESS = 1.51  # without its copper
BOARD_LAYERS = 3
PLATING = 0.018  # the copper wall of a small hole

# Air clings to the board as a thin still layer. Heat has to cross it, so its thickness follows
# from what the air carries off. It also carries heat over the slot. We cut it into thinner layers
# near the board, where the temperature changes most.
STILL_AIR = AIR / CARRIED_OFF_BY_AIR  # 4.3 mm
STILL_AIR_LAYERS = np.array([0.06, 0.10, 0.14, 0.20, 0.25, 0.25]) * STILL_AIR

CELL = 0.25  # the side of a box
PIXELS_PER_MM = 20  # how finely the Gerber files are drawn before we average them into boxes
AIR_BESIDE = math.ceil(2 * STILL_AIR) / 2  # as much still air beside the board, in half mm

# The heat each part makes, in W: every part at its own worst case, all at the same time. The real
# board should make less.
LOAD = {
    "U1": 2.184,  # the regulator
    "D1": 2.00,  # the diode that protects against a swapped supply
    "D2": 1.37,  # the regulator's diode
    "L1": 0.50,  # the coil
    "Q1": 0.158,  # the switch for the fan
    "F1": 0.103,  # the fuse
    "R8": 0.05,
    "R9": 0.0084,
    "R7": 0.005,
    "D6": 0.004,
}


def leg(length: float, inside: float) -> float:
    """W/K through a copper leg of 1.25 mm, and `inside` K/W between the leg and the part's heat."""
    return 1 / (length / (COPPER * math.pi / 4 * 1.25**2) + inside)


# A part is one point in the network. It touches the board at its pads and has a surface of its own.
# For each part: W/K to each pad, and the surface in mm2.
PARTS = {
    "U1": ({"3": 2.0}, 110),  # pad 3 is the large metal tab
    "D1": ({"1": leg(6, 5), "2": leg(6, 5)}, 240),
    "D2": ({"1": leg(3, 4), "2": leg(20, 4)}, 255),  # stands upright: one long leg
    "D3": ({"1": leg(3, 4), "2": leg(20, 4)}, 255),
    "L1": ({"1": 0.25, "2": 0.25}, 785),
    "Q1": ({"1": 0.029, "2": 0.029, "3": 0.029}, 500),
    "F1": ({"1": 0.05, "2": 0.05}, 50),
    "C1": ({"1": 0.036, "2": 0.036}, 550),
    "C2": ({"1": 0.036, "2": 0.036}, 550),
    "C3": ({"1": 0.036, "2": 0.036}, 900),
    "R7": ({"1": 0.03, "2": 0.03}, 8),
    "R8": ({"1": 0.03, "2": 0.03}, 8),
    "R9": ({"1": 0.05, "2": 0.05}, 15),
    "D6": ({"1": 0.03, "2": 0.03}, 8),
    "RT1": ({"1": 2.4e-3, "2": 2.4e-3}, 5),  # the sensor
}
SENSOR = "RT1"

# A part stands in the air and loses more heat per mm2 than the flat board. These are guesses.
PART_SURFACE_FACTOR = 1.5
SENSOR_SURFACE_FACTOR = 2.0

# Tall parts cover the board: no air touches it there. Centre, width and height, and whether round.
COVERED = {
    "U1": (118, 69.5, 10.4, 10.8, False),
    "L1": (131, 91, 17.5, 17.2, False),
    "C1": (104.5, 74, 10, 10, True),
    "C2": (104.5, 85, 10, 10, True),
    "C3": (148.5, 91, 12.5, 12.5, True),
    "RV1": (123.46, 113, 9.5, 5, False),
}
GAP_UNDER_COIL = 0.4

# "Copper carried on": both sides of the arm and of the filled slot. Left, top, right, bottom.
CARRIED_ON = (136, 103, 155.5, 115.5)
CLEARANCE = 0.2  # from the sensor's track


# ------------------------------------------------------------------------------------------------
# 1. The factory files


@dataclass(frozen=True)
class View:
    """A window on the board: the position of its left top corner, its scale and size in pixels."""

    left: float
    top: float
    pixels_per_mm: float
    width: int
    height: int

    def finer(self, times: int) -> "View":
        return View(
            self.left,
            self.top,
            self.pixels_per_mm * times,
            self.width * times,
            self.height * times,
        )

    def positions(self) -> tuple[np.ndarray, np.ndarray]:
        """x and y in mm of the middle of every pixel."""
        x = self.left + (np.arange(self.width) + 0.5) / self.pixels_per_mm
        y = self.top + (np.arange(self.height) + 0.5) / self.pixels_per_mm
        return np.meshgrid(x, y)

    def pixel(self, x: float, y: float) -> tuple[float, float]:
        return (x - self.left) * self.pixels_per_mm, (y - self.top) * self.pixels_per_mm


class Pen:
    """Draws the shapes of a Gerber file. In these files y points up, so we turn it round."""

    def __init__(self, view: View):
        self.view = view
        self.image = Image.new("1", (view.width, view.height))
        self.draw = ImageDraw.Draw(self.image)

    def pixel(self, point):
        x, y = self.view.pixel(point[0], -point[1])
        return x - 0.5, y - 0.5

    def disc(self, centre, diameter):
        x, y = self.pixel(centre)
        radius = diameter / 2 * self.view.pixels_per_mm
        self.draw.ellipse((x - radius, y - radius, x + radius, y + radius), fill=1)

    def polygon(self, points):
        if len(points) > 2:
            self.draw.polygon([self.pixel(point) for point in points], fill=1)

    def line(self, start, end, width):
        """A line with round ends."""
        along_x, along_y = end[0] - start[0], end[1] - start[1]
        length = math.hypot(along_x, along_y)
        if length > 0:
            side_x, side_y = -along_y / length * width / 2, along_x / length * width / 2
            self.polygon(
                [
                    (start[0] + side_x, start[1] + side_y),
                    (end[0] + side_x, end[1] + side_y),
                    (end[0] - side_x, end[1] - side_y),
                    (start[0] - side_x, start[1] - side_y),
                ]
            )
        self.disc(start, width)
        self.disc(end, width)

    def stamp(self, kind, sizes, centre):
        """A pad: the file describes its shape once and stamps it at many places."""
        x, y = centre
        if kind == "C":  # circle
            self.disc(centre, sizes[0])
        elif kind == "R":  # rectangle
            w, h = sizes[0] / 2, sizes[1] / 2
            self.polygon([(x - w, y - h), (x + w, y - h), (x + w, y + h), (x - w, y + h)])
        elif kind == "O":  # a rectangle with round ends
            w, h = sizes[:2]
            width = min(w, h)
            half = ((w - width) / 2, (h - width) / 2)
            self.line((x - half[0], y - half[1]), (x + half[0], y + half[1]), width)
        elif kind == "RoundRect":  # KiCad's own: a radius, then four corners
            corners = [(x + sizes[i], y + sizes[i + 1]) for i in (1, 3, 5, 7)]
            self.polygon(corners)
            for i in range(4):
                self.line(corners[i], corners[(i + 1) % 4], 2 * sizes[0])
        elif kind.startswith("Outline"):  # KiCad's own: any polygon, then an angle
            count = int(kind[len("Outline") : -1])
            turn = math.radians(sizes[2 * count])
            corners = []
            for i in range(count):
                a, b = sizes[2 * i], sizes[2 * i + 1]
                corners.append(
                    (
                        x + a * math.cos(turn) - b * math.sin(turn),
                        y + a * math.sin(turn) + b * math.cos(turn),
                    )
                )
            self.polygon(corners)
        else:
            raise SystemExit(f"This program doesn't know the pad shape {kind}.")


def arc_points(start, end, to_centre, clockwise):
    """Points on an arc, close enough together to look round."""
    centre = (start[0] + to_centre[0], start[1] + to_centre[1])
    radius = math.hypot(*to_centre)
    first = math.atan2(start[1] - centre[1], start[0] - centre[0])
    last = math.atan2(end[1] - centre[1], end[0] - centre[0])
    if clockwise and last >= first - 1e-9:
        last -= 2 * math.pi
    if not clockwise and last <= first + 1e-9:
        last += 2 * math.pi
    count = max(2, int(abs(last - first) * radius / 0.05))
    angles = [first + (last - first) * i / count for i in range(1, count + 1)]
    return [(centre[0] + radius * math.cos(a), centre[1] + radius * math.sin(a)) for a in angles]


def draw_gerber(path: Path, view: View) -> np.ndarray:
    """Which pixels a layer covers. Reads as much of the Gerber language as KiCad uses here."""
    text = path.read_text()
    if "%LPC" in text:
        raise SystemExit(f"{path.name} erases shapes, which this program doesn't do.")
    shapes = {}
    for number, kind, sizes in re.findall(r"%ADD(\d+)([A-Za-z0-9]+),?([^*]*)\*%", text):
        shapes[int(number)] = (kind, [float(size) for size in sizes.split("X") if size])

    pen = Pen(view)
    shape = ("C", [0.0])
    here = (0.0, 0.0)
    how = 1  # 1 straight, 2 clockwise, 3 the other way round
    area = None  # the corners of a filled area, while we are in one
    commands = re.sub(r"%[^%]*%", "", text).replace("\n", "").split("*")
    for command in commands:
        if not command or command.startswith("G04"):
            continue  # a comment
        if command == "G36":
            area = []
            continue
        if command == "G37":
            pen.polygon(area)
            area = None
            continue
        chosen = re.fullmatch(r"D(\d+)", command)
        if chosen and int(chosen[1]) >= 10:
            shape = shapes[int(chosen[1])]
            continue
        mode = re.match(r"G0?([123])(?!\d)", command)
        if mode:
            how = int(mode[1])
            command = command[mode.end() :]
        value = {key: int(number) for key, number in re.findall(r"([XYIJD])(-?\d+)", command)}
        if not value.keys() & {"X", "Y", "D"}:
            continue
        there = (
            value["X"] / 1e6 if "X" in value else here[0],
            value["Y"] / 1e6 if "Y" in value else here[1],
        )
        action = value.get("D", 1)
        if action == 1:  # draw to there
            points = [there]
            if how != 1:
                to_centre = (value.get("I", 0) / 1e6, value.get("J", 0) / 1e6)
                points = arc_points(here, there, to_centre, clockwise=how == 2)
            if area is not None:
                area += points
            else:
                for start, end in zip([here, *points[:-1]], points, strict=True):
                    pen.line(start, end, shape[1][0])
        elif action == 2 and area is not None:  # the next filled area begins
            pen.polygon(area)
            area = [there]
        elif action == 3:
            pen.stamp(*shape, there)
        here = there
    return np.array(pen.image)


def read_outline(path: Path) -> list[tuple[float, float]]:
    """The board's edge as a polygon. The file has its straight lines in any order."""
    lines, here = [], None
    for x, y, action in re.findall(r"^X(-?\d+)Y(-?\d+)D0([12])\*", path.read_text(), re.M):
        there = (int(x) / 1e6, -int(y) / 1e6)
        if action == "1":
            lines.append((here, there))
        here = there
    corners = [*lines.pop(0)]
    while lines:
        touching = next(line for line in lines if corners[-1] in line)
        lines.remove(touching)
        corners.append(touching[0] if touching[1] == corners[-1] else touching[1])
    return corners[:-1]


def inside(corners, x: np.ndarray, y: np.ndarray) -> np.ndarray:
    """Which points lie in a polygon: from there, a ray to the right crosses its edge an odd
    number of times."""
    result = np.zeros(x.shape, bool)
    for (x0, y0), (x1, y1) in zip(corners, [*corners[1:], corners[0]], strict=True):
        if y0 != y1:
            result ^= ((y0 > y) != (y1 > y)) & (x < x0 + (y - y0) / (y1 - y0) * (x1 - x0))
    return result


def read_holes(path: Path) -> list[tuple[float, float, float]]:
    """x, y and diameter of every hole in a drill file."""
    text = path.read_text()
    diameters = dict(re.findall(r"^T(\d+)C([\d.]+)", text, re.M))
    holes, tool = [], ""
    for chosen, x, y in re.findall(r"^(?:T(\d+)\s*$|X(-?[\d.]+)Y(-?[\d.]+))", text, re.M):
        if chosen:
            tool = chosen
        else:
            holes.append((float(x), -float(y), float(diameters[tool])))
    return holes


@dataclass(frozen=True)
class Pad:
    number: str
    x: float
    y: float
    width: float
    height: float


def read_pads(path: Path) -> dict[str, list[Pad]]:
    """Where each part's pads are, from the KiCad board. A Gerber file only knows copper."""
    parts = {}
    for footprint in re.findall(r"\n\t\(footprint.*?\n\t\)", path.read_text(), re.S):
        name = re.search(r'"Reference" "([^"]+)"', footprint)[1]
        place = re.search(r"\n\t\t\(at ([^)]*)\)", footprint)[1]
        x, y, angle = [*map(float, place.split()), 0.0][:3]
        turn = math.radians(angle)
        parts[name] = []
        pads = r'\(pad "([^"]+)" \w+ \w+\s+\(at ([^)]*)\)\s+\(size ([^)]*)\)'
        for number, at, size in re.findall(pads, footprint):
            pad_x, pad_y, pad_angle = [*map(float, at.split()), 0.0][:3]
            width, height = map(float, size.split())
            if round(pad_angle) % 180 == 90:
                width, height = height, width
            parts[name].append(
                Pad(
                    number,
                    x + pad_x * math.cos(turn) + pad_y * math.sin(turn),
                    y - pad_x * math.sin(turn) + pad_y * math.cos(turn),
                    width,
                    height,
                )
            )
    return parts


class Files:
    """Everything we need to know about the board."""

    def __init__(self, gerbers: Path, kicad: Path):
        self.outline = read_outline(gerbers / "fan-Edge_Cuts.gm1")
        self.top_copper = gerbers / "fan-F_Cu.gtl"
        self.bottom_copper = gerbers / "fan-B_Cu.gbl"
        self.top_print = gerbers / "fan-F_Silkscreen.gto"
        self.mounting_holes = read_holes(gerbers / "fan-NPTH.drl")
        self.plated_holes = read_holes(gerbers / "fan-PTH.drl")
        self.pads = read_pads(kicad)
        xs, ys = zip(*self.outline, strict=True)
        self.left, self.top, self.right, self.bottom = min(xs), min(ys), max(xs), max(ys)
        # The corners of the outline that are not corners of the whole rectangle are the slot's.
        slot = [(x, y) for x, y in self.outline if y not in (self.top, self.bottom)]
        xs, ys = zip(*slot, strict=True)
        self.slot = (min(xs), min(ys), max(xs), max(ys))

    def board_area(self, x: np.ndarray, y: np.ndarray, state: str) -> np.ndarray:
        """Which points are board, and not a hole or the slot."""
        if state == "built":
            area = inside(self.outline, x, y)
        else:
            area = (x > self.left) & (x < self.right) & (y > self.top) & (y < self.bottom)
        for hole_x, hole_y, diameter in self.mounting_holes:
            area &= np.hypot(x - hole_x, y - hole_y) > diameter / 2
        return area


# ------------------------------------------------------------------------------------------------
# 2. The board and the air in small boxes


@dataclass
class Cells:
    """What the boxes hold. Each array has one number per box, seen from the top."""

    x: np.ndarray
    y: np.ndarray
    board: np.ndarray  # the share that is board
    top_copper: np.ndarray  # the share that is copper
    bottom_copper: np.ndarray
    holes: np.ndarray  # what the metal in plated holes conducts through the board, W/(mm K)
    size: float


def average(pixels: np.ndarray, count: int) -> np.ndarray:
    """The mean of each square of count x count pixels."""
    rows, columns = pixels.shape
    return pixels.reshape(rows // count, count, columns // count, count).mean((1, 3))


def cut_into_cells(files: Files, state: str, size: float) -> Cells:
    view = View(
        files.left - AIR_BESIDE,
        files.top - AIR_BESIDE,
        PIXELS_PER_MM,
        round((files.right - files.left + 2 * AIR_BESIDE) * PIXELS_PER_MM),
        round((files.bottom - files.top + 2 * AIR_BESIDE) * PIXELS_PER_MM),
    )
    x, y = view.positions()
    board = files.board_area(x, y, state)
    top = draw_gerber(files.top_copper, view)
    bottom = draw_gerber(files.bottom_copper, view)

    if state == "copper":
        left, upper, right, lower = CARRIED_ON
        new = (x > left) & (x < right) & (y > upper) & (y < lower)
        # On the top side the copper keeps away from the track that goes to the sensor.
        connected, _ = ndimage.label(top)
        pad = next(pad for pad in files.pads[SENSOR] if pad.number == "1")
        column, row = view.pixel(pad.x, pad.y)
        track = connected == connected[int(row), int(column)]
        far_enough = ndimage.distance_transform_edt(~track) > CLEARANCE * PIXELS_PER_MM
        bottom |= new
        top |= new & far_enough

    holes = np.zeros(board.shape)
    for hole_x, hole_y, diameter in files.plated_holes:
        hole = np.hypot(x - hole_x, y - hole_y) < diameter / 2
        if diameter < 0.5:  # an empty hole: only its wall conducts
            wall = math.pi * diameter * PLATING
            holes[hole] = COPPER * wall / (hole.sum() / PIXELS_PER_MM**2)
        else:
            holes[hole] = SOLDERED_LEG

    count = round(size * PIXELS_PER_MM)
    shares = [average(a, count) for a in (x, y, board, top & board, bottom & board, holes * board)]
    return Cells(*shares, size)


# ------------------------------------------------------------------------------------------------
# 3. The network, and its solution


class HeatNetwork:
    """Points joined by paths for heat. A path of 2 W/K carries 2 W for each degree between its
    ends."""

    def __init__(self, points: int):
        self.points = points
        self.paths = []
        self.to_air = np.zeros(points)

    def add_point(self) -> int:
        self.points += 1
        self.to_air = np.append(self.to_air, 0.0)
        return self.points - 1

    def join(self, one, other, conductance):
        one, other, conductance = np.broadcast_arrays(one, other, conductance)
        used = conductance > 0
        self.paths.append((one[used], other[used], conductance[used]))

    def join_to_air(self, points, conductance):
        np.add.at(self.to_air, points, conductance)

    def solve(self, heat: np.ndarray) -> np.ndarray:
        """The temperature of every point above the air, when `heat` watts enter at each.

        What enters a point leaves it through its paths. That is one equation per point:
        the sum of conductance x (its temperature - the neighbour's) = its heat.
        """
        one, other, conductance = (np.concatenate(a) for a in zip(*self.paths, strict=True))
        total = self.to_air.copy()
        total += np.bincount(one, conductance, self.points)
        total += np.bincount(other, conductance, self.points)
        total[total == 0] = 1  # a box that nothing touches
        every = np.arange(self.points)
        matrix = sparse.csr_matrix(
            (
                np.concatenate([total, -conductance, -conductance]),
                (np.concatenate([every, one, other]), np.concatenate([every, other, one])),
            ),
            shape=(self.points, self.points),
        )
        # A direct solution would need far too much memory. Conjugate gradients come closer step by
        # step. Multigrid, which solves coarser copies of the board first, makes the steps large.
        multigrid = pyamg.smoothed_aggregation_solver(
            matrix, strength=("symmetric", {"theta": 0.02}), max_coarse=300
        )
        result, failed = cg(matrix, heat, rtol=1e-9, maxiter=600, M=multigrid.aspreconditioner())
        if failed:
            raise SystemExit("The solver didn't reach its goal.")
        return result


def network_of_layers(thickness, along, through, size) -> HeatNetwork:
    """A stack of layers cut into boxes. Boxes count layer by layer from the top, then row by row.

    `along` and `through` say how well each box conducts, in the plane and across it.
    """
    network = HeatNetwork(along.size)
    index = np.arange(along.size).reshape(along.shape)
    thick = np.asarray(thickness)[:, None, None]

    def in_series(first, second):
        """Heat crosses half of one box and then half of the next."""
        with np.errstate(divide="ignore"):
            return 1 / (1 / first + 1 / second)

    # To the box on the right and to the box below it on the page. A box is as wide as it is long,
    # so only its thickness counts.
    half = 2 * thick * along
    network.join(index[:, :, :-1], index[:, :, 1:], in_series(half[:, :, :-1], half[:, :, 1:]))
    network.join(index[:, :-1], index[:, 1:], in_series(half[:, :-1], half[:, 1:]))
    # To the layer underneath.
    half = size**2 * through / (thick / 2)
    network.join(index[:-1], index[1:], in_series(half[:-1], half[1:]))
    return network


@dataclass
class Solution:
    cells: Cells
    top: np.ndarray  # temperature of the board's top side
    parts: dict[str, float]
    heat_in: float
    heat_out: float

    @property
    def sensor(self) -> float:
        return self.parts[SENSOR]

    @property
    def on_board(self) -> np.ndarray:
        return self.cells.board > 0.5


def solve_board(files: Files, state: str, size: float = CELL) -> Solution:
    cells = cut_into_cells(files, state, size)
    area = size**2
    board = cells.board > 0.5

    covered = {}
    for part, (x, y, width, height, is_round) in COVERED.items():
        across, down = np.abs(cells.x - x), np.abs(cells.y - y)
        if is_round:
            covered[part] = np.hypot(across, down) < width / 2
        else:
            covered[part] = (across < width / 2) & (down < height / 2)
    open_top = ~np.any(list(covered.values()), axis=0)

    # The layers from the top: air, copper, board, copper, air. Beside the board, in the slot and in
    # the holes, every layer is air.
    board_along = BOARD_ALONG * cells.board + AIR * (1 - cells.board)
    board_through = BOARD_THROUGH * cells.board + AIR * (1 - cells.board) + cells.holes
    copper_through = np.where(board, COPPER, AIR)
    air_above = np.where(open_top, AIR, 0.0)
    air_below = np.full(board.shape, AIR)
    layers = [(thickness, air_above, air_above) for thickness in STILL_AIR_LAYERS[::-1]]
    top = len(layers)
    layers.append((COPPER_THICKNESS, COPPER * cells.top_copper + board_along, copper_through))
    layers += [(BOARD_THICKNESS / BOARD_LAYERS, board_along, board_through)] * BOARD_LAYERS
    bottom = len(layers)
    layers.append((COPPER_THICKNESS, COPPER * cells.bottom_copper + board_along, copper_through))
    layers += [(thickness, air_below, air_below) for thickness in STILL_AIR_LAYERS]

    thickness = [layer[0] for layer in layers]
    along = np.array([layer[1] for layer in layers])
    through = np.array([layer[2] for layer in layers])
    network = network_of_layers(thickness, along, through, size)
    index = np.arange(along.size).reshape(along.shape)

    # Heat leaves through the still air: above, below, and at the sides of the air we included.
    network.join_to_air(index[0], area * air_above / (thickness[0] / 2))
    network.join_to_air(index[-1], area * air_below / (thickness[-1] / 2))
    for layer, thick in enumerate(thickness):
        for side in (np.s_[0, :], np.s_[-1, :], np.s_[:, 0], np.s_[:, -1]):
            network.join_to_air(index[layer][side], 2 * thick * along[layer][side])

    # Heat also leaves as radiation, from both sides and from the edges. The two faces of the slot
    # only shine at each other.
    network.join_to_air(index[top], RADIATED * area * cells.board * open_top)
    network.join_to_air(index[bottom], RADIATED * area * cells.board)
    padded = np.pad(board.astype(int), 1)
    neighbours = padded[:-2, 1:-1] + padded[2:, 1:-1] + padded[1:-1, :-2] + padded[1:-1, 2:]
    left, upper, _, lower = files.slot
    at_slot = (cells.x > left - 1) & (cells.y > upper - 1) & (cells.y < lower + 1)
    open_edges = np.where(board & ~at_slot, 4 - neighbours, 0)
    for layer in range(top + 1, bottom):
        network.join_to_air(index[layer], RADIATED * size * thickness[layer] * open_edges)

    points = {}
    for part, (paths, surface) in PARTS.items():
        points[part] = point = network.add_point()
        for number, conductance in paths.items():
            # Some footprints have several pads of one number: the largest is the real one.
            pads = [pad for pad in files.pads[part] if pad.number == number]
            share = overlap(cells, max(pads, key=lambda pad: pad.width * pad.height))
            network.join(point, index[top], conductance * share / share.sum())
        factor = SENSOR_SURFACE_FACTOR if part == SENSOR else PART_SURFACE_FACTOR
        network.join_to_air(point, surface * SURFACE * factor)
    under_coil = covered["L1"] & (cells.top_copper < 0.5)
    network.join(points["L1"], index[top], under_coil * area * AIR / GAP_UNDER_COIL)

    heat = np.zeros(network.points)
    for part, watts in LOAD.items():
        heat[points[part]] = watts
    result = network.solve(heat)
    return Solution(
        cells,
        result[index[top]],
        {part: float(result[point]) for part, point in points.items()},
        float(heat.sum()),
        float((network.to_air * result).sum()),
    )


def overlap(cells: Cells, pad: Pad) -> np.ndarray:
    """The area that each box shares with a pad, in mm2."""
    sides = []
    for middle, centre, length in ((cells.x, pad.x, pad.width), (cells.y, pad.y, pad.height)):
        start = np.maximum(middle - cells.size / 2, centre - length / 2)
        end = np.minimum(middle + cells.size / 2, centre + length / 2)
        sides.append(np.maximum(end - start, 0))
    return sides[0] * sides[1]


# ------------------------------------------------------------------------------------------------
# 4. The pictures

# From dark violet over red and yellow to white. Every colour is lighter than the one before it, so
# the picture also works without colours. Between two of them we mix evenly.
RAMP = (
    "#241446",
    "#4b1566",
    "#7d1a72",
    "#b02468",
    "#d93f57",
    "#f06a62",
    "#fb9f7c",
    "#fdd07f",
    "#fdf0a6",
    "#fffdf0",
)
LIGHT_PRINT = (255, 255, 255)
DARK_PRINT = (40, 10, 50)
PRINT_STRENGTH = 0.5
FILLED_PRINT_STRENGTH = 0.12  # large filled shapes would hide the temperature

# The whole board stands exactly where it stands in the page's picture of the current: 60.8 mm of
# board and margin fill the height, and the middle is 37.925 mm from the board's left edge.
WHOLE_SCALE = 1196 / 60.8
WHOLE = View(80 + 37.925 - 1104 / WHOLE_SCALE, 60 - 2.4, WHOLE_SCALE, 2208, 1196)
# The corner with the slot and the sensor, for a phone.
CORNER = View(117, 86, 27, 1080, 837)
# Name of the picture, what it shows, the hottest temperature on its scale.
PICTURES = (("board", "heat", WHOLE, 80), ("corner", "heat-corner", CORNER, 30))


def colours(share: np.ndarray) -> np.ndarray:
    """The ramp's colour for 0 to 1, as red, green and blue."""
    stops = np.array([[int(code[i : i + 2], 16) for i in (1, 3, 5)] for code in RAMP], float)
    at = np.linspace(0, 1, len(stops))
    return np.stack([np.interp(share, at, stops[:, channel]) for channel in range(3)], axis=-1)


def draw_picture(files: Files, state: str, solution: Solution, view: View, hottest: float):
    """The temperature of the top side, with the board's own print over it."""
    cells, x_y = solution.cells, view.positions()
    # Give the boxes beside the board the temperature of the nearest board, so that the edge isn't
    # mixed with air. Then read the temperature between the middles of the boxes.
    nearest = ndimage.distance_transform_edt(
        ~solution.on_board, return_distances=False, return_indices=True
    )
    temperature = solution.top[tuple(nearest)]
    column = (x_y[0] - cells.x[0, 0]) / cells.size
    row = (x_y[1] - cells.y[0, 0]) / cells.size
    smooth = ndimage.map_coordinates(temperature, [row, column], order=1, mode="nearest")
    picture = colours(smooth / hottest)

    # Four by four points in each pixel give smooth edges to the print and the board.
    fine = view.finer(4)
    ink = average(draw_gerber(files.top_print, fine), 4)
    # A word or a symbol is light on dark colours and dark on light ones, but never half and half.
    from_ink = ndimage.distance_transform_edt(ink == 0)
    word, words = ndimage.label(from_ink < 0.3 * view.pixels_per_mm)
    brightness = picture @ [0.2126, 0.7152, 0.0722]
    is_dark = ndimage.mean(brightness, np.where(ink > 0, word, 0), range(words + 1)) < 115
    print_colour = np.where(is_dark[word][..., None], LIGHT_PRINT, DARK_PRINT)
    into_shape = ndimage.distance_transform_edt(ink > 0) / view.pixels_per_mm
    strength = np.where(into_shape > 0.25, FILLED_PRINT_STRENGTH, PRINT_STRENGTH)
    ink = (ink * strength)[..., None]
    picture = picture * (1 - ink) + print_colour * ink
    solid = average(files.board_area(*fine.positions(), state), 4)[..., None] * 255
    return Image.fromarray(np.concatenate([picture, solid], axis=-1).round().astype(np.uint8))


def facts(files: Files, solutions: dict[str, Solution]) -> dict:
    """What a page needs to know: the numbers, the ramp, and where things are in the pictures."""

    def corner_and_size(view, left, top, right, bottom):
        """As shares of the picture's width and height."""
        x, y = view.pixel(left, top)
        scale = view.pixels_per_mm
        shares = (x, y, (right - left) * scale, (bottom - top) * scale)
        sizes = (view.width, view.height) * 2
        return [round(share / size, 5) for share, size in zip(shares, sizes, strict=True)]

    pads = files.pads[SENSOR]
    sensor = [sum(pad.x for pad in pads) / len(pads), sum(pad.y for pad in pads) / len(pads)]
    pictures = {}
    for name, file, view, hottest in PICTURES:
        pictures[name] = {
            "files": {state: f"{file}-{state}.webp" for state in STATES},
            "size": [view.width, view.height],
            "scale": [0, hottest],
            "board": corner_and_size(view, files.left, files.top, files.right, files.bottom),
            "slot": corner_and_size(view, *files.slot),
            "sensor": corner_and_size(view, *sensor, *sensor)[:2],
        }
    return {
        "load": round(sum(LOAD.values()), 1),
        "air": round(SURFACE * 1e6),
        "states": {
            state: {
                "sensor": round(solution.sensor, 1),
                "mean": round(float(solution.top[solution.on_board].mean()), 1),
                "max": round(float(solution.top[solution.on_board].max()), 1),
            }
            for state, solution in solutions.items()
        },
        "ramp": RAMP,
        "pictures": pictures,
    }


# ------------------------------------------------------------------------------------------------
# The commands


def solve_all(files: Files, size: float) -> dict[str, Solution]:
    print("All temperatures in degrees C above the air.")
    solutions = {}
    for state in STATES:
        solutions[state] = solution = solve_board(files, state, size)
        top = solution.top[solution.on_board]
        hottest = max(solution.parts, key=solution.parts.get)
        print(
            f"{state:7} sensor {solution.sensor:5.2f}   board, mean {top.mean():4.1f}, "
            f"hottest {top.max():4.1f}   hottest part {hottest} {solution.parts[hottest]:.0f}   "
            f"heat in {solution.heat_in:.4f} W, out {solution.heat_out:.4f} W",
            flush=True,
        )
        if abs(solution.heat_out / solution.heat_in - 1) > 1e-3:
            raise SystemExit("Heat got lost on the way, so these numbers can't be right.")
    return solutions


def check_fin(size: float):
    """A strip of bare board, 15 mm long, warm at one end: does the other end get as warm as the
    formula for a cooling fin says?"""
    length, width, thickness, layers, surface = 15, 10, 1.6, 8, 10e-6
    shape = (layers, round(width / size), round(length / size) + 1)
    conducts = np.full(shape, BOARD_ALONG)
    layer = thickness / layers
    network = network_of_layers([layer] * layers, conducts, conducts, size)
    index = np.arange(conducts.size).reshape(shape)
    through_half = layer / 2 / BOARD_ALONG
    network.join_to_air(index[[0, -1]], size**2 / (1 / surface + through_half))
    # Hold the first column at 1 degree: tie it strongly to something that is 1 degree warm.
    strong = 10.0
    network.join_to_air(index[:, :, 0], strong)
    heat = np.zeros(network.points)
    heat[index[:, :, 0]] = strong
    tip = network.solve(heat)[index[:, :, -1]].mean()
    # The formula, with the way from the middle of the strip to its faces added to the surface.
    outward = 1 / (1 / surface + thickness / 2 / BOARD_ALONG / 3)
    per_mm = math.sqrt(2 * outward / (BOARD_ALONG * thickness))
    formula = math.cosh(per_mm * size / 2) / math.cosh(per_mm * (length + size / 2))
    report(f"strip, boxes of {size} mm, far end", tip, formula)


def check_round_plate(size: float):
    """A round board with copper on both sides and 1 W on a disc in the middle of the top. The
    temperatures of the two sides follow from Bessel functions."""
    radius, source, thickness, surface = 30, 5, 1.53, 10e-6
    count = round((2 * radius + 2) / size)
    middle = (np.arange(count) + 0.5) * size - radius - 1
    x, y = np.meshgrid(middle, middle)
    distance = np.hypot(x, y)
    plate = distance < radius
    copper, board = COPPER * plate, BOARD_ALONG * plate
    conducts = np.array([copper, board, board, board, copper])
    thicknesses = [COPPER_THICKNESS, *[thickness / 3] * 3, COPPER_THICKNESS]
    network = network_of_layers(thicknesses, conducts, conducts, size)
    index = np.arange(conducts.size).reshape(conducts.shape)
    network.join_to_air(index[[0, -1]], surface * size**2 * plate)
    heat = np.zeros(network.points)
    heat[index[0][distance < source]] = 1 / (distance < source).sum()
    result = network.solve(heat)

    def disc_on_plate(loss):
        """One sheet that loses `loss` W/(mm2 K) everywhere, with 1 W on the disc."""
        sheet = COPPER_THICKNESS * COPPER + thickness / 2 * BOARD_ALONG
        reach = math.sqrt(sheet / loss)
        near, far = source / reach, radius / reach
        edge = special.k1(far) / special.i1(far)
        alone = 1 / (math.pi * source**2 * loss)
        # Inside and outside the disc, temperature and flow have to agree at its rim.
        inner, outer = np.linalg.solve(
            [
                [special.i0(near), -(special.k0(near) + edge * special.i0(near))],
                [special.i1(near), special.k1(near) - edge * special.i1(near)],
            ],
            [-alone, 0],
        )

        def temperature(r):
            if r < source:
                return alone + inner * special.i0(r / reach)
            return outer * (special.k0(r / reach) + edge * special.i0(r / reach))

        return temperature

    # What the two sides have in common, and what they differ by, each spread on their own.
    common = disc_on_plate(surface)
    different = disc_on_plate(surface + 2 * BOARD_ALONG / thickness)
    row = count // 2
    for wanted in (1, 8, 28):
        column = int(np.argmin(np.abs(distance[row] - wanted)))
        r = distance[row, column]
        half_sum, half_difference = common(r) / 2, different(r) / 2
        where = f"round plate, boxes of {size} mm, {r:.1f} mm from the middle"
        report(f"{where}, top", result[index[0, row, column]], half_sum + half_difference)
        report(f"{where}, bottom", result[index[-1, row, column]], half_sum - half_difference)


def report(what: str, ours: float, formula: float):
    difference = ours / formula - 1
    print(f"{what}: {ours:.4f}, formula {formula:.4f}, difference {difference:+.2%}")
    if abs(difference) > 0.01:
        raise SystemExit("That is more than 1 %.")


def main():
    parser = argparse.ArgumentParser(description="How the heat spreads on a circuit board.")
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("check", help="compare the solver with two formulas")
    for name, what in (("numbers", "solve the three boards"), ("pack", "and draw them")):
        command = commands.add_parser(name, help=what)
        command.add_argument("gerbers", type=Path, help="folder with the unpacked Gerber files")
        command.add_argument("kicad", type=Path, help="the board, fan.kicad_pcb")
        command.add_argument("--cell", type=float, default=CELL, help="0.25 (mm), or 0.5: quicker")
        if name == "pack":
            command.add_argument("out", type=Path, help="folder for the pictures and heat.json")
    arguments = parser.parse_args()

    if arguments.command == "check":
        for size in (0.5, 0.25):
            check_fin(size)
            check_round_plate(size)
        return
    files = Files(arguments.gerbers, arguments.kicad)
    solutions = solve_all(files, arguments.cell)
    if arguments.command == "pack":
        arguments.out.mkdir(parents=True, exist_ok=True)
        for _, file, view, hottest in PICTURES:
            for state, solution in solutions.items():
                picture = draw_picture(files, state, solution, view, hottest)
                picture.save(arguments.out / f"{file}-{state}.webp", quality=82, method=6)
        text = json.dumps(facts(files, solutions), indent=2)
        # A list of plain numbers or words fits on one line.
        text = re.sub(
            r"\[[^\[\]{}]*\]",
            lambda found: found[0].replace("\n", "").replace("  ", "").replace(",", ", "),
            text,
        )
        (arguments.out / "heat.json").write_text(text + "\n")


if __name__ == "__main__":
    main()
