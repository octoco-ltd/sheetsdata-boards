#!/usr/bin/env python3
"""How far the light's own heat warms its air sensor: kelvin for every watt, by place; a low and a high case; the time it takes; the hottest parts.
Calculated for revision 0.7: the board of 0.6 without R19, D22 and C42, with U8 set to about 1 A. Case closed, on 3 mm feet on a desk, sensor down.

Model: finite volumes in three dimensions. Board with its real copper, sensor on its island, slot, module, socket, air, printed case. Heat leaves through
top and side (moving air and radiation), through the 3 mm of air below into the desk, and a little through the cable. The air inside only conducts and
lets radiation across: it is too thin a layer to start moving (the run checks that).
Left out: springs, supports and snap arms, air through the slits of the base, light that leaves the case (a few percent of the lights' watts).
Needs numpy and scipy; takes under a minute. A still finer grid of 957 000 cells (not run here, it takes minutes) gives ring 14.1, radio 15.4, U4 20.1, sensor 111 K/W. The low and high values come from assumptions, so they are bounds for this model, not promises."""
import os
import sys
os.environ.setdefault("OPENBLAS_NUM_THREADS", "1")       # more threads only wait for each other here
import numpy as np
import scipy.sparse as sp
from scipy.sparse.linalg import LinearOperator, cg
sys.dont_write_bytecode = True
import geometry as g

# ---- watts
V33, VUSB, ETA = 3.327, 5.0, (0.80, 0.88, 0.92)        # V; V; LMR54410 Fig. 6-2 p.8 starts at 8 V in, so what it does at 5 V and little load is assumed
RADIO = {"radio off": 38, "asleep between beacons": 50, "always listening": 82}   # mA at 3.3 V: CPU running, ESP32-C6-MINI-1 p.28; 45 to 55 assumed; receiving HT40 p.27
LIGHTS = {"lights off": 0, "evening, 16 mA": 16, "5 green": 21*.5+5*5*285/255, "day, 50 mA": 50}           # mA at 5 V: 0.5 idle each, 5 per colour, SK6805-EC20 p.6; limits of our firmware
I_SENSOR = (15, 16.5, 18)                              # mA at 3.3 V, every 5 s: typical, middle, highest, SCD4x v1.7 p.4
RON, RFUSE = (.085, .135), (.04, .12)                  # ohm: U8 and U5 typical, highest when hot, TPS2553 p.6; F1 of revision 0.7
# ---- what the heat passes through: low case, usual, high case for the sensor's warmth. All assumed; the usual value is from common tables or the estimate beside it
RANGE = {
    "film":   (1.5, 1.0, .75, "air and radiation outside, times the usual value"),
    "desk":   (.200, .077, .035, "W/K, from under the light into the desk and the room"),   # wood 25 mm, 0.15 W/mK, 8 W/m2K on both faces, as a fin round a disc of 69 mm: 0.077. Glass or metal more, a cloth less
    "petg":   (.25, .18, .12, "W/mK, printed plastic"),
    "inside": (6.0, 5.0, 3.5, "W/m2K, radiation across the air inside"),                    # 4 x 5.67e-8 x 300^3 = 6.1 for two black faces
    "copper": (1.0, .8, .6, "share of the board's copper that carries heat; the rest is cut by gaps"),
    "fr4":    (.9, .6, .3, "W/mK, board without copper, along the board"),
    "sensor": (10., 3., 1., "W/mK, inside of the sensor"),
    "cable":  (.020, .008, .003, "W/K, into plug and cable")}
