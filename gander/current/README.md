# How a current finds its way back through a real circuit board

SheetsData's own solver worked out where the current of one wire on Gander, our alarm controller, comes back through
the board, from the files a factory gets for it. The picture with the slider shows what it found:
https://sheetsdata.com/blog/astra-designs-an-alarm-controller

The wire carries the 4 MHz clock from the processor to the LoRa module. All its current has to come back through the
ground copper. A slow current spreads over the whole board, because that way has the least resistance. A fast one stays
under the wire, because that way makes the smallest loop. The change begins at a few kilohertz, much earlier than many
people expect.

The numbers and checks below are those of revision A. The picture on the website shows revision B, where the wire takes
the same way. There 13.4% comes back within 2 mm of the wire at 1 kHz, 45.0% at 23 kHz, 84.9% at 100 kHz and 97.8% at
4 MHz. The resistance of the way back goes from 1.6 mΩ at 1 kHz to 65 mΩ at 4 MHz.

The board is a design example and hasn't been built yet. AI can make mistakes: use these results at your own risk
([LICENSE.txt](../../LICENSE.txt)).

## What comes out

| Frequency | Comes back within 2 mm of the wire | Resistance of the way back |
|---|---|---|
| Steady current | 12.2% | 1.5 mΩ |
| 1 kHz | 12.5% | 1.5 mΩ |
| 2.7 kHz, the buzzer | 14.1% | 1.6 mΩ |
| 10 kHz | 26.3% | 2.5 mΩ |
| 20 kHz | 41.2% | 3.8 mΩ |
| 100 kHz, the I2C bus | 84.6% | 11.6 mΩ |
| 750 kHz, the charger | 97.7% | 41 mΩ |
| 4 MHz, this clock | 97.8% | 66 mΩ |

The buzzer, the I2C bus and the charger are other things on the board. Their names only say how fast a frequency is: the
wire itself always runs at 4 MHz.

The share is the mean over all cuts across the board from x = 66 to 78 mm, where the wire runs straight along the upper
edge. At a single cut it is up to 11 points more or less. Near the processor, where the wire
runs on the third layer, less of it stays within 2 mm: about three quarters at 4 MHz. The resistance is the heat of all currents in the ground, for
a current of 1 A in the wire. At 4 MHz it is 45 times what it is for a steady current.

## What the picture shows

With an alternating current, the current in the ground isn't in step with the wire's everywhere. So each current has two
parts: what flows at the moment the wire's current is at its peak, and what flows a quarter of a period later, when the
wire's is zero. **The picture and the share within 2 mm show the first part only**, for the ground of the first, second
and fourth layer added up. In every cut across the board the first part adds up to the wire's whole current, and the
second to nothing: it flows out on one side and back on the other. It isn't small. Between 10 kHz and 1 MHz it is about
half to three quarters as strong as the first where we look, and at 4 MHz a fifth. The resistance counts both parts,
because both make heat.

The numbers beside the picture are worked out for each of the 41 steps of the slider. The picture itself is worked out
for every other step, and in between it shows the average of its two neighbours, which puts its share at most 0.5
points off the number beside it. The current is drawn as 3 A, or the board would look dark, and the wire is drawn
0.6 mm wide instead of 0.12.

## How we checked it

**Against a formula.** For a long straight wire over a plain sheet of copper, the way the current spreads can be
calculated by hand. Our solver against the formula:

| Frequency | Within 2 mm | Formula | Resistance of 20 mm | Formula |
|---|---|---|---|---|
| 20 kHz | 12.7% | 12.6% | 0.727 mΩ | 0.724 mΩ |
| 100 kHz | 46.9% | 46.9% | 2.972 mΩ | 2.980 mΩ |
| 1 MHz | 92.1% | 92.0% | 11.450 mΩ | 11.526 mΩ |

**Worked out in finer detail.** The share changes by at most 1 point: 11.7% for a steady current, 40.3% at 20 kHz,
84.9% at 100 kHz and 98.0% at 4 MHz. The resistance changes by at most 1.7% up to 100 kHz, and at 4 MHz it goes from 66
to 69 mΩ. Coarser detail is not enough for this board: there the share at 20 kHz comes out at 34.7%.

**Against other solvers.** There are four, each written separately, and they read the KiCad board instead of the files
a factory gets. The first takes the whole board and looks at the single cut at x = 72 mm. The second does the same for
a steady current only. The third treats the stretch from x = 60 to 95 mm as an endless straight wire. The fourth was
written last, with none of our solver's code: the whole board, and the mean over the same cuts as ours.

| Within 2 mm | Steady | 10 kHz | 20 kHz | 100 kHz | 4 MHz |
|---|---|---|---|---|---|
| Our solver | 12.2% | 26.3% | 41.2% | 84.6% | 97.8% |
| First: whole board, at x = 72 mm | 11.5% | 25% | 40% | 84% | 98% |
| Second: steady current only, at x = 72 mm | 11.5% | | | | |
| Third: endless wire | | 24% | 41% | 87% | 97% |
| Fourth: whole board, the same cuts as ours | 12.2% | 26.5% | 41.6% | 84.9% | 97.9% |

The fourth also finds nearly the same resistance: 1.41 mΩ for a steady current, 11.6 at 100 kHz and 64.4 at 4 MHz, where
we have 1.46, 11.6 and 65.7.

For the steady resistance the second solver found 1.68 mΩ and we find 1.46. It let the current enter at one point of
each pad, and we let it enter evenly over the pad. When we do as it did, we get 1.70.

## What is simplified

- The current is a clean sine of constant size. A real clock is a square wave: a mix of 4 MHz and faster parts, which
  stay even closer to the wire.
- Where the return enters the ground at the radio module is a guess: a third at each of the ground pads 12, 20 and 22.
  The inside of the module isn't known. It changes the picture around the module, not in the middle of the board.
- The third layer has a 3.3 V area that can also carry part of the return, through the capacitors to the ground. It is
  left out. In a separate calculation it changed the share by at most 6 points.
- The current is spread evenly through the thickness of the copper. That holds up to about 4 MHz, where the slider ends.
- The wire is a thin line in the middle of its track. Of its 104 mm, 67 run on the first layer, 28 on the third and 10
  on the fourth. The magnetic field of its own vias and of the last millimetres to the ground pads is left out.
- Copper is 35 um thick outside and 15.2 um inside, at 20 degrees C. The wall of a via is 18 um thick. The small drill
  holes are not cut out of the copper.
- Only the wire's own current is shown. On the real board many others use the same ground at the same time.
