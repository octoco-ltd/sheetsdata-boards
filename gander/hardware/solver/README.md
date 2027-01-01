# What the copper of this board does

These are questions to two solvers, and their answers. Both solvers are open:
[board-solvers](https://github.com/octoco-ltd/board-solvers). `dc` works out steady currents and voltages in the
copper of a board. `ac` works out how hard the copper makes it for a fast current to go round. Both read the board from
`Gander.kicad_pcb`. The answers are calculated, not measured.

```sh
dc ../Gander.kicad_pcb battery.txt
ac ../Gander.kicad_pcb boost-loop.txt --certain 5 --cell 1
```

## Supplies

Every file also holds the limits that the board has to keep. `dc` ends with an error when one is missed.

| Question | What it asks | Answer | Limit |
|---|---|---|---|
| [battery.txt](battery.txt) | Battery down to 6.2 V, siren, detectors and radios all on | The siren gets 11.65 V, the detectors 11.93 V. With every tolerance against them 11.18 V and 11.46 V. 6.06 V is left at SYS | 11 V, 11 V and 5.8 V |
| [adapter.txt](adapter.txt) | A weak adapter with 11.4 V, and 1.6 A out of it | 10.90 V at the charger | 10.7 V |
| [usb.txt](usb.txt) | USB-C with 14.25 V and 1.45 A, or 4.75 V and 1.85 A | 14.11 V or 4.57 V at the charger | 4.4 V |
| [logic.txt](logic.txt) | Wi-Fi and LoRa sending at once, which the firmware avoids | 3.29 V at both, 3.15 V with every tolerance against them | 3.1 V |

The copper itself loses 0.24 W in the first case, with 4.1 A out of the battery. In the other cases it is below 0.1 W.

No copper carries more than 100 A/mm², except in three short places. They are the lands of the charger and of the boost
converter: two big currents have to come out of small pads there. Copper that short hands its heat to the wider copper
beside it. The narrowest place gets 0.4 °C warmer than its surroundings at most.

## Switching loops

Three converters switch large currents in a few billionths of a second. The smaller the loop through the nearest
capacitors, the smaller the voltage spikes and the less radio noise. These answers are for 30 MHz.

| Question | Loop | Answer |
|---|---|---|
| [boost-loop.txt](boost-loop.txt) | Output of the 12 V converter, U7 | 0.34 ± 0.05 nH |
| [charger-input-loop.txt](charger-input-loop.txt) | Input side of the charger, U5 | 0.52 ± 0.06 nH |
| [charger-output-loop.txt](charger-output-loop.txt) | Output side of the charger, U5 | 0.52 ± 0.06 nH |

Five amperes that switch in five billionths of a second make 0.3 to 0.5 V of spike over such a loop. The parts stand
that with a large margin. The inside of the chips isn't in these numbers.
