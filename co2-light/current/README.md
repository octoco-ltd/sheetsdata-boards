# The current through the ring of the CO2 light

`current.cpp` reads the files a factory gets for our CO2 light and works out how the current of its 21 lights
spreads through the copper, on the way there and back. The picture with the slider is made from what it writes:
https://sheetsdata.com/blog/claude-designs-a-co2-light

It is one file of plain C++20 without libraries, the same one as for our fan controller. The board is a design example
and hasn't been built yet, so nothing here is measured. AI can make mistakes: use it at your own risk (LICENSE.txt).

## Run it

You need a C and a C++20 compiler. Put two more files from the same page beside these: `co2-light-rev-0.6-gerbers.zip` and
`co2-light-rev-0.6-firmware.zip`. Then:

    unzip co2-light-rev-0.6-gerbers.zip -d gerbers
    unzip co2-light-rev-0.6-firmware.zip
    main=co2-light-rev-0.6-firmware/main
    cc -I $main -o lights lights.c $main/logic.c
    ./lights                          # what the firmware gives each light, for every step of the slider
    c++ -std=c++20 -O3 -ffp-contract=off -o current current.cpp
    ./current numbers  gerbers        # the checks and the results, about a minute
    ./current settings gerbers        # 1, 7 and 21 lights, each solved from the start
    ./current pack     gerbers out    # writes out/flow.bin, for the page

It uses four threads and up to 850 MB of memory.

## What it does

1. `lights.c` asks the firmware. It calls the firmware's own rules (`logic.c`) for every step from 400 to 2,400 ppm and prints
   the current of each light.
2. `current.cpp` reads the copper of all four layers with the names of its nets and pads, the holes, the print and the outline.
3. It lays each net on a grid, with cells of 0.05 mm for the supply and 0.1 mm for the ground. The walls of the vias and the legs
   of the USB plug join the layers.
4. For every light it solves the way there and the way back once, for 1 A.
5. In copper, twice the current gives twice the voltage everywhere, and two currents add up. So every step of the slider is a
   sum of those solutions, weighted by what the firmware gives each light. The page works out that sum, which is exact.

`pack` adds the four layers up and writes the fields in coarser cells, 0.1 or 0.2 mm for the supply and 0.4 mm for the ground. Every
cell still passes on exactly what it receives.

## What flows

| Net | Current enters at | and leaves at |
|---|---|---|
| VBUS_IN | the four 5 V contacts of the plug J1 | the fuse F1 |
| VBUS | F1 | U8, which limits the whole board |
| 5V | U8 | U5, which switches the lights |
| 5V_LED, the band around the dial | U5 | the 21 lights |
| GND | the 21 lights | the four ground contacts of J1 |

A light takes 5 mA for each colour that is fully on, and 0.5 mA even when it is dark (SK6805-EC20 datasheet, p. 6). So there is a little
current in the band next to dark lights too. A few steps, as `lights` gives them:

| CO2 | Lights | Each lit light | The whole ring |
|---|---|---|---|
| 400 ppm | 1 green | 6.1 mA | 16.1 mA |
| 1,000 ppm | 7 green | 6.1 mA | 49.6 mA |
| 1,100 ppm | 8 amber | 5.4 mA | 49.7 mA |
| 1,400 ppm | 11 amber | 4.1 mA | 49.8 mA |
| 2,400 ppm | 21 red | 2.4 mA | 49.6 mA |

From the eighth light on, the firmware makes all of them darker, so that the ring stays under 50 mA.

## How we checked it

**Against formulas.** A strip of 30 x 2 mm comes out right to 0.01 % along the grid and 1.0 % too high when it is turned by
30 or 45 degrees. A round plate with the current entering in the middle is right to 0.01 %.

**Against itself.** The current that crosses the border of a pin is the current we put in, to six digits. If you swap the pin where
the current enters with the pin where the voltage is read, nothing changes, as it should be. With 1, 7 and 21 lights the sums agree
with solving the whole board again, to the last digit shown here.

**Against a second solver.** It was written separately, in Python, and reads the KiCad board instead of the Gerber files. This is the
voltage lost in the band, from U5 to the first and to the last light:

| Lights on | To D1 | Second solver | To D21 | Second solver |
|---|---|---|---|---|
| 1 | 0.221 mV | 0.222 mV | 0.454 mV | 0.460 mV |
| 7 | 0.530 mV | 0.533 mV | 0.564 mV | 0.579 mV |
| 21 | 0.251 mV | 0.260 mV | 2.105 mV | 2.130 mV |

The second solver had cells of 0.05 mm here. With cells of 0.2 mm in a band of 0.5 mm its values were up to 13 % higher than ours. In
the ground both agree on how the current splits left and right around the sensor: for the six lights we compared, to half a percent
of the current.

## What is simplified

- The return leaves through the plug's four ground contacts only. Its metal shell is soldered to the same ground and would carry a part.
- Everything is an average. Each light really switches fully on and off a thousand times a second. For a moment they can draw 180 mA
  together, which comes out of the capacitor C44.
- Only the ring's own current is drawn. The radio and the sensor take about 47 mA more, by the design notes. The capacitors and the
  chip that passes on the data for the lights carry nothing here.
- Copper is 35 um thick outside and 15.2 um inside, at 20 degrees C. The wall of a via is 18 um thick.
- A part is a pad where current enters or leaves evenly. The faint lines through F1, U8 and U5 and the wires at the plug are drawn,
  not solved.
- The four layers are drawn as one. The 5 V between U8 and U5 runs on the third layer, under the ground that you see on top.
- The current is drawn 40 times as strong as in our picture of the fan controller, or the board would look dark.

## Another board

Section 3 of the program says which pin carries what, and where to draw the wires. For another board made in KiCad, write another
function there. It can have any number of layers.
