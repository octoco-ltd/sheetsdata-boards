# Fern · Rev B

Fern measures how wet the soil in a pot is, and the light, temperature and humidity right at the plant. Open `Fern.kicad_pro` in KiCad 10 with the adjacent libraries and tables. The folder includes the [schematic](Fern.pdf), [design](DESIGN.md), [inputs for the case](CASE-INTERFACE.md), [top](build/top.png) and [bottom](build/bottom.png) views, [ERC](build/erc.txt) and [DRC](build/drc.txt). [FIRMWARE.md](FIRMWARE.md) describes the firmware, which is a package of its own.

## Order and assemble

1. Zip the contents of `gerbers/` including both drill files. Order 39 × 55 mm, two-layer 1.6 mm FR-4, 1 oz copper, ENIG, black mask and white silk. Keep 6 mm clear beyond the antenna edge. Request top assembly and soldering of J1’s plated shield slots.
2. Upload [BOM.csv](BOM.csv) and [CPL.csv](CPL.csv) together. Check 25 part numbers and 58 placements in the preview. J1 opens down with its stakes centred in the slots. U5’s four pads sit along the bottom. U1’s antenna points up, J2 and J3 face right, and the cathode bands face left on D1 and down on D3.
3. Get the other parts yourself: the [protected pack](DESIGN.md), a DFRobot SEN0193 soil probe, a JST PH plug with three wires, one M2 × 6 screw, a USB-C data cable and the printed parts from the case package. Its HOWTO.txt has the full list and the steps.
4. **Make the probe's cable. The one that comes with the probe does not fit**, because one end is a socket for Arduino pins. Cut that end off and join the wires to a JST PH plug (three pins, 2.0 mm). SOIL runs G, V, S from bottom to top with USB down:

   | Probe | Wire of DFRobot's cable | Pin on Fern's SOIL socket |
   |---|---|---|
   | − | black | G (pin 1) |
   | + | red | V (pin 2) |
   | A | blue | S (pin 3) |

   A ready-made cable with the same plug on both ends usually swaps G and S. Check with a meter that − reaches G, + reaches V and A reaches S before you connect a battery.
5. Seal the probe's cut edges and the small parts above its white line with varnish, because the bare edges soak up water.
6. With USB unplugged, check with a meter that the pack's plus is on the side of CELL marked +, then plug it in. With USB down, plus is the lower pin. Charge indoors at 5–40 °C with a USB charger you trust, and stay in the room, because Fern can't measure the battery's temperature.

## Flash and set up

**Do this before you close the case**, because you need the button and the battery's plug. The firmware package has a ready image and the steps: hold WAKE while you connect the charged battery, plug in USB, make the setup password of your Fern with one command and load the image with another. Write the password down.

On a running Fern, hold WAKE for **5 seconds**. Join `Fern-XXXX` with that password. XXXX is the last four hexadecimal digits of the station MAC. Within five minutes open `http://192.168.4.1/`, enter your 2.4 GHz Wi-Fi, the address of your MQTT broker with its login, and a name, then save. Take Dry with the probe in dry soil, and Wet after you have watered and the pot has drained, both at the depth where the probe will stay. You can do the second one later. Enable MQTT discovery in Home Assistant on the same broker. Fern reports every 15 minutes. A tap requests a report. One red flash on battery means that the broker has the report.

Licence and credits: [LICENSE.txt](LICENSE.txt)
