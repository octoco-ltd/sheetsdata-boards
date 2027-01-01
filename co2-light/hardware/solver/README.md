# What the field solvers say about the copper

Two solvers read `air-dial.kicad_pcb` and work out how the current really spreads: [`dc` and `ac`](https://github.com/octoco-ltd/board-solvers). The `.txt` files here are the questions, the numbers below the short answers, calculated for revision 0.7.

## supply.txt: from the plug to every chip (`dc`)

The port at its lowest, 4.5 V. Fuse and limiter at their worst, copper at 60 °C. Radio, sensor and lights all busy.

| | Calculated | Needed |
|---|---|---|
| the radio's converter, U3 | 4.348 V | 4.0 V |
| the sensor's regulator, U4 | 4.349 V | 3.6 V |
| the radio module | 3.296 V | 3.25 V |
| the sensor | 3.293 V | 3.28 V |
| the last light, D21 | 4.322 V | 3.5 V |

All limits kept. Only 6 mV of it is lost in the copper, the rest in the fuse and the limiter. The solver showed the densest current between the plug and the fuse, so those tracks became wider, 0.8 mm instead of 0.6.

## ring.txt: the 21 lights at every CO2 level (`dc`)

21 steps from 400 to 2400 ppm, each light with the current that the firmware gives it. On the way from U5 and back 2.1 mV are lost at most, at the last light when all 21 are on. Nobody can see that; the ring needs no more copper.

## loop.txt: where the radio's converter switches (`ac`)

The current that U3 takes in pulses should find a short way out of C2 and C1 and back.

| | 0.6 | 0.7 |
|---|---|---|
| inductance at 46 MHz, capacitors included | 0.76 nH | 0.66 nH |
| at 100 MHz | 0.79 nH | 0.69 nH |

Checked by hand with the microstrip formula, 0.21 mm above ground: 1.05 nH if the current kept to 0.5 mm wide tracks all the way, 0.69 nH if it spreads to 1.2 mm, as wide as the pads. The solver lies at the lower end of that, as it should with copper areas.

## radio.txt: the 3.3 V when the radio starts to send (`ac`)

| Frequency | What the module sees | of that, resistance |
|---|---|---|
| 100 kHz | 46 mΩ | 7.7 mΩ |
| 1.1 MHz | 10.5 mΩ | 7.5 mΩ |
| 5 MHz | 57 mΩ | 11.6 mΩ |
| 35 MHz | 245 mΩ | 18 mΩ |

At low frequencies the capacitors decide, at high ones the inductance, about 1 to 2 nH. A step of 170 mA within a microsecond costs about 4 mV at once. Then the capacitors give way until the converter follows, by some 15 to 50 mV. The supply is at least 3.24 V, and the module needs 3.0 V.

## What is simplified

The capacitors have assumed values at their voltage, written beside each line. Parts are joined evenly over their pads. The solvers know nothing of the converter's own control. Both are still young; that's why the formula is there.
