"""Does the case fit, hold and click? Run by `python case.py board.step`. Every line that says ok was worked out from the solids."""

import heapq
import itertools
import math
import os
import subprocess
import sys
from collections import deque

import cadquery as cq
import manifold3d as m3
import numpy as np
from scipy.optimize import minimize

import case as c
import geometry as g

E, MU = 2000.0, 0.3  # MPa, PETG as printed, along the layers; friction of PETG on PETG
failed = []


def say(ok, text):
    print(("ok    " if ok else "FAIL  ") + text, flush=True)
    if not ok:
        failed.append(text)


def solid(part, tol=0.02, hull=False):
    """A cadquery part as a closed triangle solid. With hull, a part that doesn't close is replaced by its convex hull, which is larger."""
    v, t = (part.val() if hasattr(part, "val") else part).tessellate(tol, 0.15)
    v, t = np.array([p.toTuple() for p in v]), np.array(t)
    key, back = np.unique(np.round(v, 4), axis=0, return_inverse=True)  # corners that coincide become one
    t = back.reshape(-1)[t]
    t = t[(t[:, 0] != t[:, 1]) & (t[:, 1] != t[:, 2]) & (t[:, 2] != t[:, 0])]
    try:
        return m3.Manifold(m3.Mesh(key.astype(np.float32), t.astype(np.uint32)))
    except m3.ManifoldError:
        if not hull:
            raise
        return m3.Manifold.hull_points(key)


def common(a, b):
    return (a ^ b).volume()


def both(ms):
    return m3.Manifold.batch_boolean(list(ms), m3.OpType.Add)


# ---------------------------------------------------------------- how the snap arms of the base go on and come off


def snap(body):
    root_to_hook = c.ARM_L
    stiff = E * (c.ARM_TOP - c.FLOOR) * c.ARM_T**3 / (4 * root_to_hook**3)
    say(c.ARM_L / c.ARM_T >= 5, f"snap arms: {c.ARM_L:.0f} mm long, {c.ARM_T} mm thick, {c.ARM_L / c.ARM_T:.1f} times as long as thick, root rounded with 0.8 mm; they bend in the plane of the layers")
    solid_, slit, hook = c.arm(c.HOOK_A[0])
    r = c.ARM_R - c.ARM_T / 2
    a_root = math.radians(c.HOOK_A[0] + math.degrees(c.ARM_L / r))
    piece = solid(solid_.cut(slit).union(hook)).refine_to_length(1.0)

    def bent(d):
        def f(p):
            x, y, z = p[:, 0], p[:, 1], p[:, 2]
            s = np.clip((a_root - np.arctan2(x, y)) * r, 0, None)  # along the arm, from its root
            u, rr = d * (3 * s**2 * c.ARM_L - np.minimum(s, c.ARM_L) ** 3 - 3 * c.ARM_L**2 * np.clip(s - c.ARM_L, 0, None) * 0) / (2 * c.ARM_L**3), np.hypot(x, y)
            over = s > c.ARM_L  # behind the hook's middle the arm stays straight
            u = np.where(over, d * (1 + 1.5 * (s - c.ARM_L) / c.ARM_L), u)
            return np.stack([x * (1 - u / rr), y * (1 - u / rr), z], 1)

        return piece.warp_batch(f)

    shapes = [(d, bent(d)) for d in np.arange(0, 1.61, 0.05)]
    a = math.radians(c.HOOK_A[0])
    skirt = body ^ m3.Manifold.cube((40, 40, 14), False).translate((0, 0, 0))
    # fat prints use up the play, so an arm is never bent by more than when its own face touches the skirt
    for name, shift in (("as drawn", 0.0), ("worst: pushed towards the hook until skirt and wall touch", c.PLAY - 0.01)):
        need = []
        for dz in np.arange(-8, 0.01, 0.2):
            for d, q in shapes:
                if common(q.translate((shift * math.sin(a), shift * math.cos(a), dz)), skirt) < 0.004:
                    need.append(d)
                    break
            else:
                need.append(9.0)
        most = max(need)
        strain = 100 * 1.5 * c.ARM_T * most / c.ARM_L**2
        push = 4 * stiff * most * math.tan(math.radians(c.LEAD) + math.atan(MU))
        hold = 4 * stiff * most * math.tan(math.radians(c.HOLD) + math.atan(MU))
        say(most < 1.45 and strain < 1.5, f"base on, {name}: the arms give way by {most:.2f} mm, strain {strain:.2f} % (1.5 % allowed); all four together {push:.0f} N to push on, {hold:.0f} N to pull off")
        say(need[-1] <= 0.05, f"   closed: the arms are relaxed (bent by {need[-1]:.2f} mm)")
        side = hold / 4 * sum(c.at(c.ARM_R, k)[1] + c.RO for k in c.HOOK_A) / (2 * c.RO)  # tipping over the front edge
        say(side >= 5, f"   somebody lifts the light by its upper half beside the USB socket: it holds up to {side:.0f} N")
    left = c.ARM_R + c.HOOK - c.SK0
    say(left - c.PLAY >= 0.5, f"hooks reach {left:.2f} mm under their bars, {left - c.PLAY:.2f} mm when the base is pushed away as far as it goes")
    weight = 0.05  # 33 g of plastic, the board, screws and feet
    print(f"      for comparison: the whole light weighs about {1000 * weight:.0f} g, {weight * 9.8:.1f} N")