H_TOP, H_SIDE = 10.5, 11.5                             # W/m2K, for 3 to 4 K: radiation 5.4, still air 5 above a disc of 69 mm and 6 at a wall of 21 mm (0.54 and 0.59 Ra^0.25, rounded; the run prints them)
K_AIR, K_CU, K_MODULE, K_SOCKET, K_POST, K_RUBBER = .026, 390, 10, 15, .5, .2     # W/mK; module under its metal can, socket, post with its steel screw, feet: assumed
HEAT = dict(air=1.2e3, plastic=1.3e6, board=1.9e6, sensor=1.2e6, module=2.0e6, socket=3.0e6)                      # J/m3K, assumed
C_DESK = (40, 90, 200)                                 # J/K, the piece of desk that warms up too: assumed
# copper of all four layers together, in steps of 3 um, a letter for every 2 x 2 mm: back at the top, as seen from above. From air-dial.kicad_pcb; "." = no board. 35 + 15.2 + 15.2 + 35 um would be X
COPPER = """
..........0EKHPNPHJE0.......... ........6LTVRQSSVPPXTK6........ ......0MSSVVULRTVNRVVRUL0...... .....6SUVRTSVNQWQOVRSTTVS6..... ....FURWTTVVXSQSSVXRSVUVRUF....
...6VVUUORVTVWVWUXVRSVVVVVU6... ..0SSUUUSTSUWTTOVXWWXXWRTURT0.. ..MVVSRUSXXWVVSNSXXXWXVSXTWVM.. .6UTVGHSPWXWXWUVRXXWWXXWGGVVU6. .KQUP44SUXXXXXXXXSXWWWXS44PSRK.
0TVVVGHVXWXWXSSMRRRXXTXWHGVVVT0 EWRQUXSXXWXXO00000JRWSXXXXXVVWE JNPSRVXXXVVO0000000KSWUVXVVUSRK OVNNSWXVNQT000747000NWXXXXXUWVO OWVXWXVWONJ037797700OUXWXWXWVWO
NSUXXVSSTPF647CFC740MVWXXXXXTSO OUVWXVLSSTM377797860QUXWXXXWWVO OUXVXWSVTRP000747000RWXXXXXVVVO KRRVTFJVVSRH0000000LQXXWKFTVTQJ EUVVM16WWVTRJ00000KPWXXX61MWSWE
0TVWSFKWWVVTROSMQOQWXWXWKFSTQS0 .LUPUXXXXVVVSNTQNQUWXXXXXWVVQK. .6SVUWVVSVVSMQNSPQRUXWXWXUSUT6. ..MWTSVVOVPQUSUTVUUVUUWVSRRSM.. ..0TPSXVWUVRSXXWXXQSSXWXXWRS0..
...B0000000GRWXWXUPF00000000... ...........HQPTXXWTH........... ...........DOOOOOOOD........... ............................... ............................... ...............................""".split()
CU = np.array([[0 if c == "." else int(c, 36)*3e-6 for c in row] for row in COPPER])[::-1]                     # m; row 0 = front
BRIDGE_CU = 35e-6*1.4/5                                # four tracks, 1.4 mm wide together, across a bridge of 5 mm
PLACE = {"U3": (13, 17.6), "U4": (-14.6, -1.4), "U5": (-24, 5.4), "U8": (-12.7, 18.3), "F1": (-6.4, 20.8), "U1": (0, -17.5)}       # mm, from the board file
PSI = {"U3": 30, "U4": 54.1, "U5": 28.9, "U8": 28.9}   # K/W from the board beside it to the chip: LMR54410 p.5, TPS7A20 p.6, TPS2553 p.6


def lines(*stops):
    """Grid lines: between two stops as many equal cells as the wanted size asks for."""
    out = [stops[0][0]]
    for (a, _), (b, d) in zip(stops, stops[1:]): out += list(np.linspace(a, b, max(1, round((b-a)/d))+1)[1:])
    return np.array(out)


