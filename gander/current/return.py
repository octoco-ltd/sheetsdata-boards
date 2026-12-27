"""How the current of one wire finds its way back through the ground copper of a real circuit board.

    python return.py check                          the solver against a formula, about a minute
    python return.py numbers <gerbers>              the board at eight frequencies
    python return.py pack    <gerbers> <out folder> all 41 of the slider, written down for the page

The board is Gander, our alarm controller. The wire carries the 4 MHz clock from the processor U1 to
the LoRa module U2. Whatever flows out through the wire comes back through the ground, and there it
may choose between a short way with little resistance and one under the wire, which makes a smaller
loop. The faster the current changes, the more the loop counts.

1  read the factory files: Gerber copper with the names of nets and pads, and the drill file
2  cut the ground copper of layers 1, 2 and 4 into cells of 0.25 mm. Neighbours are joined by
   resistors, the layers by the copper walls of the vias
3  every cell's current makes a magnetic field that pushes on every other cell's, and so does the
   wire's. That is the partial inductance between them
4  for each frequency, solve for the currents: around every loop the voltages add up to zero, and in
   every cell as much flows out as flows in
5  write what the page draws

Positions are in mm, x to the right and y down, from the board's left top corner. All else is in
A, V, Ohm, H and Hz.
"""

import argparse
import gzip
import json
import math
import re
import struct
from collections import defaultdict
from dataclasses import dataclass, field
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw
from scipy import fft, integrate, sparse
from scipy.sparse.linalg import LinearOperator, gmres, splu

# ------------------------------------------------------------------------------------------------
# What we assume

MU0 = 4e-7 * math.pi
COPPER = 5.8e7  # S/m, at 20 C
PLATING = 18e-6  # m, the copper wall of a hole

# The layers from the top down: the file's name, the copper in m, and the depth of its middle in mm.
# From the board's own stack-up: 0.2104 mm to the second layer, a core of 1.065 mm, 0.2104 mm again.
LAYERS = {
    "F_Cu": (35e-6, 0.0),
    "In1_Cu": (15.2e-6, 0.2355),
    "In2_Cu": (15.2e-6, 1.3157),
    "B_Cu": (35e-6, 1.5512),
}
SHEETS = ("F_Cu", "In1_Cu", "B_Cu")  # those with ground copper
BOARD = (120, 68)  # mm

WIRE = "/Controller and radios/SCK"
FROM, TO = "U1.17", "U2.18"  # the wire's ends
ENTERS = ("U2.12", "U2.20", "U2.22")  # where the return starts: a third at each of these pads
LEAVES = ("U1.57",)  # and where it ends: the large pad under the processor

# The slider's frequencies: 41 steps, equal on a logarithmic scale to about 1 %, so that the speeds
# with a name fall on a step. Each is what the page shows, two digits.
NAMED = {0: 1e3, 5: 2.7e3, 22: 100e3, 32: 750e3, 40: 4e6}
STORED = 2  # every other step is stored; the page blends its neighbours for the ones between

NEAR = 2.0  # mm to each side of the wire that count as "under the wire"
SECTION = (66.0, 78.0)  # mm, where we look: the wire runs straight there. The mean over all cuts


def frequencies() -> list[float]:
    steps = sorted(NAMED)
    every = np.interp(range(steps[-1] + 1), steps, [math.log(NAMED[k]) for k in steps])
    return [float(f"{math.exp(value):.1e}") for value in every]


# ------------------------------------------------------------------------------------------------
# 1. The factory files


@dataclass
class Shape:
    """Copper: a disc, a line with round ends, or an area. An area may have a rim of its own."""

    points: list[tuple[float, float]]
    width: float = 0  # of the line, the disc or the rim
    area: bool = False
    net: str = ""
    pad: str = ""  # "U1.17"


