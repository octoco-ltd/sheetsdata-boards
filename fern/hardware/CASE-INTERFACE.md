# Fern · Rev C · measures for a case

For anybody who draws a case of their own. Ours is in [case/](../case): 77 × 76 × 26 mm with the gutter over the USB-C port (75 × 75 without it), and [board.step](../case/board.step) is this board with its parts.

All dimensions in mm. Look at the front of the board, antenna up. The origin is the lower left corner of the board on its front surface. X goes right, Y up, Z toward you. The placement file and [PIN1.csv](PIN1.csv) use the same corner.

## Board

- (0, 0) to (39, 55), 1.60 thick, ±0.20 on the outline and ±10 % on the thickness. With the antenna it reaches to Y = 61. All parts are on the front. The solder ends of J1, J3 and J4 stand out behind it by up to 1.5.
- Holes H1 (3, 52), H2 (3, 16), H3 (35.8, 3.2), Ø2.2, unplated. 2.50 around each centre is free of copper and parts.
- The air sensor's corner is cut off by two slots, 1.10 wide: (3.8, 8) to (8, 8) and (8.5, 5.95) to (8.5, 1.60). Hold the corner at its edges only, and close it off from the rest of the case along X = 9.35 and Y = 9.25.

## Parts that reach the case

| Part | Centre X, Y | Height | Leave room for |
|---|---|---|---|
| U1 module | 27, 51. Body X 18–36, Y 41–61 | 3.20 | Antenna at Y 55–61. Keep the cell, wires and metal 15 away from it. |
| J1 USB-C | Mouth at X = 0, Y = 32.1, axis Z = 1.73 | 3.31 | A plug up to 12.35 × 6.5 that comes from the left. Its shoulder stops 1.85 before the mouth. |
| SW1 button | 8, 39.4 | 2.50 | It is pressed toward the board, 0.15 ± 0.10 deep. |
| D1 light | 14.5, 37.6 | 0.60 | |
| U5 light sensor | Body 6.2, 24.6. Its eye 6.2, 25.05 | 2.35 | A clear window of at least Ø10 |
| U4 air sensor | 3.3, 3.5 | 0.69 | Open air in front of it. No glue or lacquer. |
| J2 battery | Mouth at X = 38.2, Y = 19 | 5.75 | The plug from the right, to X = 52. The lower contact is plus. |
| J3 probe | Pins at Y 31.46 (G), 34 (V) and 36.54 (S), axis Z = 1.25, tips at X = 45 | 2.54 | The black socket of the probe's cable from the right, 14 long, to X = 53, then the wires |
| J4 thermistor | 37.6, 26.2 | wires only | The bead on the cell, at most 4 cm of wire away |

## Around it

- Our case has the battery flat behind the board, with a plate between them: battery Z −12.2 to −6.7, plate Z −5.2 to −4.0. The plate has an opening at X 41.2–46.4, Y 25.2–34.2, through which the thermistor's bead lies on the battery.
- The probe's own cable is about 300 long. Folded up it needs about 3 cm³. Ours lies at X 51–65.5, Y 40–61, behind a wall.
- The soil probe is 98 × 23 × 1.6 and stands at X 40.5–63.5, its upper edge at Y 21.5.
