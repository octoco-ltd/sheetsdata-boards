#!/usr/bin/env python3
"""Power budget, the lights' current pulses, the reservoir, start-up, plugging in, sleep, heat and brightness. Plain Python.
Every constant names its source: part and datasheet page (see log.md and design-rules.md).

USB -> F1 (fuse) -> U8 (current limiter) -> 5V -> U3 (3.3 V radio), U4 (3.3 V sensor, switched), U5 (lights) -> C44 (100 uF)
                                            5V <- D22 <- C42 (330 uF reservoir, charged through R19)"""
from math import pi

RADIO_FULL, RADIO = 316, 251                        # mA at 3.3 V sending: 802.11g 19 dBm; 802.11ax 15.5 dBm. Firmware limit 15 dBm. ESP32-C6-MINI-1 p.27
RADIO_B = 382                                       # 802.11b 20.5 dBm p.27: switched off
RX, IDLE, LIGHTSLEEP = 82, 38, 0.18                 # receiving HT40 p.27; CPU running, radio asleep p.28; light sleep p.28
SENSOR_PK, SENSOR_AVG = 205, 18                     # mA at 3.3 V, SCD4x v1.7 p.4
N, LED_CH, LED_IDLE = 21, 5.0, 0.5                  # SK6805-EC20 p.6; each colour is fully on or off, 1.0 kHz PWM, same page
LED_BUDGET = 50                                     # mA average, firmware limit, idle included
LED_LIMIT = (110, 130, 150)                         # mA, U5, TPS2553 with 210 k, p.7
IN_LIMIT = (351.2, 396.7, 448.7)                    # mA, U8, TPS2553 with 66.5 k 1 %, p.21 Table 9-2
RON = 0.135                                         # ohm, TPS2553 p.6, hot
RFUSE = (0.09, 0.29)                                # ohm, 1206L075/16 p.1, new .. an hour after soldering at most
ETA = 0.88                                          # LMR54410 Fig. 6-2 p.8: 90-92 % at 8 V in; not shown for 5 V, so rounded down
PORT, UVLO = 500, 3.65                              # USB 2.0 port; U3 switches off here at the latest, it is specified from 4.0 V, LMR54410 p.4, p.5
SENSOR_LASTS = 5*18/205                             # s: longest the peak can last in every 5 s if it comes in one piece, from the 18 mA average. "Sustained current", SCD4x v1.7 p.4, footnote 11
C5V = 17.8e-6                                       # 5 V rail: 22+2.2+0.1+1+0.1 uF nominal, 70 % left at 5 V (assumed)
CRES, CLED = 264e-6, 80e-6+8e-6                     # C42 and C44 with -20 %; C14, C15 and the ring with half their value left (assumed)

def rail(vport, i=0.35): return vport - i*(RON+RFUSE[1])
def buck(i_ma, v): return i_ma*3.3/(ETA*v)

def simulate(vport, radio, frame, sensor=SENSOR_PK, lit=17, colours=2, i8=IN_LIMIT[0], i5=LED_LIMIT[0], cled=CLED, cres=CRES, every=20e-3, T=45e-3):
    """5 V rail and the lights' supply with all lights pulsing in step, the radio sending for `frame` every 20 ms. Returns both minima."""
    dt = 5e-7; pk = (lit*colours*LED_CH+N*LED_IDLE)*1e-3; duty = min(1, (LED_BUDGET-N*LED_IDLE)/(lit*colours*LED_CH)); idle = N*LED_IDLE*1e-3
    v = vr = vl = vport-0.1; t = 0; lo5 = lol = 9
    while t < T:
        led = pk if t % 1e-3 < duty*1e-3 else idle; r = radio if t % every < frame else RX
        il = min((v-vl)/RON, i5*1e-3); vl += dt*(il-led)/cled                                    # current may also flow back for some ms, TPS2553 p.15
        sw = min(i8*1e-3, max(0, (vport-v)/(RON+RFUSE[1]))); d = max(0, (vr-v-0.26)/0.4) if cres else 0; ch = (v-vr)/150 if cres and v > vr else 0
        v += dt*(sw+d-ch-il-r*1e-3*3.3/ETA/v-sensor*1e-3)/C5V
        if cres: vr += dt*(ch-d)/cres
        if v < 2.6: return 0.0, 0.0
        if t > 20e-3: lo5 = min(lo5, v); lol = min(lol, vl-0.035*max(0, led-il))
        t += dt
    return lo5, lol