def read_gerber(path: Path) -> list[Shape]:
    """As much of the Gerber language as KiCad uses for this board."""
    text = path.read_text()
    if "%LPC" in text:
        raise SystemExit(f"{path.name} erases shapes, which this program doesn't do.")
    stamps, macros, shapes = {}, {}, []
    net = pad = ""
    here, stamp, corners = (0.0, 0.0), ("C", [0.0]), None
    turn = 0  # 0 for straight lines, 1 for arcs clockwise, -1 for arcs the other way round

    def flash(x, y):
        kind, size = stamp
        rim, area = 0.0, True
        if kind == "C":
            points, rim, area = [(0, 0)], size[0], False
        elif kind == "R":
            w, h = size[0] / 2, size[1] / 2
            points = [(-w, -h), (w, -h), (w, h), (-w, h)]
        elif kind == "O":
            w, h = size[:2]
            rim, area = min(w, h), False
            points = [((rim - w) / 2, (rim - h) / 2), ((w - rim) / 2, (h - rim) / 2)]
        elif kind == "RoundRect":  # KiCad's own: a radius, then four corners
            rim, points = 2 * size[0], [(size[i], -size[i + 1]) for i in (1, 3, 5, 7)]
        else:  # KiCad's own polygon: the macro holds its corners, the stamp its angle
            turn = math.radians(size[0])
            points = [
                (a * math.cos(turn) - b * math.sin(turn), -a * math.sin(turn) - b * math.cos(turn))
                for a, b in macros[kind]
            ]
        shapes.append(Shape([(x + a, y + b) for a, b in points], rim, area, net, pad))

    for extended, command in re.findall(r"%([^%]*)%|([^*%]*)\*", text.replace("\n", "")):
        if extended:
            for word in [extended[:-1]] if extended.startswith("AM") else extended.split("*"):
                if word.startswith("TO.N,"):
                    net = word[5:]
                elif word.startswith("TO.P,"):
                    pad = ".".join(word[5:].split(",")[:2])
                elif word == "TD":
                    net = pad = ""
                elif outline := re.match(r"AM(FreePoly\d+)\*4,1,\d+,(.*),\$1", word):
                    size = [float(value) for value in outline[2].split(",")]
                    macros[outline[1]] = list(zip(size[::2], size[1::2], strict=True))
                elif new := re.match(r"ADD(\d+)([A-Za-z0-9]+),?(.*)", word):
                    stamps[int(new[1])] = (new[2], [float(v) for v in new[3].split("X") if v])
            continue
        if command == "G36":
            corners = []
        elif command == "G37":
            shapes.append(Shape(corners, 0, True, net))
            corners = None
        elif chosen := re.fullmatch(r"D(\d\d+)", command):
            stamp = stamps[int(chosen[1])]
        elif mode := re.fullmatch(r"G0([123])", command):
            turn = (0, 1, -1)[int(mode[1]) - 1]
        elif re.match(r"[XYD]", command):
            value = {key: int(number) for key, number in re.findall(r"([XYIJD])(-?\d+)", command)}
            there = (
                value["X"] / 1e6 if "X" in value else here[0],
                BOARD[1] - value["Y"] / 1e6 if "Y" in value else here[1],
            )
            if value["D"] == 3:
                flash(*there)
            elif corners is not None:
                corners.append(there)
            elif value["D"] == 1:
                points = [here, there]
                if turn:
                    points = arc(
                        here, there, value.get("I", 0) / 1e6, -value.get("J", 0) / 1e6, turn
                    )
                shapes += [
                    Shape([a, b], stamp[1][0], False, net) for a, b in zip(points, points[1:])
                ]
            here = there
    return shapes


def arc(start, end, i, j, turn) -> list[tuple[float, float]]:
    """Points on an arc round start + (i, j). With y down, clockwise is the way angles grow."""
    x, y, radius = start[0] + i, start[1] + j, math.hypot(i, j)
    first, last = (math.atan2(p[1] - y, p[0] - x) for p in (start, end))
    way = (last - first) * turn % (2 * math.pi) or 2 * math.pi
    count = max(4, math.ceil(way * radius / 0.15))
    angles = [first + turn * way * k / count for k in range(1, count)]
    return [start, *((x + radius * math.cos(a), y + radius * math.sin(a)) for a in angles), end]


def read_holes(path: Path) -> list[tuple[float, float, float]]:
    """x, y and diameter of every hole in a drill file."""
    text = path.read_text()
    diameters = dict(re.findall(r"^T(\d+)C([\d.]+)", text, re.M))
    holes, tool = [], ""
    for chosen, x, y in re.findall(r"^(?:T(\d+)\s*$|X(-?[\d.]+)Y(-?[\d.]+))", text, re.M):
        if chosen:
            tool = chosen
        else:
            holes.append((float(x), BOARD[1] - float(y), float(diameters[tool])))
    return holes


def coverage(shapes: list[Shape], pixels_per_mm: float) -> np.ndarray:
    """Which pixels of the board some shapes cover."""
    image = Image.new("1", (round(BOARD[0] * pixels_per_mm), round(BOARD[1] * pixels_per_mm)))
    draw = ImageDraw.Draw(image)

    def disc(x, y, radius):
        draw.ellipse((x - radius, y - radius, x + radius, y + radius), fill=1)

    for shape in shapes:
        points = [(x * pixels_per_mm - 0.5, y * pixels_per_mm - 0.5) for x, y in shape.points]
        radius = shape.width / 2 * pixels_per_mm
        if shape.area:
            draw.polygon(points, fill=1)
        if not radius:
            continue
        ends = zip(points, points[1:] + points[:1], strict=True) if len(points) > 1 else ()
        for (x0, y0), (x1, y1) in ends:
            if length := math.hypot(x1 - x0, y1 - y0):
                a, b = -(y1 - y0) / length * radius, (x1 - x0) / length * radius
                draw.polygon(
                    [(x0 + a, y0 + b), (x1 + a, y1 + b), (x1 - a, y1 - b), (x0 - a, y0 - b)], fill=1
                )
        for point in points:
            disc(*point, radius)
    return np.array(image)


