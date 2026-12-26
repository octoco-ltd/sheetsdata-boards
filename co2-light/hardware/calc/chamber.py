#!/usr/bin/env python3
"""How much of the light leaves through the ring, for three floors of the light chamber: white board, black board, black board with white print round the lights.
Model: the chamber as a long channel, 7.4 mm wide and 8.05 mm high, every surface scatters evenly (Hottel's strings for who sees whom). Estimate: the reflectances are typical values, not measured on our material."""
import math
import numpy as np
W, H = 7.4, 8.05                                  # mm, between the walls; from the lights' face to the ring
WALL, RING, THROUGH = .80, .55, .35                # white plastic wall; 1 mm of white plastic: sent back, let through
d = math.hypot(W, H); FC = (d-H)/W; FW = (1-FC)/2; WC = W*FW/H; WW = 1-2*WC          # floor sees ring, floor sees one wall, wall sees floor (or ring), wall sees wall
F = np.array([[0, FC, FW, FW], [FC, 0, FW, FW], [WC, WC, 0, WW], [WC, WC, WW, 0]])      # floor, ring, wall, wall
s = (W/2)/math.hypot(W/2, H); start = np.array([0, s, (1-s)/2, (1-s)/2])                 # the light sits in the middle of the floor
def out(floor):
    r = np.array([floor, RING, WALL, WALL]); hit = start.copy(); total = start.copy()
    for _ in range(400): hit = (hit*r) @ F; total += hit
    return total[1]*THROUGH
GAP, PARTS = .14, .11                             # shares of the chamber's floor: dark gap between board and case; lights, capacitors, plug
def floor(printed, rest, ink=.70): return PARTS*.30+printed*ink+(1-GAP-PARTS-printed)*rest
if __name__ == "__main__":
    P = .43                                        # printed share, measured in the KiCad file: 424 of 980 mm2
    F_ = (("white solder mask", floor(0, .75)), ("black solder mask", floor(0, .05)), ("black, white print round the lights", floor(P, .05))); a = out(F_[0][1]); print("share of the light that leaves through the ring (estimate)")
    for t, f in F_: print(f"  {t:38s} floor sends back {f*100:3.0f} %   {out(f)*100:4.1f} %   {out(f)/a*100:4.0f} % of the white board")
