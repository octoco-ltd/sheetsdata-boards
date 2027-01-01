#!/usr/bin/env python3
"""Power budget, the lights' current pulses, the 5 V rail, start-up, plugging in, sleep, heat and brightness. Plain Python.
Revision 0.7. Every constant names its source: part and datasheet page.

USB -> F1 (fuse) -> U8 (current limiter) -> 5V -> U3 (3.3 V radio), U4 (3.3 V sensor, switched), U5 (lights) -> C44 (100 uF)
Up to revision 0.6 the limiter was set to 0.4 A and a 330 uF reservoir had to help; old() shows what that gave."""
from math import pi

RADIO_FULL, RADIO = 316, 251                        # mA at 3.3 V sending: 802.11g 19 dBm; 802.11ax 15.5 dBm. Firmware limit 15 dBm. ESP32-C6-MINI-1 p.27
RADIO_B = 382                                       # 802.11b 20.5 dBm p.27: switched off
RX, IDLE, REST = 82, 38, (17, 28)                    # receiving HT40 p.27; CPU running, radio asleep p.28; CPU idle, radio off p.28, with the clocks of the peripherals off .. on
SENSOR_PK, SENSOR_AVG = 205, 18                     # mA at 3.3 V, SCD4x v1.7 p.4
N, LED_CH, LED_IDLE = 21, 5.0, 0.5                  # SK6805-EC20 p.6; each colour is fully on or off, 1.0 kHz PWM, same page
LED_BUDGET = 50                                     # mA average, firmware limit, idle included
LED_LIMIT = (110, 130, 150)                         # mA, U5, TPS2553 with 210 k, p.7
IN_LIMIT = (908.3, 989.1, 1081.0)                   # mA, U8, TPS2553 with 26.1 k 1 %, p.21 Table 9-2
RON = 0.135                                         # ohm, TPS2553 p.6, hot
RFUSE = (0.04, 0.12)                                # ohm, 1206L150TH p.1, new .. an hour after soldering at most
FUSE_HOLD = (1.5, 1.34, 1.10)                       # A, at 20, 40 and 60 C, 1206L p.2
ETA = 0.88                                          # LMR54410 Fig. 6-2 p.8: 90-92 % at 8 V in; not shown for 5 V, so rounded down
PORT, VIN_MIN = 500, 4.0                            # mA of a USB 2.0 port; V that U3 is specified from, LMR54410 p.7
C5V = 17.8e-6                                       # 5 V rail: 22+2.2+0.1+1+0.1 uF nominal, 70 % left at 5 V (assumed)
CLED = 80e-6+8e-6                                   # C44 with -20 %; C14, C15 and the ring with half their value left (assumed)

def rail(vport, i=0.35): return vport - i*(RON+RFUSE[1])
def buck(i_ma, v): return i_ma*3.3/(ETA*v)

def simulate(vport, radio, frame, sensor=SENSOR_PK, lit=16, colours=2, i8=IN_LIMIT[0], i5=LED_LIMIT[2], cled=CLED, every=20e-3, T=45e-3, rf=RFUSE[1], cres=0.0):
    """5 V rail and the lights' supply with all lights pulsing in step, the radio sending for `frame` every `every` seconds. Lowest value of both.
    cres: a reservoir behind a diode, as revision 0.6 had it."""
    dt = 5e-7; pk = (lit*colours*LED_CH+N*LED_IDLE)*1e-3; duty = min(1, (LED_BUDGET-N*LED_IDLE)/(lit*colours*LED_CH)); idle = N*LED_IDLE*1e-3
    v = vr = vl = vport-0.1; t = 0; lo5 = lol = 9
    while t < T:
        led = pk if t % 1e-3 < duty*1e-3 else idle; r = radio if t % every < frame else RX
        il = min((v-vl)/RON, i5*1e-3); vl += dt*(il-led)/cled                                    # current may also flow back for some ms, TPS2553 p.15
        sw = min(i8*1e-3, max(0, (vport-v)/(RON+rf))); d = max(0, (vr-v-0.26)/0.4) if cres else 0; ch = (v-vr)/150 if cres and v > vr else 0
        v += dt*(sw+d-ch-il-r*1e-3*3.3/ETA/v-sensor*1e-3)/C5V
        if cres: vr += dt*(ch-d)/cres
        if v < 2.6: return 0.0, 0.0
        if t > 20e-3: lo5 = min(lo5, v); lol = min(lol, vl-0.035*max(0, led-il))
        t += dt
    return lo5, lol