class Files:
    """Everything we need to know about the board."""

    def __init__(self, folder: Path):
        self.folder = folder
        self.copper = {name: read_gerber(folder / f"Gander-{name}.gbr") for name in LAYERS}
        self.holes = read_holes(folder / "Gander-PTH.drl")

    def pad(self, name: str) -> Shape:
        return next(s for s in self.copper["F_Cu"] if s.pad == name)

    def wire(self) -> list[tuple]:
        """The wire's straight pieces from FROM to TO: x0, y0, x1, y1, layer and width."""

        def key(x, y):
            return round(x, 1), round(y, 1)

        joined = defaultdict(list)
        for layer, shapes in self.copper.items():
            for shape in shapes:
                if (
                    shape.net == WIRE
                    and not shape.pad
                    and not shape.area
                    and len(shape.points) == 2
                ):
                    a, b = shape.points
                    if math.dist(a, b) > 0:
                        joined[key(*a)].append((key(*b), (*a, *b, layer, shape.width)))
                        joined[key(*b)].append((key(*a), (*b, *a, layer, shape.width)))
        middle = [np.mean(self.pad(name).points, axis=0) for name in (FROM, TO)]
        here, end = (min(joined, key=lambda k, m=m: math.dist(k, m)) for m in middle)
        ways = [(here, [])]
        for place, way in ways:  # nowhere does it fork for long: try every way
            if place == end:
                return way
            been = {key(*piece[:2]) for piece in way}
            ways += [(on, [*way, piece]) for on, piece in joined[place] if on not in been]
        raise SystemExit("The wire doesn't reach its end.")


# ------------------------------------------------------------------------------------------------
# 2. The ground in cells


@dataclass
class Sheets:
    """The ground copper in square cells: resistors between neighbours, and through the vias."""

    h: float  # mm, a cell's side
    depth: list[float]  # mm, of each layer
    right: np.ndarray  # S, to the right neighbour: layer, row, column
    down: np.ndarray  # S, to the one below
    links: list[tuple[int, int, float, float]] = field(default_factory=list)
    # ^ from cell, to cell on the next layer, Ohm, H
    there: np.ndarray | None = None  # the cells that are ground copper

    @property
    def shape(self) -> tuple[int, int, int]:
        return self.right.shape


def join(copper: np.ndarray, pixels: int, siemens: float) -> tuple[np.ndarray, np.ndarray]:
    """What joins the middles of neighbouring cells, to the right and down.

    Between two middles lie `pixels` rows of `pixels` pixels. A row conducts only if all of it is
    copper: so no gap in the copper is ever bridged, however thin it is.
    """

    def to_the_right(copper):
        rows, columns = copper.shape[0] // pixels, copper.shape[1] // pixels
        half = pixels // 2
        between = copper[:, half : half + (columns - 1) * pixels].reshape(-1, columns - 1, pixels)
        whole = between.all(2).reshape(rows, pixels, columns - 1).mean(1)
        return siemens * np.pad(whole, ((0, 0), (0, 1)))

    return to_the_right(copper), to_the_right(copper.T).T


FINE = 48  # pixels per mm


def cut_board(files: Files, h: float) -> Sheets:
    pixels = round(FINE * h)
    right, down = [], []
    for name in SHEETS:
        ground = coverage([s for s in files.copper[name] if s.net == "GND"], pixels / h)
        a, b = join(ground, pixels, COPPER * LAYERS[name][0])
        right.append(a)
        down.append(b)
    depth = [LAYERS[name][1] for name in SHEETS]
    sheets = Sheets(h, depth, np.array(right), np.array(down))
    lands = [s for s in files.copper["F_Cu"] if s.net == "GND" and (s.pad or len(s.points) == 1)]
    land = coverage(lands, FINE)
    _, rows, columns = sheets.shape
    for x, y, diameter in files.holes:
        if not land[int(y * FINE), int(x * FINE)]:
            continue  # another net's
        cell = int(y / h) * columns + int(x / h)
        for k in range(len(SHEETS) - 1):
            a, b = k * rows * columns + cell, (k + 1) * rows * columns + cell
            length = depth[k + 1] - depth[k]
            ohm = length * 1e-3 / (COPPER * math.pi * diameter * 1e-3 * PLATING)
            henry = (
                MU0 / (2 * math.pi) * length * 1e-3 * max(0, math.log(4 * length / diameter) - 1)
            )
            sheets.links.append((a, b, ohm, henry))
    keep_largest(sheets)
    return sheets


def keep_largest(sheets: Sheets):
    """Only the ground itself: slivers at the edges and copper that no via reaches carry nothing."""
    cell = np.arange(sheets.right.size).reshape(sheets.shape)
    right, down = sheets.right > 0, sheets.down > 0
    start = np.r_[cell[right], cell[down], [link[0] for link in sheets.links]].astype(int)
    end = np.r_[cell[right] + 1, cell[down] + sheets.shape[2], [link[1] for link in sheets.links]]
    graph = sparse.coo_matrix((np.ones(len(start)), (start, end.astype(int))), (cell.size,) * 2)
    _, piece = sparse.csgraph.connected_components(graph, directed=False)
    sheets.there = (piece == np.bincount(piece).argmax()).reshape(sheets.shape)
    sheets.right *= sheets.there
    sheets.down *= sheets.there
    sheets.links = [link for link in sheets.links if sheets.there.flat[link[0]]]


