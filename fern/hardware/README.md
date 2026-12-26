# Fern · Rev B

Fern monitors soil moisture, temperature, humidity and light indoors. Open `Fern.kicad_pro` in KiCad 10 with the adjacent libraries and tables. The folder includes the [schematic](Fern.pdf), [design](DESIGN.md), [case dimensions](CASE-INTERFACE.md), [top](build/top.png) and [bottom](build/bottom.png) views, [ERC](build/erc.txt) and [DRC](build/drc.txt). [FIRMWARE.md](FIRMWARE.md) describes the firmware, which is a package of its own.

## Order and assemble

1. Zip the contents of `gerbers/` including both drill files. Order 39 × 55 mm, two-layer 1.6 mm FR-4, 1 oz copper, ENIG, black mask and white silk. Keep 6 mm clear beyond the antenna edge. Request top assembly and soldering of J1’s plated shield slots.
2. Upload [BOM.csv](BOM.csv) and [CPL.csv](CPL.csv) together. Check 25 part numbers and 58 placements in the preview. J1 opens down with its stakes centred in the slots. U5’s four pads sit along the bottom. U1’s antenna points up, J2 and J3 face right, and the cathode bands face left on D1 and down on D3.
3. Obtain the [protected pack](DESIGN.md), a SEN0193 with a three-wire JST PH lead, three M2 screws, case and USB-C data cable separately. Verify polarity before fitting the pack. With USB down, CELL is positive below and negative above. SOIL runs ground, supply, signal from bottom to top. Keep the pouch behind the insulating divider, the air vent open and the sensor window clear.
4. Check with a meter that plus is on the side marked + before you plug in the pack. Charge indoors at 5–40 °C within the pack's limits, and stay near for the first charge. Fern cannot stop charging by cell temperature.

## Flash and set up

The firmware package has a ready image and the steps: hold WAKE while connecting the charged cell, plug in USB, and load it with one command. It also makes the setup key of your Fern. Keep that key.

On a running Fern, hold WAKE for **5 seconds**. Join `Fern-XXXX` using the setup key. XXXX is the last four hexadecimal digits of the station MAC. Within five minutes open `http://192.168.4.1/`, enter Wi-Fi, broker, credentials and name, then save. Capture Dry at the chosen soil depth and Wet after watering and draining. Reopen setup later to finish if needed. Enable MQTT discovery in Home Assistant on the same broker. Fern reports every 15 minutes. A tap requests a report. One red flash on battery confirms receipt.

Licence and credits: [LICENSE.txt](LICENSE.txt)
