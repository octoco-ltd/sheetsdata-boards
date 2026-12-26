#!/usr/bin/env python3
"""Differential impedance of an edge-coupled pair on the outer layer of JLCPCB stack-up JLC04161H-7628.
2-D field solver (finite differences, odd mode, half the cross-section). Needs numpy.
Stack-up and solder mask figures: jlcpcb.com/impedance, read 26 December 2026:
prepreg 7628 0.2104 mm, dielectric constant 4.4; outer copper 0.035 mm; solder mask 3.8, 1.2 mil on the
laminate and between traces, 0.6 mil on the copper. Trace drawn as a rectangle (no etch taper)."""
import numpy as np, sys
EPS0, C = 8.8541878128e-12, 299792458.0

def solve(w, s, gnd_gap=None, h=0.2104, t=0.035, er=4.4, mask=True, n=30, W=2.0, H=1.2):
    """w trace width, s gap between the two traces, gnd_gap distance to ground copper beside the pair; mm."""
    d = h/n                                                # the laminate surface lies exactly on a grid line; t is 5 cells
    nx, ny = int(round(W/d))+1, int(round(H/d))+1
    x, y = np.arange(nx)*d, np.arange(ny)*d                # x=0 is the symmetry line, y=0 the ground plane
    X, Y = np.meshgrid(x, y, indexing="ij")
    cond = np.zeros((nx, ny), bool); V = np.zeros((nx, ny))
    e = d*0.3
    tr = (X >= s/2-e) & (X <= s/2+w+e) & (Y >= h-e) & (Y <= h+t+e)
    cond |= tr; V[tr] = 1.0
    cond[:, 0] = True; cond[0, :] = True; cond[-1, :] = True; cond[:, -1] = True   # ground, odd-mode wall, box
    if gnd_gap is not None:
        g = (X >= s/2+w+gnd_gap-e) & (Y >= h-e) & (Y <= h+t+e); cond |= g; V[g] = 0
    def charge(dielectric):
        # permittivity in cells (between nodes)
        xc, yc = (np.arange(nx-1)+.5)*d, (np.arange(ny-1)+.5)*d
        XC, YC = np.meshgrid(xc, yc, indexing="ij"); E = np.ones_like(XC)
        if dielectric:
            E[YC < h] = er
            if mask:
                m1, m2 = 0.0305, 0.0152
                E[(YC > h) & (YC < h+m1)] = 3.8
                E[(YC > h) & (YC < h+t+m2) & (XC > s/2-0.0305) & (XC < s/2+w+0.0305)] = 3.8
        P = np.pad(E, 1, mode="edge")                      # cell (i,j) sits at P[i+1,j+1]
        ex = (P[1:, :-1]+P[1:, 1:])/2                      # link i -> i+1
        aE = ex[:nx, :ny]; aW = ((P[:-1, :-1]+P[:-1, 1:])/2)[:nx, :ny]
        aN = ((P[:-1, 1:]+P[1:, 1:])/2)[:nx, :ny]; aS = ((P[:-1, :-1]+P[1:, :-1])/2)[:nx, :ny]
        tot = aE+aW+aN+aS; U = V.copy(); red = (np.add.outer(np.arange(nx), np.arange(ny)) % 2) == 0
        om = 2/(1+np.sin(np.pi/max(nx, ny))); free = ~cond
        for it in range(6000):
            old = U.copy() if it % 100 == 0 else None
            for col in (red, ~red):
                N = np.zeros_like(U)
                N[1:-1, 1:-1] = (aE[1:-1, 1:-1]*U[2:, 1:-1]+aW[1:-1, 1:-1]*U[:-2, 1:-1]
                                 + aN[1:-1, 1:-1]*U[1:-1, 2:]+aS[1:-1, 1:-1]*U[1:-1, :-2])/tot[1:-1, 1:-1]
                m = col & free; U[m] += om*(N[m]-U[m])
            if old is not None and it and np.abs(U-old).max() < 1e-7: break
        # energy: 1/2 C V^2 -> C = sum eps (dU)^2
        ec = aE[:-1, :]; q = (ec*(U[1:, :]-U[:-1, :])**2).sum() + (aN[:, :-1]*(U[:, 1:]-U[:, :-1])**2).sum()
        return q*EPS0
    c1, c0 = charge(True), charge(False)
    return 2/(C*np.sqrt(c1*c0)), c1/c0

if __name__ == "__main__":
    # check of the solver on a case with a known answer: single trace far from its neighbour = 2 x single-ended
    z, ee = solve(0.36, 1.4, mask=False, W=3.0)
    ipc = 87/np.sqrt(4.4+1.41)*np.log(5.98*0.2104/(0.8*0.36+0.035))
    print(f"check: lone trace w 0.36, no mask: {z/2:.1f} ohm, eps_eff {ee:.2f}; IPC-2141 formula: {ipc:.1f} ohm")
    for w, s, g in ((0.20, 0.15, 0.25), (0.22, 0.15, 0.25), (0.25, 0.15, 0.25), (0.25, 0.20, 0.25), (0.28, 0.20, 0.25), (0.25, 0.20, None), (0.25, 0.20, 0.20)):
        z, ee = solve(w, s, g); print(f"w {w:.2f} gap {s:.2f} ground beside at {g}: Zdiff {z:.1f} ohm, eps_eff {ee:.2f}")