def spread(sheets: Sheets, shape: Shape, amps: float) -> np.ndarray:
    """A current that enters evenly over a pad on the top layer."""
    pixels = round(FINE * sheets.h)
    _, rows, columns = sheets.shape
    part = coverage([shape], FINE).reshape(rows, pixels, columns, pixels).mean((1, 3))
    part *= sheets.there[0]
    result = np.zeros(sheets.shape)
    result[0] = amps * part / part.sum()
    return result


# ------------------------------------------------------------------------------------------------
# 3. The magnetic field. A current between two neighbouring cells flows in a square patch as large
#    as a cell. Two patches with currents in the same direction are coupled by
#        mu0 / (4 pi) x the mean of 1 / distance x the patch's area,
#    and patches whose currents cross at a right angle are not coupled at all.


def mean_inverse_distance(across: np.ndarray, along: np.ndarray, z: float, h: float) -> np.ndarray:
    """1 / distance in 1/mm, averaged over two parallel squares of side h."""

    def integrated(x, y):  # 1 / r, twice over x and twice over y (Hoer and Love, 1965)
        r = np.sqrt(x * x + y * y + z * z) + 1e-30
        ln_x = np.log(np.maximum(x + r, 1e-30))
        ln_y = np.log(np.maximum(y + r, 1e-30))
        result = (y * y - z * z) / 2 * x * ln_x + (x * x - z * z) / 2 * y * ln_y
        result -= (x * x + y * y - 2 * z * z) * r / 6
        if z:
            result -= x * y * z * np.arctan(x * y / (z * r))
        return result

    x, y = np.abs(across), np.abs(along)
    far = np.hypot(x, y) > 12 * h
    exact = sum(
        a * b * integrated(np.where(far, 0, x + i * h), np.where(far, 0, y + j * h))
        for i, a in ((-1, 1), (0, -2), (1, 1))
        for j, b in ((-1, 1), (0, -2), (1, 1))
    )
    return np.where(far, 1 / np.sqrt(x * x + y * y + z * z + 1e-30), exact / h**4)


class Field:
    """The voltage that all currents induce along every patch, for 1 radian a second.

    The coupling depends only on how far apart two patches are. So the sum over all pairs is a
    convolution, and the fast Fourier transform makes short work of it.
    """

    def __init__(self, sheets: Sheets):
        layers, rows, columns = sheets.shape
        h = sheets.h
        self.box = (fft.next_fast_len(2 * rows), fft.next_fast_len(2 * columns))
        self.shape = sheets.shape
        x, y = (np.minimum(np.arange(n), n - np.arange(n)) * h for n in reversed(self.box))
        self.coupling = {}
        for z in {abs(a - b) for a in sheets.depth for b in sheets.depth}:
            henry = MU0 / (4 * math.pi) * h * h * 1e-3
            henry = henry * mean_inverse_distance(*np.meshgrid(x, y), z, h)
            self.coupling[z] = fft.fft2(henry, workers=2).real.astype(np.float32)
        self.depth = sheets.depth
        self.own = henry_of_a_patch(h)

    def __call__(self, currents: np.ndarray) -> np.ndarray:
        """For the currents to the right, or for those down."""
        layers, rows, columns = self.shape
        waves = fft.fft2(currents.astype(np.complex64), self.box, workers=2)
        result = np.empty(self.shape, complex)
        for a in range(layers):
            total = sum(
                self.coupling[abs(self.depth[a] - self.depth[b])] * waves[b] for b in range(layers)
            )
            result[a] = fft.ifft2(total, workers=2)[:rows, :columns]
        return result


def henry_of_a_patch(h: float) -> float:
    return (
        MU0
        / (4 * math.pi)
        * h
        * h
        * 1e-3
        * float(mean_inverse_distance(np.zeros(1), np.zeros(1), 0, h)[0])
    )


def push_of_the_wire(sheets: Sheets, wire: list[tuple], down: bool) -> np.ndarray:
    """H: the coupling between the wire, with its current along its middle, and every patch."""
    layers, rows, columns = sheets.shape
    h, points = sheets.h, 6
    result = np.zeros(sheets.shape)
    inside = ((np.arange(points) + 0.5) / points - 0.5) * h
    x = (np.arange(columns) + (0.5 if down else 1.0)) * h
    y = (np.arange(rows) + (1.0 if down else 0.5)) * h
    x, y = np.add.outer(x, inside).ravel(), np.add.outer(y, inside).ravel()[:, None]
    for x0, y0, x1, y1, layer, width in wire:
        length = math.hypot(x1 - x0, y1 - y0)
        along = ((x1 - x0) / length, (y1 - y0) / length)
        if abs(along[down]) < 1e-9:
            continue
        s = (x - x0) * along[0] + (y - y0) * along[1]
        for k in range(layers):
            z = sheets.depth[k] - LAYERS[layer][1]
            beside = ((x - x0) * along[1] - (y - y0) * along[0]) ** 2 + z * z + (0.22 * width) ** 2
            beside = np.sqrt(beside)
            reach = np.arcsinh(s / beside) - np.arcsinh((s - length) / beside)
            reach = reach.reshape(rows, points, columns, points).mean((1, 3))
            result[k] += MU0 / (4 * math.pi) * h * 1e-3 * along[down] * reach
    return result


# ------------------------------------------------------------------------------------------------
# 4. The currents


