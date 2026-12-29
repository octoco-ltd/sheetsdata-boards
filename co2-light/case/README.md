# The case: four printed parts and four screws

Not printed yet. Checked as solids against the board, and sliced without supports by PrusaSlicer 2.9.8 without a warning: 31 g, about two hours. That was before the SheetsData mark was pressed into the base: PrusaSlicer 2.7.2 slices the base alone without a warning, but on the whole plate it notes long bridges, over the mark's recess.

| File | Part | Colour | Lies as it prints |
|---|---|---|---|
| `base.stl` | floor with the sensor's collar and the posts; the SheetsData mark is pressed into its underside | white, or any opaque colour | floor down |
| `body.stl` | wall and light chamber | **white**: its inside throws the light upwards, the board is black | top down |
| `light-ring.stl` | the part that glows, 1.0 mm thin | **white or natural** | top down |
| `lid.stl` | the button | as the body | top down |

**Print:** 0.4 mm nozzle, 0.2 mm layers, 3 walls, 20 % filling, **no supports**. PETG is better for the lid, because its finger is a spring; PLA works for the rest. **No ABS, ASA or resin** (their vapours harm the sensor), **nothing filled with carbon or metal** (it blocks the antenna). `print-settings.ini` has every value; the 3MF file has all four parts on one plate.

**You also need:** four screws M2 x 10 with a cheese head (ISO 14580, or ISO 7045 if the head is 4.4 mm or less), four rubber feet, 10 mm across and 3.4 mm high or more.

**Putting it together**
1. Let the printed parts air for some days. No glue anywhere inside.
2. Light ring into the body from below, lid into the body from above until its three noses click.
3. Board on top, lights towards the ring: the ring's legs hold it in place.
4. Base on, four screws from below. They cut their own thread: slowly, and stop when they are tight.
5. Never touch the white membrane of the sensor.

**Print the lid and the body first, before you order boards.** The lid should click, come back by itself, and never hold the button down.