# ---------------------------------------------------------------- the lid: rest, press, way out

UP, K_BIAS, K_BEAM = 50.0, None, None


def lid_springs():
    a = math.radians(c.SPRING_A)
    L = (c.LID_TOP - c.PLATE - c.ZT) / math.cos(a)
    inertia = c.SPRING_W * c.SPRING_T**3 / 12
    k = 3 * E * inertia / (L**3 * math.sin(a) ** 2)
    return k, 100 * 1.5 * c.SPRING_T / (math.sin(a) * L**2)  # N/mm each; % strain for each millimetre


def press(where, force, click, k_beam, k_bias, of=1.5):
    """Where the rigid lid comes to rest under a force: height and two tilts. Contacts push, they never pull."""
    ring = [((c.RIM - 0.4) * math.sin(a), (c.RIM - 0.4) * math.cos(a)) for a in np.linspace(0, 2 * math.pi, 36, False)]
    x0, t, y0, y1 = c.WALL
    walls = [(s * (x0 + 0.8 + (y1 - y) * c.WALL_SLANT), y) for s in (-1, 1) for y in (y0, 6.0, 11.0, y1 - 0.3)]
    stop = [(c.STOP[0] + d, c.STOP[1]) for d in (-c.STOP_X / 2, c.STOP_X / 2)]
    hard = 400.0

    def parts(q):
        z = lambda p: q[0] + q[1] * p[0] + q[2] * p[1]  # noqa: E731  height of a point of the lid above its place of rest
        top = sum(max(0, z(p)) ** 2 for p in ring) * hard / 2
        feet = sum(max(0, -z(p) - c.GAP_FRONT) ** 2 for p in c.FRONT) * hard / 2
        hit = sum(max(0, -z(p) - c.GAP_STOP) ** 2 for p in stop) * hard / 2 + sum(max(0, -z(p) - c.GAP_WALL) ** 2 for p in walls) * hard / 2
        bias = sum(max(0, c.PRELOAD - z(p)) ** 2 for p in c.SPRINGS) * k_bias / 2
        give = max(0, -z(g.BUTTON) - click)
        return top + feet + hit + bias + k_beam * give**2 / 2 + force * z(where), z, give

    best = min((minimize(lambda q: parts(q)[0], q0, method="Nelder-Mead", options={"xatol": 1e-5, "fatol": 1e-7, "maxiter": 2500}) for q0 in ((-0.1, 0, 0), (-0.5, 0, -0.02))), key=lambda r: r.fun)
    _, z, give = parts(best.x)
    return best.x, k_beam * give, max(-z(p) for p in stop)


