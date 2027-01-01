#!/usr/bin/env python3
"""How the lid bends: a small finite-element model of the lid without its two soft springs (blocks of 0.4 mm). Needs numpy, scipy, cadquery.
Prints how stiff the beam behind the plunger is, what the switch gets when the lid stands on its stop, and the largest strain.
Another value can be tried from the command line: python lid_fe.py BEAM_T=1.2"""
import math
import sys

import numpy as np
import scipy.sparse as sp
import scipy.sparse.linalg as sl

import case as c

for a in sys.argv[1:]:
    name, value = a.split("=", 1)
    setattr(c, name, eval(value))
E, NU, H = 2000.0, 0.38, 0.4  # MPa, PETG as printed, along the layers; edge of a block in mm


def element():
    """Stiffness of one block: 8 corners, and 3 inner modes so that thin plates bend as they should."""
    D, f = np.zeros((6, 6)), E / ((1 + NU) * (1 - 2 * NU))
    D[:3, :3], D[[0, 1, 2], [0, 1, 2]], D[[3, 4, 5], [3, 4, 5]] = f * NU, f * (1 - NU), f * (1 - 2 * NU) / 2
    S = np.array([[x, y, z] for z in (-1, 1) for y in (-1, 1) for x in (-1, 1)], float)

    def B(p):
        n = 1 + S * p
        d = np.vstack([np.stack([S[:, 0] * n[:, 1] * n[:, 2], S[:, 1] * n[:, 0] * n[:, 2], S[:, 2] * n[:, 0] * n[:, 1]], 1) / 8, np.diag(-2 * np.array(p, float))]) * 2 / H
        b = np.zeros((6, 33))
        for i, (x, y, z) in enumerate(d):
            b[:, 3 * i : 3 * i + 3] = [[x, 0, 0], [0, y, 0], [0, 0, z], [y, x, 0], [0, z, y], [z, 0, x]]
        return b

    K = sum(B(p).T @ D @ B(p) for p in S / math.sqrt(3)) * (H / 2) ** 3
    T = -np.linalg.solve(K[24:, 24:], K[24:, :24])
    return K[:24, :24] + K[:24, 24:] @ T, [B(p)[:, :24] + B(p)[:, 24:] @ T for p in ((0, 0, 1), (0, 0, -1), (0, 0, 0))]


def blocks():
    n = int(2 * c.RIM / H) + 2
    x, low = (np.arange(n) - n / 2 + 0.5) * H, c.ZT + min(c.GAP_FRONT, c.GAP_PLUNGER + c.SWITCH_H, c.GAP_STOP)
    z = c.LID_TOP - (np.arange(round((c.LID_TOP - low) / H)) + 0.5) * H
    X, Y = np.meshgrid(x, x, indexing="ij")
    R, V, under = np.hypot(X, Y), np.zeros((n, n, len(z)), bool), c.LID_TOP - c.PLATE
    x0, y0, y1 = c.WALL[0] + (c.WALL[3] - Y) * c.WALL_SLANT, c.WALL[2], c.WALL[3]
    x1 = x0 + c.WALL[1]
    for k, h in enumerate(z):
        if h > under:
            V[:, :, k] = (R < min(c.RIM, max(c.LID, c.SLOPE - 0.1 - h))) & ((np.hypot(X - c.DOT[0], Y - c.DOT[1]) > 1.2) | (h < c.LID_TOP - c.DEEP))
            continue
        lean = max(0, c.BEAM_GAP - (under - h))
        if h > c.ZT + c.GAP_WALL:
            V[:, :, k] |= (abs(X) > x0 - lean) & (abs(X) < x1 - lean) & (Y > y0) & (Y < y1) & (R < min(c.LOW_R, c.SLOPE - 0.4 - h))
        if h > c.WEB[2]:
            V[:, :, k] |= (abs(X) < x0 - lean) & (Y > c.WEB[0]) & (Y < c.WEB[1])
        if under - c.BEAM_GAP - c.BEAM_T < h < under - c.BEAM_GAP:
            V[:, :, k] |= (abs(X) < x1) & (Y > c.BEAM_Y0) & (Y < c.BEAM_Y1) & (R < c.LOW_R)
        if under - c.BEAM_GAP - c.BEAM_T - c.SPREAD < h < under - c.BEAM_GAP:
            V[:, :, k] |= (abs(X) < c.TIP[0] / 2) & (Y > c.BEAM_Y0 + 0.4) & (Y < c.BEAM_Y1)
        if c.ZT + c.SWITCH_H + c.GAP_PLUNGER < h < under - c.BEAM_GAP:
            V[:, :, k] |= (abs(X) < c.TIP[0] / 2) & (abs(Y - c.g.BUTTON[1]) < c.TIP[1] / 2) & (Y < c.BEAM_Y1)
        if h > c.ZT + c.GAP_STOP:
            V[:, :, k] |= (abs(X - c.STOP[0]) < c.STOP_X / 2) & (abs(Y - c.STOP[1]) < c.STOP_Y / 2)
        if h > c.ZT + c.GAP_FRONT:
            for p in c.FRONT:
                V[:, :, k] |= np.hypot(X - p[0], Y - p[1]) < 1.5
    return x, z, V