def old(vport):
    """Revision 0.6: limiter 351 mA at least, fuse 0.29 ohm, reservoir 330 uF - 20 %, messages of 0.5 ms only."""
    return simulate(vport, RADIO, .5e-3, i8=351.2, i5=LED_LIMIT[0], rf=0.29, cres=264e-6, T=.44)[0]

if __name__ == "__main__":
    print(f"Radio supply {0.8*(1+69.8/22.1):.3f} V\n")
    print("-- What the light takes from the port (mA) --")
    print(f"{'state that may last (fuse at its worst, 0.12 ohm)':58s} {'4.75 V':>7s} {'4.50 V':>7s}")
    both = 0
    for name, r, s in (("sending without a break at 15 dBm, sensor resting", RADIO, SENSOR_AVG), ("sensor at its peak, radio listening", RX, SENSOR_PK), ("sending at 15 dBm and the sensor at its peak", RADIO, SENSOR_PK), ("the same at 19 dBm, which the firmware doesn't use", RADIO_FULL, SENSOR_PK)):
        t = [buck(r, rail(v)) + s + LED_BUDGET for v in (4.75, 4.5)]; print(f"{name:58s} {t[0]:7.0f} {t[1]:7.0f}")
        if r == RADIO and s == SENSOR_PK: both = t[1]
    print(f"U8 lets {IN_LIMIT[0]:.0f} to {IN_LIMIT[2]:.0f} mA through: {IN_LIMIT[0]-both:.0f} mA more than everything at once, so it never limits in normal use")
    print(f"A USB 2.0 port gives {PORT} mA once the computer has accepted the device; everything at once stays {PORT-both:.0f} mA below that")
    print(f"F1 holds {FUSE_HOLD[0]:.2f} A at 20 C, {FUSE_HOLD[1]:.2f} at 40 C, {FUSE_HOLD[2]:.2f} at 60 C: more than U8 ever lets through")

    print("\n-- Average at 5 V --")
    for label, r, led in (("night, dial off", IDLE, 0), ("5 green lights (green 255, blue 30 of 255)", IDLE, 10.5+5*LED_CH*285/255), ("always listening, light budget used up", RX, LED_BUDGET)):
        t = buck(r, 4.9)+SENSOR_AVG+led; print(f"{label:44s} {t:5.0f} mA {t*5:5.0f} mW")

    print("\n-- The lights pulse: every colour is fully on or off, 1000 times a second (SK6805-EC20 p.6) --")
    for lit, col, nm in ((6, 1, "900 ppm, 6 green"), (11, 2, "1400 ppm, 11 amber"), (16, 2, "1950 ppm, 16 amber"), (17, 1, "2000 ppm, 17 red"), (21, 1, "2400 ppm, 21 red")):
        pk = lit*col*LED_CH+N*LED_IDLE; d = min(1, (LED_BUDGET-N*LED_IDLE)/(lit*col*LED_CH)); a = min(LED_BUDGET, pk)
        w = "" if pk <= LED_LIMIT[0] else f"; lowest supply {simulate(4.5, RX, 0, SENSOR_AVG, lit, col, i5=LED_LIMIT[0], cled=9.9e-6)[1]:.1f} V without C44, {simulate(4.5, RX, 0, SENSOR_AVG, lit, col, i5=LED_LIMIT[0])[1]:.2f} V with it"
        print(f"{nm:22s} average {a:3.0f} mA, at one instant {pk:3.0f} mA if all pulse in step (on for {d:.0%}){w}")
    print("the lights need 3.5 V (p.6); U5 gives 110 mA at least. Port at 4.5 V, radio listening, sensor resting, everything else at its worst")
    print(f"with radio and sensor both busy as well: {simulate(4.5, RADIO, 1, i5=LED_LIMIT[0])[1]:.2f} V, port at 4.5 V")

    print(f"\n-- The 5 V rail with radio, sensor and lights at their peak together, without a break; U3 needs {VIN_MIN} V --")
    for v in (4.75, 4.5, 4.4):
        for dbm, r in (("15 dBm", RADIO), ("19 dBm", RADIO_FULL)):
            x = simulate(v, r, 1)[0]; print(f"port {v:.2f} V, {dbm}: {x:.2f} V, {x-VIN_MIN:.2f} V to spare")
    lo = VIN_MIN+0.001
    while simulate(lo, RADIO, 1, T=25e-3)[0] < VIN_MIN: lo += 0.01
    print(f"so the plug may sink to {lo:.2f} V before U3 leaves its range")
    print(f"revision 0.6, with messages of only 0.5 ms every 20 ms and its reservoir: {old(4.5):.2f} V with the port at 4.5 V")
    print(f"U4, the sensor's regulator, needs 3.6 V for full accuracy (TPS7A20 p.6): it has {simulate(4.5, RADIO, 1)[0]-3.6:.2f} V more at worst")

    print("\n-- Start-up --")
    q = lambda c, v: c*v
    print(f"before U8: {2*4.7+0.1+0.1:.1f} uF nominal (10 allowed, TPS2553 p.24 and USB 2.0 7.2.4.1)")
    lo, hi = C5V*5/1.1e-3, 25.4e-6*5/1.1e-3
    print(f"behind U8: {C5V*1e6:.0f} uF in 1.1 ms (p.6) = {lo*1000:.0f} mA, {hi*1000:.0f} mA if the capacitors keep their full value. Sensor (U4) and lights (U5) stay off until the firmware runs")
    buck_start = 0.5*44e-6*0.7*3.33**2/ETA/5/1.8e-3
    print(f"U3 then fills C4 and C16 in 1.8 ms (soft start, LMR54410 p.18): about {buck_start*1000:.0f} mA. Even if both fell together: {(lo+buck_start)*1000:.0f} to {(hi+buck_start)*1000:.0f} mA for a millisecond; above 100 mA that is {max(0, lo+buck_start-.1)*1.1e3*1000/1000:.0f} to {(hi+buck_start-.1)*1.1e3:.0f} uC; USB's yardstick is 50 uC (10 uF at 5 V)")
    c = 100+20*0.8+21*0.1; print(f"lights on: {c:.0f} uF through U5 at 110 mA: {c*5/110:.1f} ms; U5 reports a fault after 3 to 11 ms (p.7): the firmware ignores it for 20 ms")
    print(f"sensor on: 20 uF in 0.75 ms (TPS7A20 p.7) = {20*3.3/0.75:.0f} mA")

    print("\n-- Computer asleep: lights, sensor and radio off --")
    parts = {"U8 on (TPS2553 p.7)": (0.15,)*2, "U3 without load (LMR54410 p.5)": (0.12,)*2, "U4 and U5 off": (0,)*2, "module, waiting (p.28), through U3": [buck(x, 4.9) for x in REST], "U9 (APX803S p.3), through U3": (buck(0.015, 4.9),)*2, "USB pull-up of 1.5 k against 15 k": (0.2,)*2}
    print("; ".join(f"{k} {v[0]:.2f}" + (f" to {v[1]:.2f}" if v[1] != v[0] else "") for k, v in parts.items()))
    print("together {:.0f} to {:.0f} mA. USB's rules allow a device 2.5 mA then. The module could reach 0.6 mA in light sleep, but that takes it off the USB, and it wouldn't notice that the computer is awake again".format(*(sum(v[i] for v in parts.values()) for i in (0, 1))))

    print("\n-- Heat --")
    i = RADIO_FULL/1000; loss = 3.3*i*(1/ETA-1)
    print(f"U3 at {i*1000:.0f} mA: {loss*1000:.0f} mW, +{loss*80:.0f} C at 80 C/W, +{loss*173:.0f} C at 173 C/W (LMR54410 p.5); a linear regulator would burn {(5.5-3.3)*i*1000:.0f} mW")
    print(f"U4 average {(5.5-3.3)*SENSOR_AVG:.0f} mW = +{(5.5-3.3)*SENSOR_AVG*.187:.0f} C at 187 C/W (TPS7A20 p.6); at the sensor's peak {(5.5-3.3)*SENSOR_PK:.0f} mW = +{(5.5-3.3)*SENSOR_PK*.187:.0f} C if it lasted")
    print(f"U8 at 0.1 A, the average, {0.1**2*RON*1000:.0f} mW, at 0.47 A {0.47**2*RON*1000:.0f} mW; into a dead short {5.5*IN_LIMIT[2]/1000:.1f} W: shuts itself down at 135 C (p.7) and retries; F1 at 0.47 A {0.47**2*RFUSE[1]*1000:.0f} mW")
    print(f"Inductor: ripple {3.3*2.2/(5.5*10*1.1)*1000:.0f} mA, peak {RADIO_FULL+3.3*2.2/(5.5*10*1.1)*500:.0f} mA; saturates at 1950, limit of U3 1900")

    print("\n-- Brightness --")
    avail = LED_BUDGET - N*LED_IDLE; area = 2*pi*28.2*6*(260/360)*1e-6
    for c_, n, lo, hi in (("red, all 21", 21, 50, 100), ("green, 6", 6, 120, 240)):
        d = min(1, avail/(n*LED_CH)); cd = n*(lo+hi)/2*d/1000
        print(f"{c_}: {d:.0%} brightness, {cd:.2f} cd, about {cd/(area*n/21)*0.4:.0f} cd/m2 behind white plastic that passes 40 %")

    print("\n-- Plugging in: 5.5 V stepped onto a cable --")
    def plug(L, C1, Cd, Rd, R, V=5.5, dt=1e-9, T=60e-6):
        i = v = vd = pk = pr = e = 0.0
        for _ in range(int(T/dt)):
            i += dt*(V-R*i-v)/L; a = (v-vd)/Rd if Cd else 0.0; v += dt*(i-a)/C1
            if Cd: vd += dt*a/Cd; pr = max(pr, a*a*Rd); e += dt*a*a*Rd
            pk = max(pk, v)
        return pk, pr, e
    cd = 2*4.7e-6*0.55                                                                       # C5 and C6 keep about 55 % at 5.5 V (assumed; 25 V X5R 0603)
    for L, R in ((1e-6, .15), (2e-6, .15), (2e-6, .05)):
        a = plug(L, 7e-6, 0, 1, R)[0]; c = plug(L, 0.2e-6, cd, 1.0, R+RFUSE[0]); o = plug(L, 0.2e-6, cd/2, 1.0, R+RFUSE[0])[0]
        print(f"cable {L*1e6:.0f} uH {R:.2f} ohm: plain 10 uF ceramic {a:.1f} V; F1, R1, C5 and C6 {c[0]:.2f} V (U8 may see 7 V, p.5); with one of C5 and C6 missing {o:.2f} V; R1 takes {c[1]:.0f} W, {c[2]*1e6:.0f} uJ")
    print("R1 CRCW0805-HP: about 200 W for 10 us (Vishay 20043 p.5)")
