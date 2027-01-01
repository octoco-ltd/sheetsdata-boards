# Questions to the solvers

Fern's supply paths, asked again for revision C. Everything here is calculated.

| File | What it asks | Answer |
|---|---|---|
| [supply.txt](supply.txt) | Direct current in the copper: while the radio sends at the lowest battery voltage, while the probe is read, and while Fern charges. Run `build/dc Fern.kicad_pcb supply.txt --why U1.1 --against U1.19` from the open [board solvers](https://github.com/octoco-ltd/board-solvers). | [supply-answer.txt](supply-answer.txt): every limit is kept. The module gets 3.26 V and needs 3.0 V. The probe gets 3.45 V and needs 3.3 V. |
| [reverse.cir](reverse.cir) | A pack plugged in the wrong way round on USB power, in ngspice | The battery's rail stays above 0 V, and after the first pulse less than 0.1 mA flows. We ran it with 48 combinations of wire length, resistance, capacitors and transistor values. |
| [limiter.cir](limiter.cir) | The soil probe starts, is shorted and recovers, in ngspice | 37 mA into the short, without swinging. The probe starts within 3 ms. |

When the radio starts to send, the current rises by about 250 mA within a few microseconds. The capacitors give it
first. The open solver for alternating current gives 0.05 ohms at 100 kHz and 0.03 ohms at 1 MHz between the module's
supply pins, and a hand calculation agrees with that, so the voltage there moves by about 0.01 V. Then the regulator
follows. Its datasheet shows a dip of 0.1 V from 10 to 300 mA with 4.7 µF beside it, and here it has 44 µF.