@dataclass
class Flow:
    """The return at one frequency, for 1 A in the wire. Complex: the real part is what flows while
    the wire's current is at its peak, the imaginary part a quarter of a period later."""

    hertz: float
    right: np.ndarray
    down: np.ndarray
    ohm: float  # the heat of all these currents, for 1 A
    rounds: int
    error: float


class Ground:
    def __init__(self, sheets: Sheets, wire: list[tuple], enters: np.ndarray):
        self.sheets, self.field = sheets, Field(sheets)
        n = int(np.prod(sheets.shape))
        columns = sheets.shape[2]
        cell = np.arange(n).reshape(sheets.shape)
        self.to_right, self.to_down = sheets.right > 0, sheets.down > 0
        links = np.array(sheets.links or np.zeros((0, 4)))
        start = np.r_[cell[self.to_right], cell[self.to_down], links[:, 0].astype(int)]
        end = np.r_[cell[self.to_right] + 1, cell[self.to_down] + columns, links[:, 1].astype(int)]
        m = len(start)
        self.ohm = np.r_[
            1 / sheets.right[self.to_right], 1 / sheets.down[self.to_down], links[:, 2]
        ]
        self.link_henry = np.r_[np.zeros(m - len(links)), links[:, 3]]
        self.own_henry = np.r_[np.full(m - len(links), self.field.own), np.zeros(len(links))]
        self.split = np.cumsum([self.to_right.sum(), self.to_down.sum()])
        self.push = np.r_[
            push_of_the_wire(sheets, wire, down=False)[self.to_right],
            push_of_the_wire(sheets, wire, down=True)[self.to_down],
            np.zeros(len(links)),
        ]
        # In the first cell the voltage is 0, so it needs no equation.
        self.nodes = np.flatnonzero(sheets.there)[1:]
        both, ones = np.r_[start, end], np.ones(m)
        meets = sparse.coo_matrix((np.r_[ones, -ones], (both, np.tile(np.arange(m), 2))), (n, m))
        self.meets = meets.tocsr()[self.nodes]
        self.enters = enters.ravel()[self.nodes]
        self.last = None

    def induced(self, currents: np.ndarray) -> np.ndarray:
        """V along every way between cells, for 1 radian a second."""
        a, b = self.split
        result = currents * self.link_henry
        for there, part in ((self.to_right, slice(0, a)), (self.to_down, slice(a, b))):
            sheet = np.zeros(self.sheets.shape, complex)
            sheet[there] = currents[part]
            result[part] = self.field(sheet)[there]
        return result

    def solve(self, hertz: float) -> Flow:
        """Find currents I and voltages V such that (R + jwL) I + jw M is the voltage between the
        two ends of every way, and everything that enters a cell leaves it. GMRES, from the solution
        of a simpler board on which every patch is coupled only to itself."""
        w = 2 * math.pi * hertz
        ohm, meets = self.ohm, self.meets
        m, n = meets.shape[1], meets.shape[0]
        simple = 1 / (ohm + 1j * w * (self.link_henry + 1.6 * self.own_henry))
        factors = splu(
            (meets @ sparse.diags(simple) @ meets.T).tocsc(),
            permc_spec="MMD_AT_PLUS_A",
            diag_pivot_thresh=0.0,
            options={"SymmetricMode": True},
        )

        def board(z):
            current = z[:m]
            volts = ohm * current - meets.T @ z[m:]
            if w:
                volts += 1j * w * self.induced(current)
            return np.r_[volts, meets @ current]

        def simpler(z):
            volts = factors.solve(z[m:] - meets @ (simple * z[:m]))
            return np.r_[simple * (z[:m] + meets.T @ volts), volts]

        wanted = np.r_[-1j * w * self.push, self.enters]
        rounds = 0

        def count(_):
            nonlocal rounds
            rounds += 1

        operator = LinearOperator((m + n, m + n), board, dtype=complex)
        guess = LinearOperator((m + n, m + n), simpler, dtype=complex)
        start = simpler(wanted) if self.last is None or not w else self.last
        found, _ = gmres(
            operator, wanted, x0=start, rtol=1e-6, restart=30, maxiter=12, M=guess,
            callback=count, callback_type="pr_norm",
        )  # fmt: skip
        self.last = found
        error = np.linalg.norm(board(found) - wanted) / np.linalg.norm(wanted)
        right, down = (np.zeros(self.sheets.shape, complex) for _ in range(2))
        right[self.to_right] = found[: self.split[0]]
        down[self.to_down] = found[self.split[0] : self.split[1]]
        return Flow(hertz, right, down, float(ohm @ np.abs(found[:m]) ** 2), rounds, error)


def share_near(right: np.ndarray, h: float, wire_at: float, section=SECTION) -> float:
    """How much of the return crosses within 2 mm of a wire that runs to the right at y `wire_at`.
    The mean over all cuts in the section, of what flows while the wire's current is at its peak."""
    through = right.real.sum(0) if right.ndim == 3 else right.real
    edge = np.arange(through.shape[0] + 1) * h
    inside = (
        np.clip(np.minimum(edge[1:], wire_at + NEAR) - np.maximum(edge[:-1], wire_at - NEAR), 0, h)
        / h
    )
    cuts = through[:, round(section[0] / h) - 1 : round(section[1] / h)]
    return float((inside @ cuts / cuts.sum(0)).mean())


