# How the heat spreads on a real circuit board

`heat.py` reads the published files of our 24 V fan controller and works out how warm every spot of the board
gets. The board measures the temperature of the room, so its sensor must not feel the heat of its own regulator.
That is why the sensor sits on an arm behind a slot, and why the big copper areas stop before the arm. The
program shows what each of the two is worth.

It is one file of Python. The board is a design example and hasn't been built yet, so nothing here is measured.
AI can make mistakes: use it at your own risk (LICENSE.txt).

## Run it

You need Python 3.12 or newer. Put these three archives into an empty folder. They are all in
`https://sheetsdata.com/boards/fan-controller/`:

- `fan-controller-rev-b-heat-source.zip`, this program
- `fan-controller-rev-b-gerbers.zip`, the files a factory gets
- `fan-controller-rev-b-kicad.zip`, the board in KiCad. The program reads from it where each part's pads are.

Then run this in the folder, on Linux or a Mac:

    unzip fan-controller-rev-b-heat-source.zip
    unzip fan-controller-rev-b-gerbers.zip -d gerbers
    unzip fan-controller-rev-b-kicad.zip
    python3 -m venv python
    python/bin/pip install numpy scipy pillow pyamg
    python/bin/python fan-controller-heat/heat.py check
    python/bin/python fan-controller-heat/heat.py numbers gerbers fan-controller-rev-b/fan.kicad_pcb
    python/bin/python fan-controller-heat/heat.py pack gerbers fan-controller-rev-b/fan.kicad_pcb out

`check` compares the solver with two formulas and takes some seconds. `numbers` solves the three boards in about
two minutes and needs about 1.3 GB of memory. `pack` does the same and also writes the pictures and `heat.json` into
the folder `out`. With `--cell 0.5` at the end, `numbers` takes about 20 seconds and is a little less exact.

## The three boards

All temperatures are in °C above the air around the board, once nothing changes any more.

| | Sensor | Board, average | Board, hottest spot |
|---|---|---|---|
| As built: a slot, and no copper areas on the arm | 3.4 | 36 | 75 |
| The slot filled with bare board | 4.8 | 36 | 75 |
| The slot filled, and the copper carried on over the arm | 16.0 | 36 | 75 |

Most of the difference comes from the copper that isn't there. Copper conducts heat about a thousand times better than
the board's own material, so copper on the arm would bring the heat straight to the sensor. The slot then takes
away part of what is left. Neither of them changes how warm the rest of the board gets.

The load is 6.4 W: every part at its worst case, all at the same time. The board's design notes give 6.3 W for the
large ones, and the small ones add the rest. In normal use the board should make less heat.

## What it does

1. It reads the copper of both sides, the holes, the print and the outline from the Gerber files.
2. It cuts the board and the air close to it into 1.5 million boxes. A box is 0.25 mm wide and long. The board has
   five layers of them, two of copper and three of board, and there are six layers of air above and six below.
3. Heat flows from a warm box to a cooler one like current through a resistor. What flows into a box also flows out
   of it. That gives one equation for each box, and the program solves them all together.
4. The parts that get warm, and the big ones that help to cool, are single points with a surface of their own. They
   touch the board at their pads.
5. It draws the temperature of the board's top side, with the board's own print over it.

The pictures of the whole board go from 0 to 80 °C, and those of the corner with the sensor from 0 to 30 °C. In the
corner's pictures everything above 30 °C is white. Each colour is lighter than the one before it, so the pictures can
also be read without telling the colours apart.

## How we checked it

**Against formulas.** `check` solves two shapes that have a known answer. A strip of board that is warm at one end comes
out right to 0.2 %. So does a round plate with copper on both sides and heat in the middle.

**Against itself.** The heat that leaves the board is the heat we put in, 6.3824 W, to five digits. The program stops if
they differ. With boxes of 0.5 mm the sensor gets 3.3, 4.8 and 15.9 °C.

**Against a second calculation.** It was written separately, and it is a different kind of calculation: it reads
only the KiCad board, and it also works out how the warm air rises along the board. The board hangs upright with the
sensor's end down, as on its rail, in air that is otherwise still. Its load is the same to 0.1 W.

| Sensor, °C above the air | This program | The second calculation |
|---|---|---|
| As built | 3.4 | 3.4 |
| The slot filled with bare board | 4.8 | 6.5 |
| The slot filled, and the copper carried on | 16.0 | 14.4 |
| Board, average | 36 | 34 |
| The diode D1, the hottest part | 86 | 113 |

The diode differs most, because we take each part as a single point and the second calculation gives it a body and
leads. The sensor is far away from it and hardly notices.

Both say the same about the design: the missing copper keeps more heat away than the slot does, and with both the
sensor warms up by about a quarter of what it would without them, or less. That holds for a board that hangs in the open.
In a closed case, with the sensor's end up, or in a draught that comes over the hot parts, the second calculation leaves
38 to 59 % of it. They don't agree on how much the slot adds. It takes
away 30 % of what bare board would let through in ours, and 47 % in the other one. One reason is the board's material,
which the second calculation takes to conduct more than twice as well along the board. With its values ours gives 4.6,
7.9 and 16.6 °C, and the slot takes away 41 %. That the two agree on 3.4 °C to the digit is partly luck.

## What is simplified

- **The air doesn't move.** We take it as a still layer of 4.3 mm on both sides of the board, and heat leaves through it
  and as radiation, together 12 W for each m² and °C. In real air the warm air rises, and it matters which way up the
  board hangs. In the second calculation the sensor gets much warmer when its end is up.
- **How well the air cools is a guess, and it matters more than anything else.** The comparison between the three boards
  holds, but a single temperature is only as good as this number. You can try other values at the top of the program
  (`CARRIED_OFF_BY_AIR` and `RADIATED`). These were solved with boxes of 0.5 mm:

  | Air and radiation, W/(m² °C) | As built | Slot filled | Slot filled, with copper |
  |---|---|---|---|
  | 3 + 5 = 8 | 8.8 | 11.4 | 28.8 |
  | 6 + 6 = 12 | 3.3 | 4.8 | 15.9 |
  | 12 + 6 = 18 | 1.1 | 1.8 | 8.3 |

- **The load is the worst case.** With half the heat every temperature here would be half as high.
- The board is on its own. In its printed case a wall stands in the slot and the air inside is warmer, which this
  program doesn't calculate. The second calculation does: in the closed case, with 2.6 W, its sensor gets 9.8 °C
  above the air.
- The parts' surfaces and how well heat gets from a part into its pads are estimates. The small parts that make no heat, the
  connectors, the cables and the screws are left out.
- How the copper would be carried on is our choice: both sides of the arm are filled up to 0.5 mm from the edge,
  apart from a gap of 0.2 mm around the sensor's track.

## Another board

The names of the files, the parts, their heat and the covered areas stand in the first section of the program and in the class
`Files`. The Gerber reader knows what KiCad writes for this board, and it stops with a message when it finds a shape
that it doesn't know.