if __name__ == "__main__":
    print(f"Radio supply {0.8*(1+69.8/22.1):.3f} V\n")
    print("-- What the port sees (mA) --")
    print(f"U8 never lets more than {IN_LIMIT[2]:.0f} mA through: {100*(1-IN_LIMIT[2]/PORT):.0f} % below the 500 mA of a USB 2.0 port. That holds for what lasts, not for the short peak at plugging in, which the capacitors before U8 cause")
    print(f"U8 always lets at least {IN_LIMIT[0]:.0f} mA through; what lasts must stay below that\n")
    print(f"{'state that may last (fuse at its worst, 0.29 ohm)':58s} {'4.75 V':>7s} {'4.50 V':>7s}")
    for name, r, s in (("sending without a break at 15 dBm, sensor resting", RADIO, SENSOR_AVG), ("sending without a break at 19 dBm (not allowed)", RADIO_FULL, SENSOR_AVG), ("sensor at its peak, radio listening", RX, SENSOR_PK)):
        t = [buck(r, rail(v)) + s + LED_BUDGET for v in (4.75, 4.5)]; print(f"{name:58s} {t[0]:7.0f} {t[1]:7.0f}")
    for name, r in (("both peaks at once: short, carried by the reservoir", RADIO),):
        t = [buck(r, rail(v)) + SENSOR_PK + LED_BUDGET for v in (4.75, 4.5)]; print(f"{name:58s} {t[0]:7.0f} {t[1]:7.0f}")

    print("\n-- Average at 5 V --")
    for label, r, led in (("night, dial off", IDLE, 0), ("5 green lights (green 255, blue 30 of 255)", IDLE, 10.5+5*LED_CH*285/255), ("always listening, light budget used up", RX, LED_BUDGET)):
        t = buck(r, 4.9)+SENSOR_AVG+led; print(f"{label:44s} {t:5.0f} mA {t*5:5.0f} mW")

    print("\n-- The lights pulse: every colour is fully on or off, 1000 times a second (SK6805-EC20 p.6) --")
    for lit, col, nm in ((6, 1, "900 ppm, 6 green"), (11, 2, "1400 ppm, 11 amber"), (16, 2, "1950 ppm, 16 amber"), (17, 1, "2000 ppm, 17 red"), (21, 1, "2400 ppm, 21 red")):
        pk = lit*col*LED_CH+N*LED_IDLE; d = min(1, (LED_BUDGET-N*LED_IDLE)/(lit*col*LED_CH)); a = min(LED_BUDGET, pk)
        w = "" if pk <= LED_LIMIT[0] else f"; lowest supply {simulate(4.5, RX, 0, SENSOR_AVG, lit, col, cled=9.9e-6)[1]:.1f} V without C44, {simulate(4.5, RX, 0, SENSOR_AVG, lit, col)[1]:.2f} V with it"
        print(f"{nm:22s} average {a:3.0f} mA, at one instant {pk:3.0f} mA if all pulse in step (on for {d:.0%}){w}")
    print("the lights need 3.5 V (p.6); U5 gives 110 mA at least. Port at 4.5 V, radio listening, sensor resting, everything else at its worst")
    print(f"with radio and sensor both busy the lights follow the 5 V rail down: {simulate(4.5, RADIO, .5e-3)[1]:.2f} V in a message of 0.5 ms, port at 4.5 V")

    print("\n-- Radio sending while the sensor is at its peak: lowest 5 V rail; U3 switches off at 3.65 V at the latest --")
    for v in (4.75, 4.5):
        for dbm, r in (("15 dBm", RADIO), ("19 dBm", RADIO_FULL)):
            print(f"port {v:.2f} V, {dbm}: " + ", ".join(f"{f:.1f} ms {'%.2f V' % x if (x := simulate(v, r, f*1e-3)[0]) else 'drops out'}" for f in (0.3, 0.5, 0.8, 1.0)))
    print(f"without reservoir, port 4.75 V, 15 dBm: " + ", ".join(f"{f:.1f} ms {'%.2f V' % x if (x := simulate(4.75, RADIO, f*1e-3, cres=0)[0]) else 'drops out'}" for f in (0.1, 0.3, 0.5)))
    print("our own messages (600 bytes) last 0.8 ms at 6 Mbit/s, 0.1 ms at 54 (without the preamble)")

    print(f"\n-- And if it isn't one short message? The sensor's peak can last {SENSOR_LASTS:.2f} s --")
    lo = simulate(4.5, RADIO, .5e-3, every=20e-3, T=.44)[0]; print(f"0.5 ms every 20 ms for 0.44 s, port 4.5 V: {lo:.2f} V, holds. This is the firmware's limit while the sensor measures")
    need = buck(RADIO, rail(4.5))+SENSOR_PK+LED_BUDGET; miss = need-IN_LIMIT[0]
    print(f"sending without a break needs {need:.0f} mA, {miss:.0f} mA more than U8 is sure to give. What hardware could do about it:")
    for nm, A, w in (("U8 set as high as USB allows, TPS2553 p.17", lambda R: (25230/R**1.016, 22980/R**.94), ""), ("a limiter sold as precise, TPS25200 p.16", lambda R: (97399/R**1.015-30, 96754/R**.985+30), "; its fixed error of 30 mA counts double down here")):
        R = 40
        while A(R*.99)[1] > PORT: R += .1
        print(f"  {nm}: {R:.0f} k, 500 mA at most, sure to give {A(R*1.01)[0]:.0f} mA, still {need-A(R*1.01)[0]:.0f} short{w}")
    print(f"  a larger reservoir: {miss:.0f} mA for {SENSOR_LASTS:.2f} s out of 0.5 V is {miss*SENSOR_LASTS/0.5:.0f} mF: a supercapacitor, no chip part")
    print(f"  a switching regulator for the sensor too: {buck(SENSOR_PK, rail(4.5)):.0f} instead of {SENSOR_PK} mA, still {need-SENSOR_PK+buck(SENSOR_PK, rail(4.5))-IN_LIMIT[0]:.0f} short, and its ripple beside a sensor that allows 30 mV")
    print("  so it is a rule for the firmware: pages leave in pieces of 0.5 ms at most, 25 ms apart; before it joins a network or opens the set-up it stops the sensor (0.5 s, SCD4x p.8) and starts it again afterwards")

    print("\n-- Start-up --")
    q = lambda c, v: c*v
    print(f"before U8: {2*2.2+0.1+0.1:.1f} uF nominal (10 allowed, TPS2553 p.24 and USB 2.0 7.2.4.1)")
    print(f"behind U8: {C5V*1e6:.0f} uF in 1.1 ms (p.6) = {C5V*5/1.1e-3*1000:.0f} mA; reservoir through 150 ohm {5/150*1000:.0f} mA falling, 50 ms. Sensor (U4) and lights (U5) stay off until the firmware runs")
    lo, hi = C5V*5/1.1e-3+5/150, 25.4e-6*5/1.1e-3+5/150; print(f"together, with U3 starting: about {lo*1000+5:.0f} mA, {hi*1000+5:.0f} mA if the capacitors keep their full value, for about 1 ms. Above 100 mA that is {(lo-.095)*1.1e3:.0f} to {(hi-.095)*1.1e3:.0f} uC; USB's yardstick is 50 uC (10 uF at 5 V)")
    print(f"if C42 ever fails as a short, R19 burns {5.5**2/150:.2f} W: 1206, 0.25 W")
    c = 100+20*0.8+21*0.1; print(f"lights on: {c:.0f} uF through U5 at 110 mA: {c*5/110:.1f} ms; U5 reports a fault after 3 to 11 ms (p.7): the firmware ignores it for 20 ms")
    print(f"sensor on: 20 uF in 0.75 ms (TPS7A20 p.7) = {20*3.3/0.75:.0f} mA")

    print("\n-- Computer asleep: lights, sensor and radio off --")
    parts = {"U8 on (TPS2553 p.7)": 0.15, "U3 without load (LMR54410 p.5)": 0.12, "U5 off": 0.001, "U4 off (TPS7A20 p.6)": 0.0002, "module, light sleep (p.28), through U3": buck(LIGHTSLEEP, 4.9), "U9 (APX803S p.3), through U3": buck(0.015, 4.9), "USB pull-up of 1.5 k against 15 k": 0.2, "C42 leaking (TPE p.4)": 0.21}
    print("; ".join(f"{k} {v:.2f}" for k, v in parts.items())); print(f"together about {sum(parts.values()):.1f} mA; USB allows 2.5 mA. Whether the module wakes up again from this is for the first board to show")

    print("\n-- Heat --")
    i = RADIO_FULL/1000; loss = 3.3*i*(1/ETA-1)
    print(f"U3 at {i*1000:.0f} mA: {loss*1000:.0f} mW, +{loss*80:.0f} C at 80 C/W, +{loss*173:.0f} C at 173 C/W (LMR54410 p.5); a linear regulator would burn {(5.5-3.3)*i*1000:.0f} mW")
    print(f"U4 average {(5.5-3.3)*SENSOR_AVG:.0f} mW = +{(5.5-3.3)*SENSOR_AVG*.187:.0f} C at 187 C/W (TPS7A20 p.6); at the sensor's peak {(5.5-3.3)*SENSOR_PK:.0f} mW = +{(5.5-3.3)*SENSOR_PK*.187:.0f} C if it lasted")
    print(f"U8 normally {0.33**2*RON*1000:.0f} mW; into a dead short {5.5*IN_LIMIT[2]/1000:.1f} W: shuts itself down at 135 C (p.7) and retries; F1 {0.33**2*RFUSE[1]*1000:.0f} mW")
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
    for L, R in ((1e-6, .15), (2e-6, .15), (2e-6, .05)):
        a = plug(L, 7e-6, 0, 1, R)[0]; b = plug(L, 0.2e-6, 3.1e-6, 1.0, R)[0]; c = plug(L, 0.2e-6, 3.1e-6, 1.0, R+RFUSE[0])
        print(f"cable {L*1e6:.0f} uH {R:.2f} ohm: plain 10 uF ceramic {a:.1f} V; R1 with C5, C6 {b:.1f} V; with the fuse too {c[0]:.1f} V (U8 may see 7 V, p.5); R1 takes {c[1]:.0f} W, {c[2]*1e6:.0f} uJ")
    print("R1 CRCW0805-HP: about 200 W for 10 us (Vishay 20043 p.5)")