Ke, Bs = element()
x, z, V = blocks()
n, m = len(x) + 1, len(z) + 1
I, J, K = np.nonzero(V)
con = np.stack([((I + (a & 1)) * n + J + ((a >> 1) & 1)) * m + K + (0 if a >> 2 else 1) for a in range(8)], 1)
used, con = np.unique(con, return_inverse=True)
con = con.reshape(-1, 8)
dof = (con[:, :, None] * 3 + np.arange(3)).reshape(-1, 24)
size = 3 * len(used)
A = sp.csc_matrix((np.tile(Ke.ravel(), len(dof)), (np.repeat(dof, 24, 1).ravel(), np.tile(dof, (1, 24)).ravel())), shape=(size, size))
px, py, pz = (used // (n * m) - (n - 1) / 2) * H, (used // m % n - (n - 1) / 2) * H, c.LID_TOP - used % m * H


def near(test, height):
    s = np.nonzero(test & (abs(pz - height) < H / 2 + 0.01))[0]
    assert len(s)
    return s


stop = near((abs(px - c.STOP[0]) < c.STOP_X / 2 + 0.05) & (abs(py - c.STOP[1]) < c.STOP_Y / 2 + 0.05), c.ZT + c.GAP_STOP)
walls = near((abs(px) > c.WALL[0] - 0.05) & (py > 0), c.ZT + c.GAP_WALL)
front = [near(np.hypot(px - p[0], py - p[1]) < 1.55, c.ZT + c.GAP_FRONT) for p in c.FRONT]
tip = near((abs(px) < c.TIP[0] / 2 + 0.05) & (abs(py - c.g.BUTTON[1]) < c.TIP[1] / 2 + 0.05), c.ZT + c.SWITCH_H + c.GAP_PLUNGER)
STIFF, extra = 1e6, np.zeros(size)
for f in [stop, *front]:
    extra[3 * f + 2] += STIFF / len(f)
    extra[3 * f] += 1
    extra[3 * f + 1] += 1
solve = sl.factorized((A + sp.diags(extra)).tocsc())


def load(nodes, force):
    v = np.zeros(size)
    v[3 * nodes + 2] = force / len(nodes)
    return solve(v)


def strain(u):
    best, where = 0, None
    for B in Bs:
        s = u[dof] @ B.T
        M = np.stack([s[:, 0], s[:, 3] / 2, s[:, 5] / 2, s[:, 3] / 2, s[:, 1], s[:, 4] / 2, s[:, 5] / 2, s[:, 4] / 2, s[:, 2]], 1).reshape(-1, 3, 3)
        e = abs(np.linalg.eigvalsh(M)).max(1)
        if e.max() > best:
            i = e.argmax()
            best, where = e[i], tuple(float(round(q, 1)) for q in (x[I[i]], x[J[i]], z[K[i]]))
    return 100 * best, where


down = lambda u, s: -u[3 * s + 2].mean()  # noqa: E731
up = load(tip, 1.0)
k = -1 / down(up, tip)
print(f"{len(con)} blocks. The plunger's beam: {k:.1f} N/mm; strain {strain(up)[0] * k:.2f} % for each millimetre, at {strain(up)[1]}")
print(f"at the click, 1.5 N: the beam gives {1.5 / k:.2f} mm, strain {strain(up)[0] * 1.5:.2f} %")
for what, give in (("usual switch", 1.6 - 0.15), ("lowest switch, print 0.05 mm out", 1.5 - 0.35 - 0.05), ("highest switch, print 0.05 mm out", 1.75 - 0.05 + 0.05)):
    d = give - (c.SWITCH_H + c.GAP_PLUNGER - c.GAP_STOP)
    print(f"{what}: standing on its feet, the lid bends the beam by {d:.2f} mm; the switch gets {k * d:.1f} N, strain {strain(up)[0] * k * d:.2f} %")
for where in ((0, 12), (0, 0)):
    u = load(near(np.hypot(px - where[0], py - where[1]) < 5, c.LID_TOP), -50.0)
    print(f"50 N more at {where}: the plunger sinks {down(u, tip):.2f} mm more, so the switch gets {k * down(u, tip):.1f} N more; the walls sink {-u[3 * walls + 2].min():.2f} mm; the face sinks {down(u, near(np.hypot(px - where[0], py - where[1]) < 1.6, c.LID_TOP - c.PLATE)):.2f} mm, strain {strain(u)[0]:.2f} %")