def outline_way_out():
    """Can the lid's disc leave through the hole, tilted? A thin disc that passes a hole edge on is cut by the plane of the hole
    in a chord; all its chords must pass, one after the other, in any direction it may turn to on the way."""
    n = 720
    psi, s = np.linspace(0, 2 * math.pi, n, False), np.linspace(-c.RIM, c.RIM, 393)
    t = np.linspace(-c.RIM, c.RIM, 1571)
    free = np.zeros((n, len(s)), bool)
    for i, p in enumerate(psi):
        u, v = np.array([math.cos(p), math.sin(p)]), np.array([-math.sin(p), math.cos(p)])
        P = s[:, None, None] * v + t[None, :, None] * u
        inside = np.hypot(P[..., 0], P[..., 1]) <= c.RIM
        for x, y in g.HOLES:
            inside &= (np.hypot(P[..., 0] - x, P[..., 1] - y) > c.NOTCH) | (np.hypot(P[..., 0], P[..., 1]) < c.HOLE)
        any_ = inside.any(1)
        length = np.where(any_, t[inside.shape[1] - 1 - inside[:, ::-1].argmax(1)] - t[inside.argmax(1)], 0)
        free[i] = length <= 2 * c.HOLE
    seen, todo = np.zeros_like(free), deque((i, 0) for i in range(n) if free[i, 0])
    while todo:
        i, j = todo.popleft()
        if seen[i, j]:
            continue
        seen[i, j] = True
        for a, b in ((i + 1, j), (i - 1, j), (i, j + 1), (i, j - 1)):
            if 0 <= b < len(s) and free[a % n, b] and not seen[a % n, b]:
                todo.append((a % n, b))
    return not seen[:, -1].any(), s[seen.any(0)].max()


def search_way_out(body):
    """The same with the solids: from its place of rest the lid tries to rise, shift, turn and tilt in small steps, without the board."""
    lid = solid(c.make_lid(springs=False), 0.05) ^ m3.Manifold.cylinder(2.2, 25, 25, 90).translate((0, 0, c.LID_TOP - 2.0))
    rim = body ^ (m3.Manifold.cylinder(12, 24, 24, 90) - m3.Manifold.cylinder(12, 17, 17, 90)).translate((0, 0, 14.2))
    free, seen, todo, top = {}, set(), [(0, (0, 0, 0, 0, 0))], 0.0  # the highest place first
    step = (0.25, 0.2, 0.2, 3.0, 3.0)

    def fits(q):
        if q not in free:
            z, x, y, a, b = (k * s for k, s in zip(q, step))
            free[q] = common(lid.translate((0, 0, -23)).rotate((a, b, 0)).translate((x, y, z + 23 - 0.02)), rim) < 0.02
        return free[q]

    while todo and top < 2.5:  # by then it is on its way out
        q = heapq.heappop(todo)[1]
        if q in seen or not fits(q):
            continue
        seen.add(q)
        top = max(top, q[0] * step[0])
        for i, d in itertools.product(range(5), (-1, 1)):
            n = tuple(v + (d if i == k else 0) for k, v in enumerate(q))
            if -4 <= n[0] <= 12 and max(map(abs, n[1:3])) <= 6 and max(map(abs, n[3:])) <= 8 and n not in seen:
                heapq.heappush(todo, (-n[0], n))
    return len(free), len(seen), top


# ---------------------------------------------------------------- light, lettering, mark


def leaks(things, pieces):
    """Straight lines from every light into all directions: do any get out of the case past the light ring? A point that no wall hides is a leak."""
    bulbs = []
    for x, y, _ in map(g.led, range(g.N_LED)):
        boxes = [b for b in (p.bounding_box() for p in pieces) if b[2] > c.ZT - 0.1 and math.hypot((b[0] + b[3]) / 2 - x, (b[1] + b[4]) / 2 - y) < 0.3 and b[3] - b[0] > 1.8]
        bulbs += [(x, y, max(b[5] for b in boxes) + 0.02)] if boxes else []
    say(len(bulbs) == g.N_LED, f"{len(bulbs)} lights found in the board's file")
    wall = both(things)
    spin, out, back, sides = math.pi * (3 - math.sqrt(5)), 0, 0, ((0, 0), (0.8, 0), (-0.8, 0), (0, 0.8), (0, -0.8))  # the middle of a light and its four edges
    for name, n, low, high in (("in all directions", 2500, -1, 1), ("close to the board, where the gaps are", 4000, -0.25, 0.05)):
        out = back = 0
        for (x, y, z), (dx, dy), i in itertools.product(bulbs, sides, range(n)):
            h = low + (high - low) * (i + 0.5) / n
            r = math.sqrt(1 - h * h)
            d = np.array((r * math.cos(i * spin), r * math.sin(i * spin), h)) * 100
            o = np.array((x + dx, y + dy, z))
            if not wall.ray_cast(o, o + d):
                out += 1
                back += d[1] > 0
        many = n * len(sides) * len(bulbs)
        say(out <= many * 2e-5, f"light: of {many} straight lines from the lights {name}, {out} leave the case without meeting the light ring or a wall" + (f", {back} of them at the back" if out else ""))


