# The current through a real board, at any setting

SheetsData's own solver worked out how the current spreads through the copper of our 24 V fan controller, from the
files a factory gets for it. The picture with the two sliders shows what it found:
https://sheetsdata.com/blog/astra-designs-a-fan-controller

Every position of the sliders shows the exact result for that setting, not a blend of nearby ones: in copper, currents
simply add up. The board is a design example and hasn't been built yet, so nothing here is measured. AI can make
mistakes: use these results at your own risk ([LICENSE.txt](../../LICENSE.txt)).

## What flows

The board gets 24 V. The regulator makes the 5 V from it. Its switch is on 0.259 of the time (5.85 / 22.6, from the
design notes), so on average it draws 0.259 times the current it gives at 5 V. The board draws the fan's current plus
that.

| Net | Current enters at | and leaves at |
|---|---|---|
| RAW, FUSED | J1 and F1, all of it | F1 and D1 |
| BUS | D1 | J3 (the fan) and U1 (the regulator) |
| FAN- | J3 | Q1 |
| SW | U1 and D2, which take turns | L1 |
| 5V | L1 | J2 |
| GND | Q1 and J2 | D2 and J1 |

## The three numbers on the page

| | At 1.5 A for the fan and 2 A at 5 V |
|---|---|
| Current into the board | 2.02 A |
| Voltage lost in the copper on the way to the fan and back | 34.4 mV |
| Heat in all copper | 0.096 W |

The voltage and the heat are averages over time. The heat is worked out for each position of the switch and weighted by
the time in it: U1 and D2 take turns carrying all of the coil's current, and heat grows with the square of the current.
From the average current alone it would come out 5 % too low.

## At five settings

| Fan | 5 V | Voltage lost on the way to the fan and back | Heat in all copper |
|---|---|---|---|
| 1.5 A | 2.0 A | 34.4 mV | 95.9 mW |
| 0 A | 2.0 A | 3.4 mV | 39.2 mW |
| 3.0 A | 3.0 A | 67.0 mV | 304.7 mW |
| 0.7 A | 0.4 A | 15.1 mV | 12.6 mW |
| 3.0 A | 0 A | 61.8 mV | 185.5 mW |

The current of the 5 V output uses part of the fan's copper, so 3.4 mV are still lost there when the fan is at 0 A.

## How we checked it

**Against formulas.** A strip of 30 x 2 mm comes out right to 0.01 %, and 1.0 % too high when it is turned by 30 or 45
degrees. A round plate with the current entering in the middle is right to 0.01 %.

**Against itself.** No current gets lost: what enters at a pin crosses its edge in full, to six digits. Swapping the
pin where the current enters with the pin where the voltage is read changes nothing, as it should be. At the five
settings above, working the whole board out again from the start gives the same numbers as the page works out, to
five digits.

**Against a second solver.** It was written separately and reads the KiCad board instead of the files a factory gets.
At 1.5 A and 2 A, and with the fan off, its voltage losses agree with ours within 2 % on every net.

## What is simplified

- Each side is a sheet of copper of one thickness, 35 um. There is no solder or plating on top of the tracks.
- Copper stays at 20 degrees C. At 60 degrees the losses would be about 16 % higher.
- Current enters and leaves each part evenly over its pads. The faint lines through F1, D1, U1, D2, L1 and Q1 and the
  wires at the terminals are only drawn, not calculated. The four turns in L1 are the symbol of a coil, not its winding.
- The coil's ripple is left out. At 1.5 A and 2 A it would add less than 1 mW of heat.
- While U1's switch is on, the supply's steady current covers only part of what U1 draws. C1 and C2, the two large
  capacitors at its input, give the rest, half each, and fill up again between the pulses.
- The few milliamperes of the lights, the thermostat and the regulator itself are left out, so the page says 0 A when both
  sliders are at 0.
- A soldered hole counts as filled with its leg and solder, which conduct about a quarter as well as copper. A via has a
  copper wall of 18 um.
- The design allows 1.5 A for the fan and 2 A at 5 V, and only 1 A at 5 V in the closed case. The sliders go
  further, to 3 A, to show what would happen in the copper.