class Light:
    """The heat network. G x rise = watts; the desk is one more point at the end."""
    def __init__(s, fine=1, **change):
        p = {k: v[1] for k, v in RANGE.items()} | change
        half = lines((0, 0), (4.35, 1.1), (4.75, .4), (5.05, .3), (5.95, .9), (8.2, .75), (9.7, .75), (12, 1.15), (22.8, 1.8), (24.6, 1.8), (31.4, 1.7), (34.5, 1.55))
        x = np.r_[-half[:0:-1], half]; z = lines((2.9, 0), (4.9, 2), (6, 1.1), (10.1, 2.05), (11.2, 1.1), (11.7, .5), (12.5, .8), (14.1, 1.6), (21.7, 2.54), (22.3, .6), (22.9, .6), (23.9, 1))
        for _ in range(1, fine): x, z = [np.unique(np.r_[q, (q[1:]+q[:-1])/2]) for q in (x, z)]
        dx, dz = np.diff(x), np.diff(z); xc, zc = (x[1:]+x[:-1])/2, (z[1:]+z[:-1])/2; n, m = len(xc), len(zc)
        X, Y, Z = np.meshgrid(xc, xc, zc, indexing="ij"); R = np.hypot(X, Y); AX, AY = abs(X), abs(Y); sq = np.maximum(AX, AY)
        inside = R < g.R_OUT; k = np.full(X.shape, K_AIR); kz = k.copy(); c = np.full(X.shape, HEAT["air"]); solid = np.zeros(X.shape, bool)
        def fill(where, along, through, heat): k[where] = along; kz[where] = through; c[where] = heat; solid[where] = True
        # printed case: floor with the sensor's opening and collar, wall, lid with its rim, light ring, inner wall of the light chamber, posts
        P = p["petg"]; wall = (R > 31.4) & ((R > g.R_IN) | (Z < 14.1)); floor = (Z < 4.9) & (sq > 4.75); collar = (sq > 4.75) & (sq < 5.95) & (Z < 11.2)
        lid = (Z > 22.3) & (R < 24.6) | (Z > 21.7) & (R > 18.8) & (R < 24.6); ring = (Z > 22.9) & (R > 24.6); chamber = (R > 22.8) & (R < 24.6) & (Z > 14.1)
        for w in (wall, floor, collar, lid, ring, chamber): fill(w, P, P, HEAT["plastic"])
        for hx, hy in g.HOLES:
            d = np.hypot(hx, hy)
            for out in (0, 1.5): fill((np.hypot(X-hx*(1+out/d), Y-hy*(1+out/d)) < 2.5) & (Z > 14.1) & (Z < 22.3), K_POST, K_POST, HEAT["plastic"])
        # board: circle, cut off in front beside the tongue; slot round the island with round ends; copper from the map
        a = np.arcsin(3.25/8.95); ends = [np.hypot(X+8.95*np.cos(a), Y-t*8.95*np.sin(a)) < .75 for t in (-1, 1)]
        neck = (X < 0) & (abs(np.arctan2(Y, -X)) < a); ann = (R > g.R_ISLAND) & (R < g.R_SLOT); slot = ann & ~neck | ends[0] | ends[1]
        plate = (Z > 12.5) & (Z < 14.1) & (R < g.R_BOARD) & ((Y > g.SHOULDER) | (AX < g.TONGUE) & (Y > g.ANT_LINE)) & ~slot
        cell = lambda q: np.clip(((q+31)//2).astype(int), 0, 30)
        cu = np.where(ann & neck, BRIDGE_CU/.8, CU[cell(Y), cell(X)])                       # the four tracks run through without gaps, as long as the usual share of 0.8 is set
        fill(plate, (p["fr4"]+K_CU*p["copper"]*cu/1.6e-3)[plate], .3, HEAT["board"])
        sensor = (sq < 4.35) & (Z > 6) & (Z < 11.7) | (sq < 5.05) & (Z > 11.7) & (Z < 12.5); fill(sensor, p["sensor"], p["sensor"], HEAT["sensor"])
        module = (AX < g.MOD_W/2) & (Y > g.ANT_LINE-g.ANT_L) & (Y < -14) & (Z > 10.1) & (Z < 12.5); fill(module & (Y > g.ANT_LINE), K_MODULE, K_MODULE, HEAT["module"]); fill(module & (Y < g.ANT_LINE), .5, .5, HEAT["board"])
        socket = (AX < 4.5) & (Y > 24.15) & (Y < 31.5) & (Z > 8) & (Z < 12.5); fill(socket, K_SOCKET, K_SOCKET, HEAT["socket"])
        # radiation across the air, from the solid below to the solid above: as extra conduction, in proportion to the height of the gap
        gap = np.zeros(X.shape); run = np.zeros((n, n))
        for i in range(m): run = np.where(solid[:, :, i], 0, run+dz[i]); gap[:, :, i] = run
        for i in range(m-2, -1, -1): gap[:, :, i] = np.where(~solid[:, :, i] & ~solid[:, :, i+1], gap[:, :, i+1], gap[:, :, i])
        kz = np.where(solid, kz, K_AIR+p["inside"]*gap*1e-3); s.gap = gap[(R > 10.2) & (R < 18) & (Z > 14.1) & ~solid].max()
        # the network
        num = np.full(X.shape, -1); num[inside] = np.arange(inside.sum()); N = inside.sum(); D = [dx[:, None, None]*1e-3, dx[None, :, None]*1e-3, dz[None, None, :]*1e-3]
        V = D[0]*D[1]*D[2]*np.ones(X.shape); I, J, W = [], [], []; out = np.zeros(N+1); stair = 0; side = np.zeros(N+1)
        for ax, K in ((0, k), (1, k), (2, kz)):
            A = V/D[ax]; r = D[ax]/2/K/A; lo = [slice(None)]*3; hi = lo.copy(); lo[ax], hi[ax] = slice(None, -1), slice(1, None); lo, hi = tuple(lo), tuple(hi)
            both = inside[lo] & inside[hi]; I.append(num[lo][both]); J.append(num[hi][both]); W.append(1/(r[lo]+r[hi])[both])
            if ax < 2:                                                                       # outer wall: stairs, so their area is brought back to that of the round wall
                pad = np.pad(inside, [(1, 1) if q == ax else (0, 0) for q in range(3)])
                for shift in (slice(None, -2), slice(2, None)):
                    sl = [slice(None)]*3; sl[ax] = shift; face = inside & ~pad[tuple(sl)]; stair += A[face].sum(); np.add.at(side, num[face], A[face])
        side *= 2*np.pi*g.R_OUT*21e-3*1e-3/stair; area = (D[0]*D[1]*np.ones(X.shape))
        s.parts = {"side": side*H_SIDE*p["film"], "top": np.zeros(N+1), "cable": np.zeros(N+1), "desk": np.zeros(N+1)}
        top = num[:, :, -1][inside[:, :, -1]]; s.parts["top"][top] = 1/(1/(H_TOP*p["film"])+D[2][0, 0, -1]/2/kz[:, :, -1][inside[:, :, -1]])*area[:, :, -1][inside[:, :, -1]]
        w = socket & (Y > 30); s.parts["cable"][num[w]] = p["cable"]/w.sum(); s.parts["desk"][N] = p["desk"]
        b = inside[:, :, 0]; foot = np.zeros((n, n), bool)
        for fx, fy in ((0, 26.2), (26.2, 0), (0, -26.2), (-26.2, 0)): foot |= np.hypot(X[:, :, 0]-fx, Y[:, :, 0]-fy) < 5
        under = np.where(foot, K_RUBBER/3e-3, K_AIR/3e-3+p["inside"]); I.append(num[:, :, 0][b]); J.append(np.full(b.sum(), N)); W.append((area[:, :, 0]/(1/under+D[2][0, 0, 0]/2/kz[:, :, 0]))[b])
        I, J, W = map(np.concatenate, (I, J, W)); off = sp.coo_matrix((np.r_[W, W], (np.r_[I, J], np.r_[J, I])), shape=(N+1, N+1)).tocsr()
        s.G = (sp.diags(np.asarray(off.sum(1)).ravel()+sum(s.parts.values()))-off).tocsr(); s.C = np.r_[(V*c)[inside], C_DESK[1]]; s.N = N; s.p = p
        # where the watts go in, each adding up to 1
        def put(w): q = np.zeros(N+1); q[num[w & inside]] = V[w & inside]; return q/q.sum()
        near = lambda px, py, r: plate & (np.hypot(X-px, Y-py) < r)
        leds = [put(near(*g.led(i)[:2], 1.3)) for i in range(g.N_LED)]
        s.q = {k_: put(near(*v, 1.5)) for k_, v in PLACE.items() if k_ != "U1"}; s.q["module"] = put(module & (Y > g.ANT_LINE)); s.q["sensor"] = put(sensor)
        s.q["ring"] = sum(leds)/g.N_LED; s.q["5 green"] = sum(leds[:5])/5; s.q["radio"] = ETA[1]*s.q["module"]+(1-ETA[1])*s.q["U3"]; s.q["island"] = put(plate & (R < g.R_ISLAND))
        s.air = None

    def solve(s, rhs, start=None, extra=None, tol=1e-7):
        A = s.G if extra is None else s.G+sp.diags(extra); d = 1/A.diagonal(); x, bad = cg(A, rhs, x0=start, rtol=tol, maxiter=20000, M=LinearOperator(A.shape, lambda v: d*np.ravel(v)))
        if bad: sys.exit("no solution")
        return x

    def coefficients(s):
        """K/W at the sensor, for every place. A watt at A warms B exactly as much as a watt at B warms A, so one solution with a watt in the sensor gives all."""
        s.seen = s.solve(s.q["sensor"]); return {k: float(q @ s.seen) for k, q in s.q.items()}

    def steps(s, until=6*3600):
        """The same one over time: how the sensor warms after each watt is switched on. Steps of growing length."""
        v = np.zeros(s.N+1); t, dt = 0., 5.; T, Y = [0.], [{k: 0. for k in s.q}]
        while t < until: v = s.solve(s.q["sensor"]+s.C/dt*v, v, s.C/dt, 1e-6); t += dt; dt *= 1.13; T.append(t); Y.append({k: float(q @ v) for k, q in s.q.items()})
        return np.array(T), Y


def watts(lights, radio, sensor=I_SENSOR[1], eta=ETA[1], ron=RON[0], rfuse=RFUSE[0]):
    """W in every place, from mA."""
    v = VUSB
    for _ in range(4): i = (lights+sensor+radio*V33/(eta*v))*1e-3; v = VUSB-i*(ron+rfuse)
    return {"ring": lights*v*1e-3, "module": radio*V33*1e-3, "U3": radio*V33*1e-3*(1/eta-1), "U4": sensor*(v-3.3)*1e-3, "sensor": sensor*3.3e-3, "U8": i*i*ron, "F1": i*i*rfuse, "U5": (lights*1e-3)**2*ron}


def rise(c, w, lights=None): return sum(c["5 green" if k == "ring" and lights == "5 green" else k]*x for k, x in w.items())


if __name__ == "__main__":
    COLS = ("ring", "5 green", "radio", "module", "U3", "U4", "U8", "sensor")
    print("The light's own heat at its air sensor, revision 0.7. Calculated. Sensor = the average inside its cap; rises are above the air of the room.\n")
    light = Light(); c = light.coefficients(); field = light.solve(sum(x*light.q[k] for k, x in watts(50, 82).items())); tot = sum(watts(50, 82).values())
    print("-- Can the model be trusted to add up? --")
    flow = {k: float(v @ field) for k, v in light.parts.items()}
    print(f"heat balance, {tot*1000:.0f} mW in: " + ", ".join(f"{k} {x*1000:.0f}" for k, x in flow.items()) + f", together {sum(flow.values())*1000:.1f} mW out")
    shell = flow["top"]/(light.parts["top"].sum()); wall = flow["side"]/light.parts["side"].sum(); ra = lambda d, L: 9.81/300*d*L**3/(1.6e-5*2.2e-5)
    print(f"outside it is {shell:.1f} K warm on top and {wall:.1f} K at the side; still air would then take {.54*ra(shell, .0173)**.25*K_AIR/.0173:.1f} and {.59*ra(wall, .021)**.25*K_AIR/.021:.1f} W/m2K, radiation 5.4 more. Set: {H_TOP} and {H_SIDE} together")
    across = light.q["ring"] @ field-shell; print(f"thickest layer of air over the board {light.gap:.1f} mm: Rayleigh number {ra(across, light.gap*1e-3):.0f} at {across:.0f} K across it; air starts to move above about 1700.")
    finer = Light(2); cf = finer.coefficients()
    print(f"grid: {light.N} cells, then {finer.N} (every cell cut in eight). K/W at the sensor: " + ", ".join(f"{k} {c[k]:.2f} -> {cf[k]:.2f}" for k in ("ring", "radio", "U4", "sensor")))
    fix = {k: cf[k]/c[k] for k in c}; print("the finer grid is used below; the other cases run on the first grid and are scaled by the same change\n")

    def case(**change): q = Light(**change).coefficients(); return {k: q[k]*fix[k] for k in q}
    one = {k: [case(**{k: v[e]}) for e in (0, 2)] for k, v in RANGE.items()}
    lo, hi = [case(**{k: v[e] for k, v in RANGE.items()}) for e in (0, 2)]
    likely = {k: [(-1)**(1-e)*sum(max((-1)**(1-e)*(o[q][k]-cf[k]) for q in (0, 1))**2 for o in one.values())**.5+cf[k] for e in (0, 1)] for k in cf}
    print("-- K at the sensor for every watt --"); print(f"{'':44s}" + "".join(f"{k:>9s}" for k in COLS)); row = lambda t, q: print(f"{t:44s}" + "".join(f"{q[k]:9.1f}" for k in COLS))
    row("usual values", cf); row("likely low (squares added)", {k: likely[k][0] for k in cf}); row("likely high", {k: likely[k][1] for k in cf}); row("everything cools", lo); row("everything keeps warm", hi)
    print("one at a time, K/W for ring / radio / U4 / sensor:")
    for k, v in RANGE.items(): print(f"  {k:7s} {v[0]:g} .. {v[1]:g} .. {v[2]:g} {v[3]:74s} " + "  to  ".join(" / ".join(f"{o[q]:.1f}" for q in ("ring", "radio", "U4", "sensor")) for o in one[k]))
    print(f"a watt in the sensor warms its island by {cf['island']:.0f} K and its inside by {cf['sensor']:.0f}")
    print("ring = all 21 alike, 5 green = the first five, front left; radio = module and its regulator U3 together, 88 : 12\n")

    print("-- Rise at the sensor (K): usual (everything cools .. everything keeps warm) --"); print(f"{'':18s}" + "".join(f"{r+f', {i} mA':>34s}" for r, i in RADIO.items()))
    T = {}
    for l, i in LIGHTS.items():
        for r, j in RADIO.items(): T[l, r] = [rise(cf, watts(i, j), l), rise(lo, watts(i, j, I_SENSOR[0], ETA[2]), l), rise(hi, watts(i, j, I_SENSOR[2], ETA[0], RON[1], RFUSE[1]), l)]
        print(f"{l:18s}" + "".join(f"{'%.1f (%.1f .. %.1f)' % tuple(T[l, r]):>34s}" for r in RADIO))
    w = watts(LIGHTS["5 green"], 38); share = {k: cf["5 green" if k == "ring" else k]*x for k, x in w.items()}
    print("where it comes from, 5 green, radio off: " + ", ".join(f"{k} {w[k]*1000:.0f} mW {share[k]:.2f} K" for k in w))
    print(f"its thermometer may sit in a cooler spot than the average: on the island it is {I_SENSOR[1]*3.3e-3*(cf['sensor']-cf['island']):.1f} K less")
    print(f"measuring every 30 s and not every 5 s (3.2 mA, SCD4x v1.7 p.4) would take {(I_SENSOR[1]-3.2)*1e-3*(3.3*cf['sensor']+1.7*cf['U4']):.1f} K off in every state\n")

    print("-- How long it takes --"); t, y = light.steps(); tau = {}
    for k in ("ring", "radio", "U4", "sensor"):
        s = np.array([q[k] for q in y])/c[k]; tau[k] = float(np.interp(1-np.exp(-1), s, t)); print(f"{k:7s} 63 % after {tau[k]/60:4.0f} min, 90 % after {np.interp(.9, s, t)/60:4.0f} min; a single lag of that length is at most {100*max(abs(s-(1-np.exp(-t/tau[k])))):.0f} % off on the way")
    sl = {}
    for e, name in ((0, "little to warm up: desk 40 J/K, everything cools"), (2, "much to warm up: desk 200 J/K, everything keeps warm")):
        q = Light(**{k: v[e] for k, v in RANGE.items()}); q.C[-1] = C_DESK[e]; qc = q.coefficients(); t, y = q.steps(10*3600); sl[e] = [float(np.interp(1-np.exp(-1), np.array([u[k] for u in y])/qc[k], t))/60 for k in ("ring", "radio")]
        print(f"{name}: ring {sl[e][0]:.0f} min, radio {sl[e][1]:.0f} min")
    print("the sensor's own lag of 120 s (SCD4x v1.7 p.3) comes on top\n")

    print("-- Hottest parts (C), room at 40 C: usual / everything keeps warm --"); hot = Light(**{k: v[2] for k, v in RANGE.items()})
    for name, a in (("usual worst: 50 mA of light, always listening", (50, 82)), ("sending without a break at 15 dBm (251 mA, p.27), 50 mA of light", (50, 251)), ("firmware fault: lights at U5's limit of 150 mA, sending at 19 dBm (316 mA)", (150, 316))):
        rows = []
        for m, p in ((light, watts(*a)), (hot, watts(*a, I_SENSOR[2], ETA[0], RON[1], RFUSE[1]))):
            f = m.solve(sum(x*m.q[k] for k, x in p.items())); at = {k: 40+float(m.q[k] @ f) for k in m.q}
            rows.append({f"chip of {k}": at[k]+p[k]*PSI[k] for k in PSI} | {"module": at["module"], "F1": at["F1"], "board at the lights": at["ring"], "sensor": at["sensor"], "top of the case": 40+m.parts["top"] @ f/m.parts["top"].sum()})
        print(f"{name}, {sum(watts(*a).values()):.2f} W:\n  " + ", ".join(f"{k} {rows[0][k]:.0f} / {rows[1][k]:.0f}" for k in rows[0]))
    print("limits: chip of U3 125 (LMR54410 p.25), U4 125 (TPS7A20 p.5), U5 and U8 125 (TPS2553 p.6), module 85 around it (ESP32-C6-MINI-1 p.26), lights 80 (SK6805-EC20 p.5), sensor 60 (SCD4x v1.7 p.4). The lights' datasheet gives no thermal resistance; one light takes 30 mW at most while the firmware works")
    print("the sensor promises +-0.8 C only from 15 to 35 C at itself, +-1.5 C beyond (p.3)\n")

    print("-- A rule for the firmware --")
    REF = ("5 green", "radio off"); kl, kr = round(cf["ring"]*2)/2, round(cf["radio"]*2)/2; pr = lambda j: watts(0, j)["module"]+watts(0, j)["U3"]; pl = lambda i: i*5e-3
    l0, r0 = pl(LIGHTS[REF[0]]), pr(RADIO[REF[1]]); lag = round((tau["ring"]+tau["radio"])/2/60); off = T[REF]
    print(f"T_shown = T_sensor - {off[0]:.1f} - {kl:.1f} x (ring - {l0:.2f}) - {kr:.1f} x (radio - {r0:.2f}) with ring and radio in W, both through a first-order lag of {lag} min")
    print("After plugging in, everything is still warming up: show the temperature only after 30 min")
    print("T_sensor = with the sensor's own offset at 0. ring = 5 V x the average current that the firmware has added up. radio = module and U3: " + ", ".join(f"{k} {pr(j):.2f}" for k, j in RADIO.items()))
    print(f"how wrong each may be: {off[0]:.1f} is {off[1]:.1f} to {off[2]:.1f}; {kl:.1f} is {lo['ring']:.1f} to {hi['ring']:.1f}; {kr:.1f} is {lo['radio']:.1f} to {hi['radio']:.1f} K/W; {lag} min is {min(sl[0]):.0f} to {max(sl[2]):.0f}")
    print(f"\n{'once warm, offset set beside a thermometer':44s}{'usual change':>13s} |{'no rule':>9s}{'lights only':>13s}{'lights and radio':>18s}   K wrong, the worse of both extreme cases"); worst = [0, 0, 0]
    for (l, r) in T:
        dl, dr = pl(LIGHTS[l])-l0, pr(RADIO[r])-r0; e = []
        for d in (0, kl*dl, kl*dl+kr*dr): e.append(max((T[l, r][q]-T[REF][q]-d for q in (0, 1, 2)), key=abs))
        worst = [max(a, abs(b)) for a, b in zip(worst, e)]; print(f"{l+', '+r:44s}{T[l, r][0]-T[REF][0]:+13.1f} |{e[0]:+9.1f}{e[1]:+13.1f}{e[2]:+18.1f}")
    print(f"{'largest':44s}{'':13s} |{worst[0]:9.1f}{worst[1]:13.1f}{worst[2]:18.1f}")
    print(f"without that thermometer the fixed part alone may be {off[1]-off[0]:+.1f} to {off[2]-off[0]:+.1f} K wrong, whatever the rule does")
    sw, nap = (T["day, 50 mA", "radio off"][0]-T["lights off", "radio off"][0]), T["5 green", "asleep between beacons"][0]-off[0]
    print(f"""
Is it worth having? The sensor itself is +-0.8 C typical from 15 to 35 C (p.3), but it repeats to +-0.1 C.
- The lights: yes. From dark to full they move the reading by {sw:.1f} K, {sw/.8:.0f} times what the sensor promises. 1 K too warm also reads about 3 % too dry at 50 % humidity.
- The radio asleep between beacons: {nap:.1f} K, less than the sensor's own error. Its term may be left out, but it costs nothing. Listening without a break: {T['5 green', 'always listening'][0]-off[0]:.1f} K, so let it sleep first and correct second.
- None of it replaces the thermometer. Without that, no number here makes the temperature better than about {max(off[0]-off[1], off[2]-off[0]):.0f} K, and it shouldn't be shown as a measured value.
- With it and the rule: about {(worst[2]**2+.8**2)**.5:.0f} K at the edges of what is assumed here. Fine for a hint, not for a thermostat. The sensor's default offset of 4 C looks too small for this case.""")