def narrow(cut, wide):
    """Places of an outline that are narrower than `wide`, leaving out the tips of sharp corners. Returns their number."""
    rest = cut - cut.offset(-wide / 2, m3.JoinType.Round, 2, 64).offset(wide / 2 + 0.01, m3.JoinType.Round, 2, 64)
    return sum(q.area() > 0.1 for q in rest.decompose())


def lettering(body, base):
    face = body.slice(c.TOP - c.DEEP / 2)
    words = m3.CrossSection.circle(24.95, 360) - m3.CrossSection.circle(19.3, 360)
    grooves = words - face
    say(len(grooves.decompose()) >= 21 and narrow(grooves, 0.5) == 0, f"scale: {len(grooves.decompose())} marks, figures and letters, no groove narrower than 0.5 mm")
    say(narrow(face, 0.4) == 0, "scale: no wall between the grooves, or from a groove to an edge, is thinner than 0.4 mm, one line of the nozzle")

    x, y = c.MARK
    spot = m3.CrossSection.square((11, 11), True).translate((x, y))
    sunk = (spot - base.slice(c.FLOOR + c.MARK_DEEP / 2)).simplify(0.001)
    say(abs(sunk.area() - 70.24) < 0.5, f"mark: sunk over {sunk.area():.1f} mm2, as its drawing says (70.2)")
    b = sunk.bounds()
    say(abs(b[2] - b[0] - 10) < 0.05 and abs(b[3] - b[1] - 10) < 0.05, f"mark: {b[2] - b[0]:.1f} x {b[3] - b[1]:.1f} mm")
    zs = np.arange(c.FLOOR + 0.01, 4.9, 0.05)
    shut = [z for z in zs if (spot - base.slice(float(z))).area() < 0.001]
    left = 4.9 - min(shut) if shut else 0
    say(left >= 1.2, f"mark: {left:.1f} mm of floor is left above it (1.2 mm at least)")
    others = (m3.CrossSection.circle(33.0, 180) - spot) - base.slice(c.FLOOR + 0.1)  # the other openings and grooves of the underside
    near = m3.Manifold.extrude(sunk, 1).min_gap(m3.Manifold.extrude(others, 1), 20)
    say(near >= 1.2, f"mark: {near:.1f} mm to the nearest other edge in the underside")
    feet = min(math.hypot(max(abs(u - x) - 5, 0), max(abs(v - y) - 5, 0)) for u, v in c.PADS) - c.PAD_R - 0.8
    say(feet >= 0.5, f"mark: no support stands on the thin floor above it; the nearest is {feet:.1f} mm away")


def plug_leans(clear):
    """A stiff cable pulls the plug to one side. How far can the plug lean in its socket before it touches the case?"""
    plug = m3.Manifold.cube((12.35, 20, 6.5), True).translate((0, 10 + 32 - 27.8, 0))
    found = {}
    for name, axis in (("sideways", 2), ("up or down", 0)):
        for k in np.arange(0, 20, 0.5):
            turn = [0, 0, 0]
            turn[axis] = k
            if any(common(plug.rotate([q * t for t in turn]).translate((0, 27.8, 10.77)), clear) > 0.01 for q in (-1, 1)):
                break
            found[name] = k
    say(found["sideways"] >= 5 and found["up or down"] >= 3, f"a stiff cable: the largest plug can lean {found['sideways']:.1f} degrees sideways and {found['up or down']:.1f} degrees up or down before it touches the case")


