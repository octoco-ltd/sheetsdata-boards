# Fern · Rev C

Fern measures how wet the soil in a pot is, and the light, temperature and humidity right at the plant. Open `Fern.kicad_pro` in KiCad 10 with the libraries beside it. The folder includes the [schematic](Fern.pdf), [design](DESIGN.md), [measures for a case](CASE-INTERFACE.md), [top](build/top.png) and [bottom](build/bottom.png) views, [ERC](build/erc.txt) and [DRC](build/drc.txt), and [the questions to the solvers with their answers](solver). [FIRMWARE.md](FIRMWARE.md) describes what the firmware has to do. The firmware itself is in [firmware/](../firmware).

**New in revision C:** the USB-C port is on the left side, so Fern can stay in its pot while it charges. The probe's own cable fits, with nothing to cut. Fern charges only while the battery is neither too cold nor too warm, and takes no more than any USB port gives. A short circuit in a wet probe is limited to about 40 mA. It measures its battery more exactly.

## Order and assemble

1. The files are made for [JLCPCB](https://jlcpcb.com), which makes the board and puts the parts on. Zip the contents of `gerbers/`, both drill files included, and upload them. Order 39 × 55 mm, two layers, 1.6 mm FR-4, 1 oz copper, ENIG, black mask, white silk, smallest hole 0.2 mm with a 0.6 mm pad. Choose **Economic** assembly of the top side: the Standard one needs a board of at least [70 × 70 mm](https://jlcpcb.com/capabilities/pcb-assembly-capabilities). Write in the remark: "The antenna of U1 reaches 6 mm over the upper edge and the pins of J3 reach 6 mm over the right edge. This is intended. Keep them clear." If the factory doesn't want to fit J3, take it out of the order and solder its three pins yourself, when you solder the thermistor.
2. Upload [BOM.csv](BOM.csv) and [CPL.csv](CPL.csv) together. Check in the preview that it finds 30 part numbers and 63 placements. Then compare each chip, diode and connector with [PIN1.csv](PIN1.csv): it says where pin 1 has to be, in mm from the board's lower left corner. Assemblers turn some packages in their own way, so correct the angle there if one is off. Look at U2, U3 and J3 first: they are new in this revision, and their angles may need a correction. J1 opens to the left, J2 and J3 to the right, and the antenna of U1 points up.
3. Get the other parts yourself: the [protected pack](DESIGN.md), a DFRobot SEN0193 soil probe with its cable, a thermistor TDK B57861S0103F040 (or another 10 kΩ bead with B 3950 to 3990 and wires of at least 4 cm), one M2 × 6 screw, a USB-C data cable and the printed case. [HOWTO.txt](../case/HOWTO.txt) has the full list.
4. Put it together in the order of [HOWTO.txt](../case/HOWTO.txt). In short: seal the probe, solder the thermistor, check the battery's plug with a meter, load the firmware, and only then build everything into the case.

**What goes where on the board.** The thermistor's two wires go into the two holes marked TEMP, either way round. Without it Fern doesn't charge. The black socket of the probe's cable goes onto the three pins marked SOIL: black to G, red to V, blue to S. The white plug goes into the probe. The battery goes into CELL, and its plus has to be the lower pin, marked +. Plug it in only with USB unplugged.

## Load and set up

[firmware/README.md](../firmware/README.md) has the steps for both. Load the firmware before you close the case, because you need the button and the battery's plug. Set up your Wi-Fi, the broker and the dry and wet marks when Fern stands in its pot. It then reports every 15 minutes, and a tap on the button sends a report at once. One red flash means that it arrived.

Licence and credits: [LICENSE.txt](LICENSE.txt)
