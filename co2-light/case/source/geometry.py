#!/usr/bin/env python3
"""Where everything sits, in mm, seen from above. x to the right, y to the back (USB side), centre of the board = 0,0.
Run it to check the distances that the design rules in hardware/NOTES.md ask for. The drawings read the same numbers."""
from math import sin, cos, radians, hypot, pi, sqrt, atan2, degrees

R_BOARD = 31.0
ANT_LINE = -25.2                 # board ends here under the module: the antenna is outside the board
TONGUE = 8.1                     # half width of the tongue that carries the module
SHOULDER = -19.7                 # board edge left and right of the tongue
MOD_W, MOD_L, ANT_L, MOD_H = 13.2, 16.6, 5.4, 2.4     # ESP32-C6-MINI-1 datasheet p.41, p.44
MOD_ORIGIN = ANT_LINE + 5.6      # KiCad footprint origin; antenna line sits 5.6 mm from it
R_LED, N_LED, LED_SPAN = 28.2, 21, 258.0              # ring radius, count, first to last LED in degrees (radius chosen by scanning: clears the USB pins)
R_ISLAND, R_SLOT, BRIDGE = 8.2, 9.7, 5.0              # sensor island, outside of the slot, bridge width (west)
SENSOR = 10.1                                          # SCD4x v1.7 p.24
HOLES = [(19.0, 12.0), (-19.0, 12.0), (19.5, -8.0), (-19.5, -8.0)]; HOLE_D, HEAD_D = 2.2, 3.8
USB_C = (0.0, 27.825)                                  # footprint centre: shell 0.5 mm proud of the board edge
BUTTON = (0.0, 15.0)
R_IN, WALL = 32.0, 2.5; R_OUT = R_IN + WALL

def led(i):
    """i = 0..20 from front left, clockwise; returns x, y, angle clockwise from the back."""
    a = -LED_SPAN/2 + i*LED_SPAN/(N_LED-1); return R_LED*sin(radians(a)), R_LED*cos(radians(a)), a

TABS = 45.15             # degrees from the back: the two rear break-off tabs; the two at the front sit on the shoulders, 13.6 to 18.6 mm from the middle
def bites():
    """holes of 0.5 mm along the four break-off tabs"""
    out = [(s*(13.85+.75*i), SHOULDER) for s in (-1, 1) for i in range(7)]
    for a in (-TABS, TABS):
        n = (sin(radians(a)), cos(radians(a))); t = (n[1], -n[0])
        for i in range(7): u = -2.25+.75*i; e = sqrt(R_BOARD**2-u*u); out.append((n[0]*e+t[0]*u, n[1]*e+t[1]*u))
    return out

def rect(cx, cy, w, h, rot=0.0):
    """rot clockwise in degrees"""
    c, s = cos(radians(-rot)), sin(radians(-rot))
    return [(cx+dx*c-dy*s, cy+dx*s+dy*c) for dx, dy in ((-w/2,-h/2),(w/2,-h/2),(w/2,h/2),(-w/2,h/2))]

def seg_pt(p, a, b):
    ax, ay = a; bx, by = b; dx, dy = bx-ax, by-ay; t = max(0, min(1, ((p[0]-ax)*dx+(p[1]-ay)*dy)/((dx*dx+dy*dy) or 1)))
    return hypot(p[0]-ax-t*dx, p[1]-ay-t*dy)

def poly_dist(P, Q):
    d = 1e9
    for A, B in ((P, Q), (Q, P)):
        for p in A:
            for i in range(len(B)): d = min(d, seg_pt(p, B[i], B[(i+1) % len(B)]))
    return d

def usb_pads():
    x0, y0 = USB_C; out = []
    for sx in (-4.32, 4.32):
        out.append(("shell pin back", rect(x0+sx, y0-3.105, 1.0, 2.1))); out.append(("shell pin front", rect(x0+sx, y0+1.075, 1.0, 1.8)))
    for sx in (-2.89, 2.89): out.append(("locating peg", rect(x0+sx, y0-2.605, 0.65, 0.65)))
    return out

def outline():
    a = sqrt(R_BOARD**2-SHOULDER**2)
    return a      # x of the point where the circle meets the shoulder