# ---------------------------------------------------------------- everything


# what is wrong, and a few words of the check that has to notice it
FAULTS = {
    "board 1 mm too far to the right": "body and board overlap",
    "rim of the lid 1.3 mm too small": "the lid rises",
    "mark deeper than the floor": "of floor is left above it",
    "no curtain above the USB socket": "straight lines from the lights",
    "figures too close together": "is thinner than 0.4 mm",
}


def plant(name):
    kinds = list(FAULTS)
    if name == kinds[1]:
        c.RIM -= 1.3
    elif name == kinds[2]:
        c.MARK_DEEP = 2.1
    elif name == kinds[3]:
        c.SHADE = (30.2, 31.1, 0.5)
    elif name == kinds[4]:
        c.STEP = 2.15
    return 1.0 if name == kinds[0] else 0.0


def faults(board_file):
    """Every wrong case goes through the same checks. Each has to fail, and at the check that is there for it."""
    runs = {n: subprocess.Popen([sys.executable, os.path.join(c.HERE, "case.py"), board_file, "--fault", n], stdout=subprocess.PIPE, text=True) for n in FAULTS}
    missed = 0
    print("\n-- planted faults: does the program notice? --")
    for n, r in runs.items():
        lines = [k[6:].strip() for k in r.communicate()[0].splitlines() if k.startswith("FAIL")]
        hit = [k for k in lines if FAULTS[n] in k]
        missed += not (hit and r.returncode == 1)
        print(f"{'caught' if hit and r.returncode == 1 else 'MISSED'}  {n}: " + (hit[0] if hit else f"{len(lines)} other checks failed"), flush=True)
    return 1 if missed else 0