# ------------------------------------------------------------------------------------------------
# Is it right? A plain sheet of copper under a straight wire has a formula.


def check(cell: float):
    """A wire of 100 mm, 0.2355 mm over a plain sheet of 15.2 um without an edge nearby.

    Along a very long wire the sheet's current J is easy to find one wave across at a time. For a
    wave number k: J(k) = -exp(-k d) / (1 - j k s), with s = 2 R / (w mu0) and R the resistance of a
    square of the sheet.
    """
    thick, d = LAYERS["In1_Cu"]
    y, left, right = BOARD[1] / 2, 10.0, 110.0
    ground = np.zeros((round(BOARD[1] * FINE), round(BOARD[0] * FINE)), bool)
    edge = round(FINE * cell)
    ground[edge:-edge, edge:-edge] = True
    a, b = join(ground, edge, COPPER * thick)
    sheets = Sheets(cell, [d], a[None], b[None])
    keep_largest(sheets)
    enters = spread(sheets, Shape([(right, y)], 1), 1) - spread(sheets, Shape([(left, y)], 1), 1)
    ground = Ground(sheets, [(left, y, right, y, "F_Cu", 0.12)], enters)
    print(f"A straight wire over a plain sheet, cells of {cell:g} mm")
    print("     kHz   within 2 mm   formula     mOhm for 20 mm   formula")
    for hertz in (20e3, 50e3, 100e3, 300e3, 1e6):
        flow = ground.solve(hertz)
        square = 1 / (COPPER * thick)
        s = 2 * square / (2 * math.pi * hertz * MU0) * 1e3  # mm
        near = share_near(flow.right, cell, y, (50, 70))
        k = np.linspace(0, 80, 400001)[1:]
        wave = np.exp(-k * d) / (1 + (k * s) ** 2)
        formula = 2 / math.pi * integrate.simpson(np.sin(k * NEAR) / k * wave, x=k)
        columns = slice(round(50 / cell) - 1, round(70 / cell) - 1)
        ohm = np.sum(np.abs(flow.right[0, :, columns]) ** 2) * square
        wave = np.exp(-2 * k * d) / (1 + (k * s) ** 2)
        should = 20 * square / math.pi * integrate.simpson(wave, x=k)
        print(
            f"{hertz / 1e3:8.0f} {near:11.1%} {formula:11.1%}",
            f"{ohm * 1e3:14.3f} {should * 1e3:11.3f}",
        )
        if abs(near - formula) > 0.02 or abs(ohm / should - 1) > 0.05:
            raise SystemExit("That is too far off.")


# ------------------------------------------------------------------------------------------------
# The board


def set_up(folder: Path, cell: float) -> tuple[Files, Ground]:
    files = Files(folder)
    sheets = cut_board(files, cell)
    enters = sum(spread(sheets, files.pad(name), 1 / len(ENTERS)) for name in ENTERS)
    enters -= sum(spread(sheets, files.pad(name), 1 / len(LEAVES)) for name in LEAVES)
    return files, Ground(sheets, files.wire(), enters)


def beside(files: Files) -> float:
    """y of the wire where we look."""
    return next(y0 for x0, y0, x1, y1, *_ in files.wire() if x0 < SECTION[0] and x1 > SECTION[1])


def numbers(folder: Path, cell: float):
    files, ground = set_up(folder, cell)
    wire = files.wire()
    long = defaultdict(float)
    for x0, y0, x1, y1, layer, _ in wire:
        long[layer] += math.dist((x0, y0), (x1, y1))
    print(
        f"The wire is {sum(long.values()):.0f} mm long:",
        dict((k, round(v)) for k, v in long.items()),
    )
    print(
        f"{ground.sheets.there.sum()} cells of {cell:g} mm,",
        f"{len(ground.sheets.links)} joints between layers",
    )
    print("     kHz   within 2 mm      mOhm   later / peak   layers 1, 2, 4   rounds, error")
    for hertz in (0, 1e3, 2.7e3, 10e3, 20e3, 100e3, 750e3, 4e6):
        flow = ground.solve(hertz)
        near = share_near(flow.right, cell, beside(files))
        columns = slice(round(SECTION[0] / cell) - 1, round(SECTION[1] / cell))
        cuts = flow.right[:, :, columns]
        layers = np.abs(cuts.real.sum((1, 2))) / cuts.shape[2]
        later = np.linalg.norm(cuts.sum(0).imag) / np.linalg.norm(cuts.sum(0).real)
        print(
            f"{hertz / 1e3:8.1f} {near:11.1%} {flow.ohm * 1e3:11.2f} {later:12.2f}      ",
            *(f"{share:.2f}" for share in layers),
            f"{flow.rounds:9d} {flow.error:8.0e}",
            flush=True,
        )


# ------------------------------------------------------------------------------------------------
# 5. What the page draws

COARSE = 0.5  # mm, the page's cells: all layers added up, and every one passes on what it gets
UNIT = 5e-4  # A, the smallest current in the file, for 1 A in the wire
DRAWN = 3  # A: with 1 A the board would look dark


