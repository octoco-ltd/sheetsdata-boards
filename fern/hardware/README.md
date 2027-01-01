# Fern · Rev C

Fern measures how wet the soil in a pot is, and the light, temperature and humidity right at the plant. Open `Fern.kicad_pro` in KiCad 10 with the libraries beside it. The folder includes the [schematic](Fern.pdf), [design](DESIGN.md), [measures for a case](CASE-INTERFACE.md), [top](build/top.png) and [bottom](build/bottom.png) views, [ERC](build/erc.txt) and [DRC](build/drc.txt), and [the questions to the solvers with their answers](solver). [FIRMWARE.md](FIRMWARE.md) describes the firmware, which is a package of its own.

**New in revision C:** the USB-C port is on the left side, so Fern can stay in its pot while it charges. The probe's own cable fits, with nothing to cut. Fern charges only while the battery is neither too cold nor too warm, and takes no more than any USB port gives. A short circuit in a wet probe is limited to about 40 mA. It measures its battery more exactly.

## Order and assemble

1. Zip the contents of `gerbers/`, both drill files included. Order 39 × 55 mm, two layers, 1.6 mm FR-4, 1 oz copper, ENIG, black mask, white silk. Order assembly of the top side only, with the through-hole parts J1 and J3. Keep 6 mm clear beyond the edge with the antenna.
2. Upload [BOM.csv](BOM.csv) and [CPL.csv](CPL.csv) together. Check in the preview that it finds 30 part numbers and 63 placements. Then compare each chip, diode and connector with [PIN1.csv](PIN1.csv): it says where pin 1 has to be, in mm from the board's lower left corner. Assemblers turn some packages in their own way, so correct the angle there if one is off. Look at U2, U3 and J3 first: they are new in this revision, and their angles may need a correction. J1 opens to the left, J2 and J3 to the right, and the antenna of U1 points up.
3. Get the other parts yourself: the [protected pack](DESIGN.md), a DFRobot SEN0193 soil probe with its cable, a thermistor TDK B57861S0103F040 (or another 10 kΩ bead with B 3950 to 3990 and wires of at least 4 cm), one M2 × 6 screw, a USB-C data cable and the printed parts from the case package. Its HOWTO.txt has the full list and the steps.
4. Solder the thermistor's two wires into the two holes marked TEMP, from the front. Either way round is right. Without it Fern doesn't charge.
5. Seal the probe's cut edges and the small parts above its white line with varnish, because the bare edges soak up water.
6. Push the black socket of the probe's cable onto the three pins marked SOIL: black to G, red to V, blue to S. The white plug goes into the probe.
7. With USB unplugged, check with a meter that the pack's plus is on the side of CELL marked +, then plug it in. Plus is the lower pin.

## Flash and set up

**Do this before you close the case**, because you need the button and the battery's plug. The firmware package has a ready image and the steps: hold WAKE while you connect the charged battery, plug in USB, make the setup password of your Fern with one command and load the image with another. Write the password down.

On a running Fern, hold WAKE for **5 seconds**. Join `Fern-XXXX` with that password. XXXX is the last four hexadecimal digits of the station MAC. Within five minutes open `http://192.168.4.1/`, enter your 2.4 GHz Wi-Fi, the address of your MQTT broker with its login, and a name, then save. Take Dry with the probe in dry soil, and Wet after you have watered and the pot has drained, both at the depth where the probe will stay. You can do the second one later. Enable MQTT discovery in Home Assistant on the same broker. Fern reports every 15 minutes. A tap requests a report. One red flash on battery means that the broker has the report.

Licence and credits: [LICENSE.txt](LICENSE.txt)
