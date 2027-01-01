#!/usr/bin/env python3
"""How the body and the board in it give way: a finite-element model of the right half (blocks of 0.4 mm). Needs numpy, scipy, shapely, cadquery, manifold3d.
The board hangs from the posts on the inner wall of the light chamber. That wall is joined to the outer wall in front only, because the
light ring goes in everywhere else. This shows what a finger on the lid does to the board, what the supports in the base are for,
and whether the upper half lifts off beside the USB socket."""
import math

import numpy as np
import scipy.sparse as sp
import scipy.sparse.linalg as sl
import shapely

import case as c
import case_fit as fit

H, NU = 0.4, 0.38
PETG, FR4 = 2000.0, 20000.0  # MPa


def element():
    """Stiffness of one block for E = 1: 8 corners, and 3 inner modes so that thin plates bend as they should."""
    D, f = np.zeros((6, 6)), 1 / ((1 + NU) * (1 - 2 * NU))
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
    return K[:24, :24] - K[:24, 24:] @ np.linalg.solve(K[24:, 24:], K[24:, :24])


body = fit.solid(c.make_body(ribs=False), 0.05)
nx, ny = int(35 / H), int(70 / H) + 1
x, y = (np.arange(nx) + 0.5) * H, (np.arange(ny) - ny / 2 + 0.5) * H
nb = round((c.ZT - c.ZB) / H)  # layers of the board
low = round((c.ZT - c.SKZ) / H)  # layers of the body below the board's top
z = c.ZT + (np.arange(-low, round((c.TOP - c.ZT) / H)) + 0.5) * H
X, Y = np.meshgrid(x, y, indexing="ij")
V, M = np.zeros((nx, ny, len(z)), bool), np.zeros((nx, ny, len(z)))
for k, h in enumerate(z):
    for p in body.slice(h + (-0.03 if k == low else 0.03)).to_polygons():  # outlines and holes: a point inside an odd number of them is solid
        V[:, :, k] ^= shapely.contains_xy(shapely.Polygon(p), X, Y)
    M[:, :, k] = PETG
    if c.ZB < h < c.ZT:
        flat = (np.hypot(X, Y) < 30.2) & ((Y > -19.7) | (X < 8.1)) & (Y > -25.2) & ~((np.hypot(X, Y) > 8.2) & (np.hypot(X, Y) < 9.7))
        assert not (V[:, :, k] & flat).any()
        V[:, :, k] |= flat  # its edge is drawn a little short, so that no block touches the skirt
        M[:, :, k][flat] = FR4
I, J, K = np.nonzero(V)
n, m = ny + 1, len(z) + 1
con = np.stack([((I + (a & 1)) * n + J + ((a >> 1) & 1)) * m + K + (a >> 2) for a in range(8)], 1)
used, con = np.unique(con, return_inverse=True)
con = con.reshape(-1, 8)
px, py, pz = used // (n * m) * H, (used // m % n - ny / 2) * H, c.ZT + (used % m - low) * H
r = np.hypot(px, py)
# body and board share corners at z = ZT only under the posts: that is the screwed joint
dof = (con[:, :, None] * 3 + np.arange(3)).reshape(-1, 24)
size = 3 * len(used)
val = (element().ravel()[None] * M[I, J, K][:, None]).ravel()
A = sp.csc_matrix((val, (np.repeat(dof, 24, 1).ravel(), np.tile(dof, (1, 24)).ravel())), shape=(size, size))
joint = V[:, :, low - 1] & V[:, :, low] & (np.hypot(X, Y) < 31)
near_board = sum((V[1:, :, k] & V[:-1, :, k] & ((np.hypot(X, Y)[1:] > 31) != (np.hypot(X, Y)[:-1] > 31))).sum() for k in range(low - nb, low))
print(f"{len(con)} blocks; the posts stand on the board with {joint.sum() * H * H:.0f} mm2; blocks of the board that touch the skirt: {near_board}", flush=True)
side = np.nonzero(px < 0.01)[0]
pick = lambda t: np.nonzero(t)[0]  # noqa: E731
angle = np.degrees(np.arctan2(px, py))
seam = pick((r > c.WALL0) & (abs(pz - c.ZT) < 0.01))
bars = [pick((r > c.SK0 - 0.1) & (r < c.SK1) & (abs(pz - c.BAR) < 0.21) & (abs(angle - a) < 5)) for a in c.HOOK_A if a > 0]


