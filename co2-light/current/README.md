# The current through the ring of the CO2 light

SheetsData's own solver worked out how the current of the 21 lights of our CO2 light spreads through its copper, on
the way there and back, from the files a factory gets for the board. The picture with the slider shows what it found:
https://sheetsdata.com/blog/claude-designs-a-co2-light

It is the same solver as for our fan controller. Every step of the slider shows the exact result for that step, not a
blend of nearby ones: in copper, currents simply add up. The board is a design example and hasn't been built yet. AI can
make mistakes: use these results at your own risk ([LICENSE.txt](../../LICENSE.txt)).

These results are for the copper of revision 0.6. Revision 0.7 has the same ring; what its copper does at every step is in
[hardware/solver/](../hardware/solver).

## What flows

| Net | Current enters at | and leaves at |
|---|---|---|
| VBUS_IN | the four 5 V contacts of the plug J1 | the fuse F1 |
| VBUS | F1 | U8, which limits the whole board |
| 5V | U8 | U5, which switches the lights |
| 5V_LED, the band around the dial | U5 | the 21 lights |
| GND | the 21 lights | the four ground contacts of J1 |

A light takes 5 mA for each colour that is fully on, and 0.5 mA even when it is dark (SK6805-EC20 datasheet, p. 6). So
there is a little current in the band next to dark lights too. The firmware's own rules
([firmware/main/logic.c](../firmware/main/logic.c)) say how much current each light gets at every step of the slider,
from 400 to 2,400 ppm. A few of them:

| CO2 | Lights | Each lit light | The whole ring |
|---|---|---|---|
| 400 ppm | 1 green | 6.1 mA | 16.1 mA |
| 1,000 ppm | 7 green | 6.1 mA | 49.6 mA |
| 1,100 ppm | 8 amber | 5.4 mA | 49.7 mA |
| 1,400 ppm | 11 amber | 4.1 mA | 49.8 mA |
| 2,400 ppm | 21 red | 2.4 mA | 49.6 mA |

From the eighth light on, the firmware makes all of them darker, so that the ring stays under 50 mA.

## How we checked it

**Against formulas.** A strip of 30 x 2 mm comes out right to 0.01 %, and 1.0 % too high when it is turned by 30 or 45
degrees. A round plate with the current entering in the middle is right to 0.01 %.

**Against itself.** No current gets lost: what enters at a pin crosses its edge in full, to six digits. Swapping the
pin where the current enters with the pin where the voltage is read changes nothing, as it should be. With 1, 7 and 21
lights on, working the whole board out again from the start gives the same result as the page, to the last digit
shown here.

**Against a second solver.** It was written separately and reads the KiCad board instead of the files a factory gets.
This is the voltage lost in the band, from U5 to the first and to the last light:

| Lights on | To D1 | Second solver | To D21 | Second solver |
|---|---|---|---|---|
| 1 | 0.221 mV | 0.222 mV | 0.454 mV | 0.460 mV |
| 7 | 0.530 mV | 0.533 mV | 0.564 mV | 0.579 mV |
| 21 | 0.251 mV | 0.260 mV | 2.105 mV | 2.130 mV |

The band is only 0.5 mm wide, so the second solver needed fine detail there: in coarser detail its values were up to
13 % higher than ours. In the ground both agree on how the current splits left and right around the sensor: for the six
lights we compared, to half a percent of the current.

## What is simplified

- The return leaves through the plug's four ground contacts only. Its metal shell is soldered to the same ground and would carry a part.
- Everything is an average. Each light really switches fully on and off a thousand times a second. For a moment they can draw 180 mA
  together, which comes out of the capacitor C44.
- Only the ring's own current is drawn. The radio and the sensor take about 47 mA more, by the design notes. The capacitors and the
  chip that passes on the data for the lights carry nothing here.
- Copper is 35 um thick outside and 15.2 um inside, at 20 degrees C. The wall of a via is 18 um thick.
- Current enters and leaves each part evenly over its pads. The faint lines through F1, U8 and U5 and the wires at the plug are only
  drawn, not calculated.
- The four layers are drawn as one. The 5 V between U8 and U5 runs on the third layer, under the ground that you see on top.
- The current is drawn 40 times as strong as in our picture of the fan controller, or the board would look dark.
