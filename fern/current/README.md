# The current through Fern, awake and asleep

`current.cpp` reads the files a factory gets for Fern, our plant monitor, and works out how the current of its battery
spreads through the copper, on the way there and back, while Fern is awake and while it sleeps. The picture with the
button is made from what it writes: https://sheetsdata.com/blog/astra-designs-a-plant-monitor

It is one file of plain C++20 without libraries, the same one as for our fan controller and our CO2 light. The board is a
design example and hasn't been built yet, so nothing here is measured. AI can make mistakes: use it at your own risk
(LICENSE.txt).

## Run it

You need a C++20 compiler and the board's Gerber files (`fern-rev-b-gerbers.zip`, on the same page).

    unzip fern-rev-b-gerbers.zip -d gerbers
    c++ -std=c++20 -O3 -ffp-contract=off -o current current.cpp
    ./current numbers  gerbers        # the checks and the results, one or two minutes
    ./current settings gerbers        # awake and asleep, each solved from the start
    ./current pack     gerbers out    # writes out/flow.bin, for the page

It uses four threads and up to 1 GB of memory.

## What it does

1. It reads the copper of both sides with the names of its nets and pads, the holes, the print and the outline.
2. It lays each net on a grid with cells of 0.05 mm. The walls of the vias and the legs of the USB plug join the two sides.
3. For every pin that carries current it solves the net once: 1 A in at that pin, 1 A out at another one.
4. In copper, twice the current gives twice the voltage everywhere, and two currents add up. So Fern awake and Fern
   asleep are two sums of those solutions, and the page only makes them stronger or weaker.

`pack` adds both sides of the board up and writes the fields in coarser cells, 0.1 mm for the supply and 0.3 mm for the
ground. Every cell still passes on exactly what it receives. The page has the same `flow.bin`, compressed with gzip.

## What flows

One report, as the design notes estimate it. This is what plays on the page, in real time:

| Fern | Seconds | Current | Out of the battery |
|---|---|---|---|
| starts and reads its sensors | 0.80 | 35 mA | 28 mA·s |
| is on the Wi-Fi | 1.25 | 100 mA | 125 mA·s |
| sends, in short bursts | 0.10 | 345 mA | 34.5 mA·s |
| flashes its light once | 0.05 | 30 mA | 1.5 mA·s |
| **awake, together** | **2.20** | | **189 mA·s** |
| sleeps | the rest of 15 minutes | 0.06 mA | 54 mA·s |

So one report costs as much as 189 / 0.06 = 3,150 seconds of sleep, which is 52 minutes. With 700 mAh to spend, the
battery lasts 700 / (24 x (0.06 + 189 / seconds between two reports)) days. The 15 minutes are fixed in the firmware. The
other rows show what another interval would do to the battery:

| A report every | The battery lasts | Of it spent asleep |
|---|---|---|
| 1 minute | 9 days | 2 % |
| 5 minutes | 42 days | 9 % |
| 15 minutes | 108 days | 22 % |
| 30 minutes | 177 days | 36 % |
| 60 minutes | 259 days | 53 % |

Asleep, the current goes many small ways (uA, from the design notes at 4.2 V):

| Way | Current |
|---|---|
| R17 and Q2, which let the battery in only the right way round | 8.9 |
| R18, which switches Q2 | 4.2 |
| R15 and R16, which halve the battery's voltage for measuring | 2.1 |
| the radio module | 5 |
| the regulator U3 for itself | 4.1 |
| the charger U2 | 2 |
| the diode D3 | 2 |
| the sensors for air and light | 1.5 |
| **together** | **29.8** |

## How we checked it

**Against formulas.** A strip of 30 x 2 mm comes out right to 0.01 % along the grid and 1.0 % too high when it is turned by
30 or 45 degrees. A round plate with the current entering in the middle is right to 0.01 %.

**Against itself.** The current that crosses the border of a pin is the current we put in, to six digits. If you swap the pin where
the current enters with the pin where the voltage is read, nothing changes, as it should be. The sums agree with solving
the whole board again, to the last digit shown here.

**Against a second solver.** It was written separately, in Python, reads the KiCad board instead of the Gerber files, and
has triangles that follow the edge of the copper instead of a grid. This is the voltage lost in the copper at 345 mA:

| Way | This program | Second solver | Apart |
|---|---|---|---|
| RAW, from the battery's plug to Q1 | 1.239 mV | 1.214 mV | 2.0 % |
| BAT, from Q1 to the regulator | 8.240 mV | 8.100 mV | 1.7 % |
| 3.3 V, from the regulator to the module | 9.276 mV | 9.066 mV | 2.3 % |
| ground, from the module to the plug | 1.002 mV | 1.002 mV | 0.0 % |

On the tracks ours are a little high because the edge of a slanted track is a staircase on a grid.

## What is simplified

- The seconds and the currents awake are the design's assumptions. A real Wi-Fi can take longer.
- When the bursts come is made up. Only their sum, 0.10 seconds, is in the design notes. We show two.
- Awake, all current is drawn into the radio module. In truth a little of it goes to the sensors, the soil probe and the light.
  300 of the 345 mA leave the module through the large pad underneath it and 45 mA through its ground pin. That split is a guess.
- The design counts 60 uA asleep. 30 of them are a reserve for the battery, the flash and leakage. They have no place on the
  board, so the picture shows the other 30.
- Fern asleep is drawn 5,000 times as strong as Fern awake, and everything 8 times as strong as in our picture of the fan
  controller, or the board would look dark.
- Copper is 35 um thick, at 20 degrees C. The wall of a via is 18 um thick.
- A part is a pad where current enters or leaves evenly. The faint lines through the parts and the wires of the battery are
  drawn, not solved. The two sides of the board are drawn as one.

## Another board

Section 3 of the program says which pin carries what, and where to draw the wires. For another board made in KiCad, write another
function there. It can have any number of layers.