def solver(held):
    e = np.full(size, 1e-7)
    e[3 * side] = 1e7  # the plane of symmetry
    e[3 * held + 2] = 1e7
    e[3 * held[:1] + 1] = 1e7
    return sl.splu((A + sp.diags(e)).tocsc(), permc_spec="MMD_AT_PLUS_A", diag_pivot_thresh=0.0, options={"SymmetricMode": True}).solve


def force(where, newton):
    f = np.zeros(size)
    f[3 * where + 2] = newton / 2 / len(where)  # half the light, half the force
    return f


rise = lambda u, s: u[3 * s + 2].mean()  # noqa: E731
under = abs(pz - c.ZB) < 0.01
spot = lambda p, q=1.7: pick(under & (np.hypot(px - p[0], py - p[1]) < q))  # noqa: E731
top = lambda p, q=1.7: pick((abs(pz - c.ZT) < 0.01) & (r < 31) & (np.hypot(px - p[0], py - p[1]) < q))  # noqa: E731
solve = solver(seam)
finger = [(0, 15), (0, 0), (0, -12)]
pads = [p for p in c.PADS if p[0] > 0]
look = {"at the socket": spot((0, 28)), "at the button": spot((0, 15)), "beside the sensor": pick(under & (r > 9.8) & (r < 11))}
for p in pads:
    look[f"over the support at {p}"] = spot(p)
free = {}
for p in finger:
    # the lid passes the finger's force on through its back stop and its front feet
    back = (p[1] + 15.2) / (18 + 15.2)
    u = solve(force(top((0, 18), 1.7), -5 * back) + force(top((7, -15.2), 1.5), -5 * (1 - back)))
    free[p] = u
    print(f"5 N on the lid at {p}, no supports: the board moves by " + ", ".join(f"{rise(u, s):+.2f} mm {n}" for n, s in look.items()), flush=True)
# the supports: the board comes to rest on them after AIR; forces that keep it there, never pulling
AIR = c.PAD_AIR
unit = [solve(force(spot(p), 1.0)) for p in pads]
G = np.array([[rise(u, spot(p)) for u in unit] for p in pads])
for p in finger:
    for newton in (5, 15, 50):
        s = newton / 5
        d = np.array([-rise(free[p], spot(q)) * s - AIR for q in pads])
        on = [i for i in range(len(pads)) if d[i] > 0]
        R = np.zeros(len(pads))
        while on:
            R[:] = 0
            R[on] = np.linalg.solve(G[np.ix_(on, on)], d[on])
            if (R[on] >= 0).all():
                break
            on = [i for i in on if R[i] > 0]
        u = free[p] * s + sum(q * w for q, w in zip(R, unit))
        print(f"{newton} N on the lid at {p}, supports with {AIR:.2f} mm of air: they take {', '.join(f'{q:.1f}' for q in R)} N (pairs); the board moves by " + ", ".join(f"{rise(u, s_):+.2f} mm {n}" for n, s_ in look.items()), flush=True)
solve = None  # gives back the memory of the first solution before the second one needs it
solve = solver(np.concatenate(bars))
u = solve(force(pick((py > 32) & (pz > c.TOP - 0.3)), 5.0))
print(f"5 N upwards on the outer wall above the socket, base held, hooks in their windows: the seam opens by {rise(u, pick((py > 33) & (abs(pz - c.ZT) < 0.5) & (r > c.WALL0))):.3f} mm there; the inner wall with the board moves by {rise(u, spot((0, 28))):+.2f} mm")
