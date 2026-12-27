# How a current finds its way back through a real circuit board

`return.py` reads the files a factory gets for Gander, our alarm controller, and works out where the current of one wire
comes back. The picture with the slider is made from what it writes:
https://sheetsdata.com/blog/astra-designs-an-alarm-controller

The wire carries the 4 MHz clock from the processor to the LoRa module. All its current has to come back through the
ground copper. A slow current spreads over the whole board, because that way has the least resistance. A fast one stays
under the wire, because that way makes the smallest loop. The change begins at a few kilohertz, much earlier than many
people expect.

It is one file of Python. The board is a design example and hasn't been built yet, so nothing here is measured. AI can
make mistakes: use it at your own risk (LICENSE.txt).

## Run it

You need Python 3.12 or newer. Put these two archives into an empty folder. They are both in
`https://sheetsdata.com/boards/gander/`:

- `gander-rev-a-return-source.zip`, this program
- `gander-rev-a-gerbers.zip`, the files a factory gets

Then run this in the folder, on Linux or a Mac:

    unzip gander-rev-a-return-source.zip
    unzip gander-rev-a-gerbers.zip -d gerbers
    python3 -m venv python
    python/bin/pip install numpy scipy pillow
    python/bin/python gander-return/return.py check
    python/bin/python gander-return/return.py numbers gerbers
    python/bin/python gander-return/return.py pack gerbers out

`check` compares the solver with a formula and takes a minute. `numbers` solves eight frequencies in about two minutes.
`pack` solves all 41 of the slider in about eight minutes and writes `flow.bin` and `gander.json` for the page. It needs
about 1.2 GB of memory. With `--cell 0.5` at the end, `numbers` takes 20 seconds and is less exact.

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

## What it does

1. It reads the ground copper of the first, second and fourth layer from the Gerber files, the vias from the drill file,
   and the wire's route through all layers.
2. It cuts the copper into 320,000 square cells of 0.25 mm. Neighbouring cells are joined by the resistance of the
   copper between them, and the layers by the copper walls of about 360 vias and holes.
3. Every current makes a magnetic field, and a changing field induces a voltage in all copper around it. How strongly
   two pieces of copper are coupled is their partial inductance. The program calculates it between every cell and every
   other one, 100 billion pairs, and between the wire and every cell.
4. For each frequency it looks for the currents at which two things hold: what flows into a cell flows out of it, and
   around every loop the voltages from resistance and induction add up to zero.

The coupling of two cells depends only on how far apart they are. So the sum over all pairs is a convolution, which the
fast Fourier transform does in a third of a second. An iterative solver (GMRES) needs 4 to 90 such sums for one
frequency. It starts from a simpler board on which each cell is coupled only to itself.

## What the picture shows

With an alternating current, the current in the ground isn't in step with the wire's everywhere. So each current has two
parts: what flows at the moment the wire's current is at its peak, and what flows a quarter of a period later, when the
wire's is zero. **The picture and the share within 2 mm show the first part only**, for all three layers added up. In
every cut across the board the first part adds up to the wire's whole current, and the second to nothing: it flows out
on one side and back on the other. It isn't small. Between 10 kHz and 1 MHz it is about half to three quarters as strong
as the first where we look, and at 4 MHz a fifth. The resistance counts both parts, because both make heat.

`pack` writes the first part in cells of 0.5 mm, for every other step of the slider. Every cell still passes on exactly
what it receives. For the steps between, the page takes half of each neighbour. The numbers beside the picture are
solved for all 41 steps. In the picture between two solved steps the share is at most 0.5 points off them. The current
is drawn as 3 A, or the board would look dark, and the wire is drawn 0.6 mm wide instead of 0.12.

## How we checked it

**Against a formula.** For a long straight wire over a plain sheet of copper, the way the current spreads can be
calculated by hand. `check` compares:

| Frequency | Within 2 mm | Formula | Resistance of 20 mm | Formula |
|---|---|---|---|---|
| 20 kHz | 12.7% | 12.6% | 0.727 mΩ | 0.724 mΩ |
| 100 kHz | 46.9% | 46.9% | 2.972 mΩ | 2.980 mΩ |
| 1 MHz | 92.1% | 92.0% | 11.450 mΩ | 11.526 mΩ |

**With smaller cells.** With 0.167 mm instead of 0.25 mm the share changes by at most 1 point: 11.7% for a steady
current, 40.3% at 20 kHz, 84.9% at 100 kHz and 98.0% at 4 MHz. The resistance changes by at most 1.7% up to 100 kHz, and
at 4 MHz it goes from 66 to 69 mΩ. Cells of 0.5 mm are too large for this board: there the share at 20 kHz is 34.7%.

**Against other solvers.** They were written separately and read the KiCad board instead of the Gerber files. The first
two treat the board as it is, in cells of 0.5 mm with a magnetic field and of 0.25 mm without. The third cuts through
the board between x = 60 and 95 mm and treats it as an endless straight wire, in strips of 0.1 mm. The first two look at
the single cut at x = 72 mm. The fourth was written last, with none of this program's code: the whole board
with its magnetic field, in cells of 0.25 mm, and the mean over the same cuts as here.

| Within 2 mm | Steady | 10 kHz | 20 kHz | 100 kHz | 4 MHz |
|---|---|---|---|---|---|
| This program | 12.2% | 26.3% | 41.2% | 84.6% | 97.8% |
| Whole board, 0.5 mm | 11.5% | 25% | 40% | 84% | 98% |
| Whole board, steady current only | 11.5% | | | | |
| Endless wire | | 24% | 41% | 87% | 97% |
| Whole board, 0.25 mm | 12.2% | 26.5% | 41.6% | 84.9% | 97.9% |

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
  on the fourth. Its own vias and the last millimetres to the ground pads are left out of the magnetic field.
- Copper is 35 um thick outside and 15.2 um inside, at 20 degrees C. The wall of a via is 18 um thick. The small drill
  holes are not cut out of the copper.
- Only the wire's own current is shown. On the real board many others use the same ground at the same time.