def coarser(flow: Flow, times: int) -> tuple[np.ndarray, np.ndarray]:
    """The current through the right and the lower face of each of the page's cells, in units.
    The page wants an empty cell all round."""
    layers, rows, columns = flow.right.shape
    right = (
        flow.right.real.sum(0).reshape(rows // times, times, columns).sum(1)[:, times - 1 :: times]
    )
    down = flow.down.real.sum(0).reshape(rows, columns // times, times).sum(2)[times - 1 :: times]
    return np.pad(right, 1) / UNIT, np.pad(down, 1) / UNIT


def whole(right: np.ndarray, down: np.ndarray) -> tuple[np.ndarray, np.ndarray]:
    """Whole numbers for a flow, such that in every cell what flows in still flows out exactly.

    Returns the current through each right face, and what enters each cell. The two give the rest.
    """
    rows, columns = right.shape
    before = np.pad(right, ((0, 0), (1, 0)))[:, :-1], np.pad(down, ((1, 0), (0, 0)))[:-1]
    entering = right + down - before[0] - before[1]
    enters = np.diff(np.round(np.cumsum(entering)), prepend=0).reshape(rows, columns)
    # The rounding is a tiny current of its own. Let it flow through the same copper.
    cell = np.arange(rows * columns).reshape(rows, columns)
    start = np.r_[cell[right != 0], cell[down != 0]]
    end = np.r_[cell[right != 0] + 1, cell[down != 0] + columns]
    faces = np.arange(len(start))
    ones = np.ones(len(start))
    meets = sparse.coo_matrix(
        (np.r_[ones, -ones], (np.r_[start, end], np.r_[faces, faces])), (rows * columns, len(start))
    ).tocsr()
    used = np.unique(np.r_[start, end])
    _, piece = sparse.csgraph.connected_components(meets @ meets.T, directed=False)
    if len(set(piece[used])) != 1:
        raise SystemExit("The ground falls apart in the page's cells.")
    meets = meets[used[1:]]
    volts = splu((meets @ meets.T).tocsc()).solve((enters - entering).ravel()[used[1:]])
    small = meets.T @ volts
    right, down = right.copy(), down.copy()
    right[right != 0] += small[: np.count_nonzero(right)]
    down[down != 0] += small[-np.count_nonzero(down) :]
    # Round what passes above a point, not each face: then the rounding never adds up.
    rounded = np.diff(np.floor(np.cumsum(right, 0) + 0.5137), axis=0, prepend=0)
    back = np.cumsum(enters - rounded + np.pad(rounded, ((0, 0), (1, 0)))[:, :-1], 0)
    if np.any(rounded[right == 0]) or np.any(back[down == 0]) or np.abs(back - down).max() > 1.6:
        raise SystemExit("Current leaves the copper.")
    return rounded.astype(int), enters.astype(int)


def stored(values: np.ndarray) -> bytes:
    """Low bytes, then high bytes, with the sign in the lowest bit: small numbers pack best."""
    values = np.where(values >= 0, 2 * values, -2 * values - 1).astype("<u2").ravel()
    return (values & 255).astype("u1").tobytes() + (values >> 8).astype("u1").tobytes()


def guessed(right: np.ndarray) -> np.ndarray:
    """How far each number is from the mean of its left and its upper neighbour."""
    left = np.pad(right, ((0, 0), (1, 0)))[:, :-1]
    above = np.pad(right, ((1, 0), (0, 0)))[:-1]
    return right - np.trunc((left + above) / 2).astype(int)


def plainer(points: list, off: float) -> list:
    """Without the points that lie within `off` mm of the line between their neighbours."""
    if len(points) < 4:
        return points
    keep = {0, len(points) // 2, len(points) - 1}
    todo = [(0, len(points) // 2), (len(points) // 2, len(points) - 1)]
    places = np.array(points)
    while todo:
        a, b = todo.pop()
        if b - a < 2:
            continue
        line = places[b] - places[a]
        beyond = places[a + 1 : b] - places[a]
        along = np.clip(beyond @ line / max(line @ line, 1e-18), 0, 1)
        distance = np.hypot(*(beyond - along[:, None] * line).T)
        if distance.max() > off:
            middle = a + 1 + int(distance.argmax())
            keep.add(middle)
            todo += [(a, middle), (middle, b)]
    return [points[i] for i in sorted(keep)]


def paths(shapes: list[Shape]) -> list:
    """A drawing in 1/100 mm, as SVG paths: one that is filled, and strokes by their width."""

    def trail(points, closed):
        places = [(round(x * 100), round(y * 100)) for x, y in points]
        steps = [(c - a, d - b) for (a, b), (c, d) in zip(places, places[1:]) if (a, b) != (c, d)]
        text = f"M{places[0][0]} {places[0][1]}"
        if steps:
            text += "l" + " ".join(f"{x} {y}" for x, y in steps).replace(" -", "-")
        return text + "z" * closed

    def turned(points):  # all the same way round, so that overlapping areas join
        around = sum(
            a * d - c * b for (a, b), (c, d) in zip(points, points[1:] + points[:1], strict=True)
        )
        return plainer(points if around > 0 else points[::-1], 0.012)

    fill, strokes = "", defaultdict(str)
    for shape in shapes:
        width = round(100 * shape.width)
        if shape.area:
            outline = trail(turned(shape.points), True)
            fill += outline
            if width:
                strokes[width] += outline
        elif len(set(shape.points)) == 1:
            (x, y), r = shape.points[0], width // 2
            fill += f"M{round(x * 100) - r} {round(y * 100)}"
            fill += "".join(f"a{r} {r} 0 1 1 {d} 0" for d in (2 * r, -2 * r)) + "z"
        else:
            strokes[width] += trail(shape.points, False)
    return [[0, fill], *([width, d] for width, d in sorted(strokes.items()))]


def pack(folder: Path, out: Path, cell: float):
    files, ground = set_up(folder, cell)
    steps = frequencies()
    near, ohm, fields = [], [], []
    for k, hertz in enumerate(steps):
        flow = ground.solve(hertz)
        near.append(round(share_near(flow.right, cell, beside(files)), 4))
        ohm.append(float(f"{flow.ohm:.4g}"))
        if k % STORED == 0:
            fields.append(whole(*coarser(flow, round(COARSE / cell))))
        print(f"{hertz / 1e3:8.1f} kHz {near[-1]:7.1%} {ohm[-1] * 1e3:8.2f} mOhm", flush=True)
    write(files, {"hertz": steps, "near": near, "ohm": ohm}, fields, out)


def write(files: Files, listed: dict, fields: list, out: Path):
    top = files.copper["F_Cu"]
    wire = files.wire()
    edge = Shape([(0, 0), (BOARD[0], 0), BOARD, (0, BOARD[1])], 0, True)
    drawn = [Shape([piece[:2], piece[2:4]], 0.6) for piece in wire]  # wider than it is, to be seen
    drawn += [files.pad(name) for name in (FROM, TO)]
    ones = [DRAWN] * len(fields)
    route = [wire[0][:2], *(piece[2:4] for piece in wire)]
    rows, columns = fields[0][0].shape
    head = {
        "size": BOARD,
        "most": [1] * len(fields),
        "blend": True,  # the settings are blends: their shares add up to one
        "art": {
            "outline": paths([edge]),
            "supply": paths(drawn),
            "back": paths([s for s in top if s.net == "GND"]),
            "other": paths([s for s in top if s.net not in ("GND", WIRE)]),
            "under": [],
            "underOther": [],
            "pads": paths([s for s in top if s.pad]),
            "holes": paths([Shape([(x, y)], d) for x, y, d in files.holes]),
            "print": paths(read_gerber(files.folder / "Gander-F_Silkscreen.gbr")),
            "hatch": [],
            "deep": paths([edge]),  # layer 2 is ground nearly everywhere: green may shine all over
        },
        "ways": [
            {
                "amps": ones,
                "back": False,
                "spread": 0.2,
                "soak": 0.3,
                "light": 0.6,
                "open": 0,
                "route": [round(float(value), 2) for point in route for value in point],
            }
        ],
        "labels": [],
        "grids": [
            {
                "back": True,
                "x": -COARSE,
                "y": -COARSE,
                "h": COARSE,
                "nx": columns,
                "ny": rows,
                "layers": 1,
                "unit": UNIT,
                "faint": 2,  # less than two units through a cell may be only rounding
                "onward": True,  # each field is stored as what changed since the one before
                "per": (np.eye(len(fields), dtype=int) * DRAWN).tolist(),
            }
        ],
    }
    text = json.dumps(head, separators=(",", ":")).encode()
    text += b" " * (-len(text) % 4)
    planes, before = b"", (0, 0)
    for right, enters in fields:
        planes += stored(guessed(right - before[0])) + stored(enters - before[1])
        before = right, enters
    out.mkdir(parents=True, exist_ok=True)
    data = gzip.compress(struct.pack("<I", len(text)) + text + planes, 9, mtime=0)
    (out / "flow.bin").write_bytes(data)
    lines = ",\n".join(f'  "{name}": {json.dumps(values)}' for name, values in listed.items())
    (out / "gander.json").write_text(f'{{\n  "stored": {STORED},\n{lines}\n}}\n')
    print(f"flow.bin: {len(data)} bytes, of them {len(gzip.compress(text, 9))} for the drawing")


def main():
    parser = argparse.ArgumentParser(
        description="How a current finds its way back through the ground."
    )
    parser.add_argument("what", choices=("check", "numbers", "pack"))
    parser.add_argument("gerbers", type=Path, nargs="?")
    parser.add_argument("out", type=Path, nargs="?")
    parser.add_argument("--cell", type=float, default=0.25, help="0.5, 0.25 or 0.166667 mm")
    given = parser.parse_args()
    cell = 1 / round(1 / given.cell)
    if given.what == "check":
        check(cell)
    elif given.gerbers and given.what == "numbers":
        numbers(given.gerbers, cell)
    elif given.gerbers and given.out:
        pack(given.gerbers, given.out, cell)
    else:
        parser.error("say where the Gerber files are, and for pack where to write")


if __name__ == "__main__":
    main()