def main(board_file, fault=None):
    shift = plant(fault) if fault else 0.0
    parts = {"base": c.make_base(), "body": c.make_body(ribs=False), "light ring": c.make_ring(ribs=False), "lid": c.make_lid(preload=0)}
    full = {**c.parts()}
    for n, p in full.items():
        m = solid(p)
        v = p.val()
        good = v.isValid() and len(p.solids().vals()) == 1 and m.status() == m3.Error.NoError and abs(m.volume() - v.Volume()) < 0.01 * v.Volume()
        say(good and len(m.decompose()) == 1, f"{n}: one valid, watertight solid, {v.Volume() / 1000:.1f} cm3, about {v.Volume() * 1.27e-3:.0f} g of PETG")
    S = {n: solid(p) for n, p in parts.items()}
    board_cq = cq.Workplane(obj=cq.Compound.makeCompound(cq.importers.importStep(board_file).solids().vals()))
    board_cq = board_cq.translate(c.board_at(board_cq.val())).translate((shift, 0, 0))
    pieces = [solid(s, 0.03, True) for s in board_cq.solids().vals()]
    board = both(pieces)
    whole = sum(s.Volume() for s in board_cq.solids().vals())
    say(board.volume() > 0.97 * whole, f"board: {len(pieces)} solids read, {board.volume() / 1000:.2f} cm3")
    bare = max(pieces, key=lambda p: p.volume()).bounding_box()  # a board that lies somewhere else would collide with nothing
    want = (-g.R_BOARD, g.ANT_LINE, c.ZB, g.R_BOARD, g.R_BOARD)
    say(max(abs(a - b) for a, b in zip(bare, want)) < 0.02, f"board: lies in the case, {bare[3] - bare[0]:.1f} x {bare[4] - bare[1]:.1f} mm, as geometry.py says")
    drill = both(m3.Manifold.cylinder(10, 1.0, 1.0, 40).translate((x + shift, y, c.ZB - 5)) for x, y in g.HOLES)
    say(common(drill, board) < 0.05, "board: its four screw holes are where the posts are")
    screws = both(m3.Manifold.cylinder(1.55, 1.9, 1.9, 40).translate((x, y, c.ZB - 1.55)) + m3.Manifold.cylinder(c.SCREW, 0.85, 0.85, 40).translate((x, y, c.ZB)) for x, y in g.HOLES)
    feet = both(m3.Manifold.cylinder(c.FEET, 5, 5, 60).translate((*c.at(26.2, a), c.FLOOR - c.FEET)) for a in (0, 90, 180, 270))
    everything = {**S, "board": board, "screws": screws, "feet": feet}
    print("\n-- put together --")
    for (a, A), (b, B) in itertools.combinations(everything.items(), 2):
        v = common(A, B)
        if v > 0.01:
            say(False, f"{a} and {b} overlap by {v:.2f} mm3")
    say(True, "all pairs of parts compared: nothing shares space with anything else" if not failed else "all pairs of parts compared")
    for a, b, want in (("lid", "body", 0.05), ("light ring", "body", 0.05), ("light ring", "board", 0.15), ("base", "body", 0.0)):
        gap = S[a].min_gap(everything[b], 3)
        say(gap >= want, f"smallest distance {a} to {b}: {gap:.2f} mm")
    parts_below = both(p for p in pieces if p.bounding_box()[2] < c.ZB - 0.1 and p.volume() < 3000)
    supports = both(m3.Manifold.cylinder(c.ZB - c.PAD_AIR - 4.9, c.PAD_R, c.PAD_R, 40).translate((x, y, 4.9)) for x, y in c.PADS)
    hung = S["base"] - both(m3.Manifold.cylinder(20, c.PAD_R + 0.05, c.PAD_R + 0.05, 40).translate((x, y, 5.8)) for x, y in c.PADS)
    gap = supports.min_gap(both([parts_below, screws]), 3)
    say(gap >= 0.4, f"smallest distance from a support in the base to a part under the board, or a screw: {gap:.2f} mm")
    gap = hung.min_gap(board, 3)
    say(gap >= 0.3, f"smallest distance from the rest of the base to the board and its parts: {gap:.2f} mm")
    antenna = both(p for p in pieces if p.bounding_box()[1] < -30)
    gap = antenna.min_gap(both([S["body"], S["base"]]), 3)
    say(gap >= 0.4, f"the antenna has {gap:.2f} mm to the nearest wall")
    for t in (1.44, 1.60, 1.76):  # the board hangs from the posts, so only its underside moves
        low = board.translate((0, 0, c.ZT - c.ZB - t))
        sinks = lambda what: next((d for d in np.arange(0, 1.5, 0.01) if common(low.translate((0, 0, -d)), what) > 0.002), 1.5)  # noqa: B023, E731
        air, collar = sinks(supports), sinks(hung)
        say(common(low, S["base"]) < 0.01 and collar - air >= 0.15, f"board {t:.2f} mm thick: {c.SCREW - t:.2f} mm of thread in the posts; pressed down, it rests on the supports after {air:.2f} mm; the collar would reach the sensor after {collar:.2f} mm")

    print("\n-- way in, in steps of 0.25 mm --")
    order = [("lid", ["body"]), ("light ring", ["body", "lid"]), ("board", ["body", "light ring", "lid"])]
    for n, there in order:
        others, worst = both(everything[k] for k in there), 0
        for dz in np.arange(-16, 0.01, 0.25):
            worst = max(worst, common(everything[n].translate((0, 0, dz)), others))
        say(worst < 0.01, f"{n} goes in straight from below, past {' and '.join(there)}: touches nothing")
    room, plate, wrong = S["body"], S["lid"].trim_by_plane((0, 0, 1), c.LID_TOP - c.PLATE - c.RIM_DEEP), []
    for a in range(10, 360, 5):  # the lid turned the wrong way: does it slip past the posts if somebody pushes it sideways?
        q = plate.rotate((0, 0, a)).translate((0, 0, -5.0))
        if min(common(q.translate((*c.at(r, b), 0)), room) for r, n in ((0, 1), (0.25, 8), (0.5, 12)) for b in np.arange(n) * 360 / n) < 0.01:
            wrong.append(a)
    say(not wrong, "the lid goes in one way round only: turned by 10 to 355 degrees, and pushed 0.5 mm to any side, it stops at the posts" if not wrong else f"the lid also goes in turned by {wrong} degrees")
    driver = both(m3.Manifold.cylinder(30, 2.2, 2.2, 40).translate((x, y, c.ZB - 31.6)) for x, y in g.HOLES)
    say(common(driver, both([board, S["body"], S["light ring"], S["lid"]])) < 0.01, "a screwdriver 4.4 mm wide reaches the four screws from below")
    stiff, inside, worst, hit = solid(c.make_base(arms=False)), both([S["body"], S["light ring"], S["lid"], board, screws]), 0, 0
    for dz in np.arange(-16, 0.01, 0.25):
        worst = max(worst, common(stiff.translate((0, 0, dz)), inside))
        for a in range(0, 360, 45):  # shifted as far as the skirt lets it, and turned as far as the key lets it
            x, y = c.at(c.PLAY, a)
            hit = max(hit, common(S["base"].rotate((0, 0, 0.45 * (-1 if a % 90 else 1))).translate((x, y, dz)), board))
    say(worst < 0.01, "the base goes on straight from below: only the hooks touch")
    say(hit < 0.01, "shifted and turned as far as skirt and key let it, the base never touches the sensor or anything else on the board")
    first = c.SEAM - c.SKZ, 11.2 - min(s.BoundingBox().zmin for s in board_cq.solids().vals() if abs(s.Center().x) < 1 and abs(s.Center().y) < 1)
    say(first[0] > first[1] + 2, f"the skirt guides the base over the last {first[0]:.1f} mm, the key over {c.SEAM - 0.6 - c.SKZ:.1f} mm; the collar meets the sensor only {first[1]:.1f} mm before the end")
    plug = m3.Manifold.cube((12.35, 20, 6.5), True).translate((0, 42, 10.77))
    clear = both([S["base"], S["body"]])
    ways = ((-0.9, 0), (0.9, 0), (0, -0.4), (0, 0.4), (-0.6, -0.3), (0.6, -0.3), (-0.6, 0.3), (0.6, 0.3))
    say(all(common(plug.translate((x, -y, z)), clear) < 0.01 for x, z in ways for y in np.arange(0, 0.51, 0.1)), "the largest USB-C plug (12.35 x 6.5 mm) goes in with 0.9 mm to spare at its sides, 0.4 mm above and below")
    plug_leans(clear)
    gap = min(math.radians(c.SLOT[0]) * c.RO - c.USB_W / 2 - 0.6, 99)
    say(gap >= 2.0, f"between the slot for the coin and the opening for the plug {gap:.1f} mm of wall are left")

    print("\n-- light, lettering, mark --")
    leaks([S["body"], S["base"], S["light ring"], S["lid"], board], pieces)
    lettering(S["body"], S["base"])
    print("\n-- base: snaps --")
    snap(S["body"])
    ring_up = min(common(S["light ring"].translate((*c.at(r, a), 0.6)), S["body"]) for r in (0, 0.25) for a in range(0, 360, 30))
    say(ring_up > 0.5, "light ring: can't leave upwards, whichever way it is pushed")

    print("\n-- lid --")
    ring = m3.CrossSection.circle(c.HOLE + 0.3, 360) - m3.CrossSection.circle(c.LID - 0.3, 360)
    hole = ring - both([S["body"], S["lid"]]).project()
    say(hole.area() < 0.05, "looking straight down into the gap round the lid, you see the lid's rim everywhere: no way down for dust or light" if hole.area() < 0.05 else f"the gap round the lid is open down to the board over {hole.area():.1f} mm2")
    shut, reach = outline_way_out()
    say(shut, f"no way out for the lid's disc through the hole on edge: at most {reach + c.RIM:.1f} of its {2 * c.RIM:.1f} mm get through")
    tried, reached, top = search_way_out(S["body"])
    say(top < 1.0, f"search with the solids, board taken out: {tried} positions tried, {reached} within reach, the lid rises {top:.2f} mm at most")
    k_bias, per_mm = lid_springs()
    travel = c.GAP_STOP * (c.SPRINGS[0][1] + 19) / (c.STOP[1] + 19)
    say(per_mm * (c.PRELOAD + travel) <= 0.5, f"soft springs: {2 * k_bias * c.PRELOAD:.2f} N together at rest, the lid weighs {full['lid'].val().Volume() * 1.27e-6 * 9.8:.2f} N; strain {per_mm * c.PRELOAD:.2f} % at rest, {per_mm * (c.PRELOAD + travel):.2f} % pressed (0.5 % allowed, they bend across the layers)")
    k, s = c.BEAM_K, c.BEAM_STRAIN
    d = c.SWITCH_H + c.GAP_PLUNGER  # height of the plunger's tip above the board
    kinds = (("usual switch", 1.6 - 0.15, 1.5, 0.0), ("late and stiff switch", 1.6 - 0.35, 1.99, 0.0), ("lowest and latest switch, print 0.05 mm out", 1.5 - 0.35, 1.99, -0.05), ("highest and earliest switch, print 0.05 mm out", 1.75 - 0.05, 1.5, 0.05))
    for n, height, of, off in kinds:
        give = height + off - (d - c.GAP_STOP)
        force = k * max(0, give)
        print(f"      {n}: clicks {give:+.2f} mm before the lid stands on its stop; the switch then gets {force:.1f} N (needs {of} N, may take 30 N); strain of the beam {s * max(0, give):.2f} %" + ("" if force >= of else "  -> a strip of tape on the plunger, see README"))
    say(k * (1.45 - d + c.GAP_STOP) >= 1.99, "the usual switch clicks before the lid stands on its stop, even if it needs the most force the maker allows")
    say(s * (1.45 - d + c.GAP_STOP + 0.05) <= 1.0, "strain of the lid's beam below 1 % with the usual switch, however hard the press")
    say(c.LID_STRAIN * 15 <= 1.0, f"a firm press of 15 N, standing on its stop: strain of the lid's plate {c.LID_STRAIN * 15:.2f} % (1 % at {1 / c.LID_STRAIN:.0f} N)")
    click = d - 1.45  # travel of the plunger until the usual switch clicks
    rows, clicks, n, light = [], 0, 0, 0.0
    for y in (15, 12, 8, 4, 0, -4, -8, -12, -16):
        row = []
        for x in (-16, -12, -6, 0, 6, 12, 16):
            if math.hypot(x, y) > c.LID - 0.8:
                row.append("   . ")
                continue
            n += y >= -6
            for f in np.arange(1.0, 30.1, 0.5):
                if press((x, y), f, click, k, k_bias)[1] >= 1.5:
                    row.append(f"{f:5.1f}")
                    light = max(light, f if y >= 0 else 0)
                    clicks += y >= -6 and f <= 8
                    break
            else:
                row.append("   - ")
                light = 99 if y >= 0 else light
        rows.append((y, row))
    print("      force in N that makes the usual switch click (1.5 N), for a finger at x (across) and y (down, the back is above):")
    print("        y \\ x" + "".join(f"{x:5d}" for x in (-16, -12, -6, 0, 6, 12, 16)))
    for y, row in rows:
        print(f"        {y:5d}" + "".join(row))
    say(light <= 4, f"a press of {light:.0f} N clicks everywhere on the back half of the lid")
    say(clicks == n, "a press of 8 N or less clicks everywhere on the back two thirds of the lid")
    worst = max(press(w, 100.0, d - 1.70, k, k_bias)[1] for w in ((0, 15), (0, 12), (0, 6), (9, 12), (-9, 12)))
    say(worst < 15, f"leaning on the lid with 100 N, highest switch: the switch gets {worst:.1f} N (its maker allows 30 N)")
    q, f, low = press((0, 12), 30.0, click, k, k_bias)
    moved = solid(c.make_lid(springs=False)).translate((0, 0, -c.LID_TOP)).rotate((math.degrees(q[2]), -math.degrees(q[1]), 0)).translate((0, 0, c.LID_TOP + q[0] + 0.02))
    sw = m3.Manifold.cube((6, 5, 4), True).translate((0, 15, 15.7))
    say(common(moved, both([S["body"], S["light ring"], board - sw])) < 0.05, f"pressed to the end the lid (back edge down {low:.2f} mm) touches nothing but its feet")
    print(f"\n{'everything fits' if not failed else str(len(failed)) + ' FAILED'}")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1]))
