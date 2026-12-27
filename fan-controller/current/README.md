# The current through a real board, at any setting

`current.cpp` reads the files a factory gets for our 24 V fan controller and works out how the current
spreads through its copper. The picture with the two sliders is made from what it writes:
https://sheetsdata.com/blog/astra-designs-a-fan-controller

It is one file of plain C++20 without libraries. The board is a design example and hasn't been built yet,
so nothing here is measured. AI can make mistakes: use it at your own risk (LICENSE.txt).

## Run it

You need a C++20 compiler and the board's Gerber files, unpacked into a folder (`fan-controller-rev-b-gerbers.zip`,
on the same page).

    c++ -std=c++20 -O3 -ffp-contract=off -o current current.cpp
    ./current numbers  gerbers        # the checks and the results, about a minute
    ./current settings gerbers        # five settings of the sliders, each solved from the start
    ./current pack     gerbers out    # writes out/flow.bin and out/facts.json, for the page

It uses four threads and up to 1 GB of memory.

## What it does

1. It reads the copper of both sides with the names of its nets and pads, the holes, the print and the outline.
2. It lays each net on a grid with cells of 0.05 mm. Plated holes and soldered legs join the two sides.
3. For every pin that carries current it solves the net once: 1 A in at that pin, 1 A out at another one.
4. In copper, twice the current gives twice the voltage everywhere, and two currents add up. So any setting of the
   fan and the 5 V output is a sum of those solutions. The page works out that sum, which is exact.

`pack` writes the fields in coarser cells, 0.1 mm for the supply and 0.2 mm for the ground. The current through each side
of a cell is the sum of what flows there on the fine grid, rounded in such a way that every cell still passes on
exactly what it receives.

## What flows

The board gets 24 V. The regulator is taken at its averages, with the duty from the design notes:
D = 5.85 / 22.6 = 0.259. So the board draws the fan's current plus 0.259 times the current at 5 V.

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

The voltage is an average. Heat goes with the square of the current, and U1 and D2 take turns carrying all of the
coil's current, so the heat is solved for both positions of the switch, with C1 and C2 filling in half each. From the
averages alone it would come out 5 % too low.

## How we checked it

**Against formulas.** A strip of 30 x 2 mm comes out right to 0.01 % along the grid and 1.0 % too high when it is turned by
30 or 45 degrees. A round plate with the current entering in the middle is right to 0.01 %.

**Against itself.** The current that crosses the border of a pin is the current we put in, to six digits. If you swap the pin where
the current enters with the pin where the voltage is read, nothing changes, as it should be. At five settings
of the sliders the sums agree with solving the whole board again:

| Fan | 5 V | Lost, summed | Solved again | Heat, summed | Solved again |
|---|---|---|---|---|---|
| 1.5 A | 2.0 A | 34.3596 mV | 34.3596 mV | 95.917 mW | 95.917 mW |
| 0 A | 2.0 A | 3.4380 mV | 3.4380 mV | 39.220 mW | 39.220 mW |
| 3.0 A | 3.0 A | 67.0002 mV | 67.0002 mV | 304.718 mW | 304.718 mW |
| 0.7 A | 0.4 A | 15.1177 mV | 15.1177 mV | 12.633 mW | 12.633 mW |
| 3.0 A | 0 A | 61.8432 mV | 61.8432 mV | 185.529 mW | 185.529 mW |

**Against a second solver.** It was written separately, in Python, and reads the KiCad board instead of the Gerber files. At
1.5 A and 2 A, and with the fan off, its voltage drops agree with these within 2 % on every net.

The current of the 5 V output uses part of the fan's copper, so 3.4 mV are still lost there when the fan is at 0 A.

## What is simplified

- Each side is a sheet of copper of one thickness, 35 um. There is no solder or plating on top of the tracks.
- Copper stays at 20 degrees C. At 60 degrees the losses would be about 16 % higher.
- A part is a pad where current enters or leaves evenly. The faint lines through F1, D1, U1, D2, L1 and Q1 and the wires at
  the terminals are drawn, not solved. The four turns in L1 are the symbol of a coil, not its winding.
- The coil's ripple is left out. At 1.5 A and 2 A it would add less than 1 mW of heat.
- The few milliamperes of the lights, the thermostat and the regulator itself are left out, so the page says 0 A when both
  sliders are at 0.
- A soldered hole is filled with its leg and solder, at 1.5e7 S/m. A via has a wall of 18 um.
- The design allows 1.5 A for the fan and 2 A at 5 V, and only 1 A at 5 V in the closed case. The sliders go
  further, to 3 A, to show what would happen in the copper.

## Another board

Section 3 of the program says which pin carries what, and where to draw the wires. It has our CO2 light too, a board with four
layers. For another board made in KiCad, write another function there. It can have any number of layers.