def pair_length():
    """USB pair: connector pads -> ESD part -> round the island on the right -> series resistors -> module"""
    r = 11.4; a0, a1 = 72, -78
    p0, p1 = (r*cos(radians(a0)), r*sin(radians(a0))), (r*cos(radians(a1)), r*sin(radians(a1)))
    return (24.15-19.6) + hypot(p0[0], 19.6-p0[1]) + r*radians(a0-a1) + hypot(p1[0]-(-0.4), p1[1]-(-12.4)) + (14.7-12.4)

if __name__ == "__main__":
    ok = lambda c: "ok  " if c else "FAIL"
    leds = [led(i) for i in range(N_LED)]
    bodies = [rect(x, y, 2.0, 2.0, a) for x, y, a in leds]; pads = [rect(x, y, 1.9, 2.1, a) for x, y, a in leds]   # land pattern SK6805-EC20 p.5, turned 90 degrees
    pitch = 2*R_LED*sin(radians(LED_SPAN/(N_LED-1)/2)); print(f"      LED pitch {pitch:.2f} mm, 21 LEDs over {LED_SPAN:.0f} degrees")
    ant = [(-MOD_W/2, ANT_LINE), (MOD_W/2, ANT_LINE), (MOD_W/2, ANT_LINE-ANT_L), (-MOD_W/2, ANT_LINE-ANT_L)]
    d = min(poly_dist(ant, b) for b in bodies); print(ok(d >= 15), f"nearest LED to the antenna {d:.1f} mm (15 wanted)")
    d = min(poly_dist(ant, rect(x, y, HEAD_D, HEAD_D)) for x, y in HOLES); print(ok(d >= 15), f"nearest screw to the antenna {d:.1f} mm")
    d = poly_dist(ant, rect(0, USB_C[1], 8.94, 7.35)); print(ok(d >= 15), f"USB connector to the antenna {d:.1f} mm")
    print(ok(TONGUE-MOD_W/2 <= 2), f"board beside the antenna's feed point {TONGUE-MOD_W/2:.1f} mm (2 at most)")
    tip = hypot(MOD_W/2, ANT_LINE-ANT_L); print(ok(R_IN-tip >= 0.5), f"antenna corner to the case {R_IN-tip:.2f} mm (corner at radius {tip:.2f})")
    d = min(p[1] for b in pads for p in b)-SHOULDER; print(ok(d >= 0.3), f"LED pads to the board edge at the shoulder {d:.2f} mm")
    m = min(((poly_dist(p, q), n, i+1) for i, p in enumerate(pads) for n, q in usb_pads())); print(ok(m[0] >= 0.25), f"LED pads to the USB connector's holes and pads {m[0]:.2f} mm ({m[1]}, LED {m[2]})")
    d = R_ISLAND-SENSOR/sqrt(2); print(ok(d >= 0.5), f"sensor corner to the edge of its island {d:.2f} mm")
    print(ok(R_SLOT-R_ISLAND >= 1.0), f"slot {R_SLOT-R_ISLAND:.1f} mm wide (JLCPCB: 1.0 at least)")
    d = ANT_LINE+16.6-5.4; print(ok(-d-R_SLOT >= 3), f"module body ends at y = {d:.1f}; {-d-R_SLOT:.1f} mm to the slot")
    d = min(poly_dist(rect(x, y, HEAD_D, HEAD_D), b) for x, y in HOLES for b in bodies); print(ok(d >= 0.5), f"screw head to the nearest LED {d:.2f} mm")
    L = pair_length(); print(f"      USB pair about {L:.0f} mm long, {L*sqrt(3.02)/299.792458*1000:.0f} ps")
    area = pi*R_BOARD**2; print(f"      full circle {area/100:.1f} cm2; case {2*R_OUT:.0f} mm across")
    circ = 2*pi*(R_ISLAND+R_SLOT)/2
    kf, kc = 0.3, 390; th = 1.6e-3; cu = (35+15.2+15.2+35)*1e-6; ln = (R_SLOT-R_ISLAND)*1e-3
    full = ln/((kf*th+kc*cu*0.8)*circ*1e-3); br = ln/(kf*th*BRIDGE*1e-3 + kc*(35e-6*(2*0.5e-3+2*0.2e-3)))
    print(f"      heat path island to board: {full:.2f} K/W with copper all round, {br:.0f} K/W through the bridge with four traces ({br/full:.0f} times more)")
