# The case: four printed parts that click together

You print four parts, screw the board into the body with four short screws, and click the base on. A coin opens it again.

| File | Part | Colour | Lies as it prints |
|---|---|---|---|
| `body.stl` | wall, light chamber, rim with the scale | **white**: its inside throws the light upwards, and the board is black | top down |
| `light-ring.stl` | the part that glows, 1.0 mm thin | **white or natural** | top down |
| `lid.stl` | the button | as the body | top down |
| `base.stl` | floor with the sensor's collar and four snap arms | white, or any opaque colour | floor down |

The 3MF file has all four on one plate. The STEP file is the whole case for your CAD program. `source/` has the program that made it, with its checks: `python case.py board.step` (needs CadQuery and manifold3d).

## What you need

- **four screws M2 x 6** with a cheese head or a pan head, 4.4 mm wide at most (ISO 14580 or ISO 7045). Longer ones hit the end of their holes
- **four round rubber feet that stick, 10 mm across and 3 mm high.** Lower ones close the way of the air to the sensor
- about 35 g of filament and a permanent marker for the scale

## Print

0.4 mm nozzle, 0.2 mm layers, 3 walls, 20 % filling, **no supports**. `print-settings.ini` has every value.

- **PETG** for the lid and the base, because both have springs. PLA is fine for the body and the ring; take your printer's own PLA profile for it, because the settings here are for PETG.
- **No ABS, ASA or resin:** their vapours harm the sensor. **Nothing filled with carbon or metal:** it blocks the antenna.
- The lid has one flat bridge, 28 mm long, and two thin sloping springs. Your slicer may warn about both; they are meant to be like that. Print the lid slowly and with the fan on. The bridge may sag a little, but the bump on it still ends at the right height.
- Print the lid, the body and the ring first and try them. If the lid doesn't slide freely in its hole, scrape the edge of its first layer clean.

**Colour the scale:** draw over the numbers on the rim with the marker, wait a minute, then wipe the surface with a cloth and a drop of alcohol. The ink stays in the grooves.

## Put it together

Let the printed parts air for some days first. Use no glue anywhere inside: its vapours harm the sensor.

Cut the board out of its frame at all four tabs with side cutters, and file what is left of the tabs flat, away from the lights and the sensor. The board has 0.4 mm of room in the body. Load the firmware now, while you can still reach the button.

1. Lay the **body** on its face on a soft cloth.
2. Drop the **lid** in, face down. It fits in one way only: its rim has a notch for each of the four posts.
3. Push the **light ring** into its slot, legs up. Its thin ribs give way a little. Press on the ring and not on its legs, which could break.
4. Lay the **board** on top, lights down, with the USB socket in its opening. Two soft springs of the lid push back a little. Never touch the white membrane on the sensor.
5. Turn in the **four screws**. They cut their own thread, so turn slowly and stop when they are tight.
6. Try the lid now: hold the light upright and press. It should click and come back by itself.
7. Hold the **base** over it: the wide opening goes to the USB socket, the rib inside its wall to the gap opposite. Push down evenly until all four hooks have clicked.
8. Stick the **feet** into the four circles.

**Open it again:** unplug the cable. Put a thin coin (less than 2 mm) into the slot beside the USB socket and turn it. The base comes off on that side first; then pull it straight off. To go on, undo the four screws and lift out the board, then the light ring, then the lid. The four hooks are made for opening now and then, not for every day.

## If the lid doesn't click

The button on the board is allowed to differ by a few tenths of a millimetre, and so is your print. The lid takes up most of that.

- **It moves but never clicks:** take it out and stick one or two layers of adhesive tape on the bump in the middle of its bridge. One layer is about 0.05 mm.
- **It clicks by itself or stays down:** scrape a little off the same bump.

## How it holds

- The lid can't fall out. Its rim is 0.8 mm wider than the hole all round, and the board is behind it.
- Two soft springs keep the lid up against the rim, so it lies flat and doesn't rattle. Press on the small dot, or anywhere on the back half: 2 to 4 N is enough there, the weight of 200 to 400 g. Further to the front it takes more, and at the front edge it doesn't click.
- A hard push ends on a foot right behind the button, not on the button. Even if you lean on the lid with 5 kg, the button gets about 5 N. Its maker allows 30 N.
- The four arms of the base bend sideways, along the layers of the print. They are relaxed while the case is closed. All four together need about 13 N to go on and 22 N to come off. Two of them sit left and right of the USB socket, so the upper half is held down there too.
- The board hangs from four posts in the body, so its thickness may differ by a tenth. The screws hold it there, and they take the push of the plug and of your finger. That's why they are screws and not clips.
- Four supports in the base end 0.2 mm under the board. When you press the lid, the board comes to rest on them and not on the sensor's collar. One of them stands under the test pad VBUS, so don't solder a wire there.

`case-fit.txt` has every check and its numbers. `source/lid-bending.txt` and `source/body-bending.txt` show how far lid and body bend.

## Look after it

It is for a dry room: there are openings for the air, so keep it away from drinks, steam and rain. Keep it out of the sun too, which would warm the sensor. Put it on something hard and flat: the air comes in under the case, and a soft mat could close the gap. Dust it with a dry cloth. Now and then look at the square hole underneath and take the fluff off its edge, but don't poke or blow into it.
