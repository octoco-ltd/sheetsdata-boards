Design example, not built yet.

# Fern · Rev C

Fern measures the soil in a pot, and the light and the air right at the plant, every 15 minutes. It sends one retained MQTT report over Wi-Fi, waits for the broker to acknowledge it and sleeps. The [schematic](Fern.pdf) shows the circuit. The [firmware specification](FIRMWARE.md) defines the measurements and messages.

## Cell and charging

Use a protected 1,000 mAh 503450 lithium polymer pack with a 4.20 V charge rating and 1 A continuous discharge. Specify overcharge, overdischarge and short-circuit protection. Its lead needs a CJT A2001H-2P plug, which is of the JST PH type (two pins, 2.0 mm apart), with plus on pin 1. Packs have no standard polarity, so check yours with a meter.

| Circuit | How it works |
|---|---|
| U2 and R3 | The [BQ21040](https://www.ti.com/lit/ds/symlink/bq21040.pdf) charges to 4.20 V (4.16 to 4.23 V, p. 5). R3 sets 87 mA, 79 to 96 mA with every tolerance. With the chip's own 1 mA that stays under the 100 mA that every USB port gives without being asked, so Fern doesn't have to find out what a port can do. The chip stands 30 V at its input, but D2 and Q5 on the same line don't, so Fern is for 5 V only. From the low warning a charge takes about one night. After 10 hours its own timer stops it. |
| J4, R27 and C14 | A 10 kΩ thermistor lies on the cell, and the charger itself watches it. With a TDK B57861S0103F040 (B 3988) it charges from about 3 to 39 °C. With every tolerance the lower limit is 2 to 5 °C and the upper one 36 to 42 °C. Without the thermistor, with a broken wire or a short it doesn't charge: R27 keeps an open input below the voltage at which the chip would stop watching (p. 15). |
| Q1, Q2 and R30 | Positive RAW turns on Q2, which pulls Q1's gate low. Q1 conducts in both directions and drops about 29 mV at 345 mA. A pack plugged in the wrong way round switches Q2 and Q1 off. On USB power Q1 is already on at that moment. In a [simulation](solver/reverse.cir) of 48 cases the pack then gives a pulse of up to 50 A for a few millionths of a second, BAT stays above 0 V, and after that less than 0.1 mA flows. The pulse is more than the 27 A that Q1 is rated for, so this protects the rest of the board, and Q1 itself may not survive it. R30 keeps the kick of the wires off Q2's gate. So change the pack only with USB unplugged. |
| R26 and D3 | The 100 kΩ path lets USB wake a pack whose protection has tripped. Recovery depends on the pack. D3 limits negative voltage on BAT. |

At 5 V in and 3.7 V on BAT, U2 turns 0.11 W into heat, a third of what revision B did. It sits at the upper left, as far from the air sensor as the board allows.

## Supply, radio and USB

The [ESP32-C3 module](https://documentation.espressif.com/esp32-c3-wroom-02_datasheet_en.pdf) needs 3.0–3.6 V and a supply capable of at least 500 mA. The antenna extends 6 mm beyond the board. [Measures for the case](CASE-INTERFACE.md) keep metal, the cell and the probe's cable away from it.

| Circuit | Design choice |
|---|---|
| U3 | The [XC6220B331MR-G](https://product.torexsemi.com/en/series/xc6220) supplies 3.3 V at up to 1 A. It loses at most 95 mV at 300 mA (p. 8). With 3.53 V on BAT it has 0.23 V to work with and needs 0.11 V at the radio's peak. So it holds 3.3 V down to the voltage at which the firmware stops the radio. With 4.7 µF beside it, its output dips by 0.3 V when the load jumps from 0.1 to 300 mA, and by 0.1 V from 10 to 300 mA (p. 18). Here it has 44 µF. An RT9080-33GJ5 has the same pins and sleeps with 6 µA less, but loses more. |
| C1–C7 | The regulator has 22 µF at its input and at its output, and the radio another 22 µF, each with 100 nF nearby. Small capacitors like these lose a good part of their value under voltage, and the regulator needs 10 µF at its input to stay calm (p. 11). If the Samsung part runs out, Murata GRM21BR61E226ME44L is the same size and value. C1 and C2 at the charger are 1 µF. So Fern doesn't pull hard on a port when it is plugged in. |
| SW1 and EN | R4 and C8 delay enable by about 10 ms. R5–R7 bias the boot straps. WAKE grounds IO4 and IO9 for wake or ROM download. |
| J1 and D2 | The USB-C port is on the left edge, 50 mm above the soil. Each CC pin has its own 5.1 kΩ pull-down. [D2](https://www.st.com/resource/en/datasheet/usblc6-2.pdf) protects both data lines. R13 and R14 (22 Ω) sit beside the module. The two lines run side by side over the ground on the back. A few tracks cross under them. One of the openings, beside the socket, is 3.3 mm long, the others at most 1.2 mm. At USB's 12 Mbit/s that does no harm. |
| Q5 and D1 | R23 (10 kΩ) discharges VBUS within 60 ms after firmware turns off the USB pull-up. Q5 then reports the cable as a low on IO5. The charger lights D1 itself. Q7 drives the same light on battery. |

## Measurements

Firmware reads the sensors before starting Wi-Fi. R8 and R9 pull the two 100 kHz I²C lines up through 3.3 kΩ each. C9 and C12 bypass the sensors.

| Channel | Signal path |
|---|---|
| Soil | Q3 and Q4 switch BAT to J3. R21 and Q8 limit the current to about 37 mA at room temperature, so a short in a wet probe does no harm: Q3 then turns 0.16 W into heat for 0.2 seconds at each reading. At the [SEN0193](https://www.dfrobot.com/product-1385.html) nominal 5 mA, R21 takes 90 mV. R10 and R11 are each 100 kΩ. Together they present 200 kΩ to the probe's output and halve it. C10 filters the ADC input. |
| Cell | R15 and R16 (510 and 200 kΩ, 0.1 %) divide BAT by 3.55, for the ADC's most exact range. Resistors, [ADC error and pin leakage](https://documentation.espressif.com/esp32-c3_datasheet_en.pdf#page=57) contribute about 6, 36 and 25 mV, or about ±0.07 V together. Revision B had ±0.16 V. At the lowest reading that still allows a measurement, 3.60 V, BAT is at least 3.53 V and the probe gets 3.44 V. It needs 3.3 V. |
| Air | The [SHT40-AD1F](https://sensirion.com/media/documents/33FD6951/6555C40E/Sensirion_Datasheet_SHT4x.pdf) sits on a slotted corner, and only thin copper leads there. In the case it has a small chamber that is open at the bottom. Just above the soil the air is damper, and often cooler, than in the rest of the room. Fern sends no air readings on USB power, for 15 minutes after it, and for 15 minutes after a cold start, because it may just have been charged. |
| Light | The top-facing [VEML7700-TT](https://www.vishay.com/docs/84286/veml7700.pdf) starts at one-eighth gain. Firmware increases sensitivity in dim light and corrects bright readings. It doesn't correct for the printed window, so use the value to compare days and places, not as an exact lux value. The sensor looks out of the front, so turn the front to the window. |

The probe itself must be the real [SEN0193](https://www.dfrobot.com/product-1385.html), or one with the same timer chip (TLC555) and the same two notches. Some copies have an NE555, which needs at least 4.5 V. **The cable that comes with the probe fits as it is:** its black socket goes onto J3, black to G, red to V, blue to S. The wrong way round nothing breaks, because V stays in the middle, but the reading is wrong.

## Case and water

The back is one piece with the roof, and the roof reaches 3.4 mm over the front. A channel behind the front's edge catches what runs in there and lets it out at the bottom. The two clips and the slot to open them lie in that channel. The window and the soft button are glued in, and the light shines through a closed, thin spot. The USB-C port goes through the left side in a tunnel of its own. A small hole above it lets out what runs down in the channel, and a sloping gutter under the hole leads that water past the plug. All other openings are in the bottom. The side bay with the probe has a drain of its own, and the battery lies behind closed ribs. A wall keeps the probe's cable 15 mm from the antenna.

So the case is splash-resistant by design, not waterproof. The probe is the weak place: seal its cut edges and its small parts with varnish, and keep the case 15 mm above the soil. That leaves about 57 of the 72 mm of blade below the case for the soil.

<div style="break-before: page"></div>

## Energy and run time

The estimate reserves 300 mAh of the nominal 1,000 mAh for voltage cutoff, aging, self-discharge and margin. At 4.2 V, R17, R18 and the cell divider draw about 4.2, 4.2 and 5.9 µA. Allow 5 µA for the sleeping module, 1 µA for the charger, 8 µA for the regulator, 1.5 µA for the sensors and 2 µA for the clamp. Allow another 30 µA for the pack, flash, pins and leakage. The model counts 64 µA throughout each 900 s cycle. Dividing the active charge by 900 s and adding this sleep current gives the mean current.

The [timing model](FIRMWARE.md#deadlines-feedback-and-charge) assumes a local broker and a cached network. A normal report takes 1.96 seconds from wake to sleep. It includes 0.56 s at 35 mA for startup and sensing, 1.25 s at 100 mA for network setup and acknowledgements, 0.10 s at 345 mA for transmit bursts and 0.05 s at 30 mA for feedback. The [module current tables](https://documentation.espressif.com/esp32-c3-wroom-02_datasheet_en.pdf#page=24) provide the radio and sleep reference values.

| Network conditions | Active charge per cycle | Mean cell current | Time on 700 mAh |
|---|---:|---:|---:|
| A local broker acknowledges each report. | 181 mA·s | 265 µA | 110 days |
| A weak link needs 6.4 s of radio time. | 747 mA·s | 894 µA | 33 days |
| The router stays down and Fern tries every eighth sample. | 108 mA·s | 184 µA | 158 days |

These are calculated. A normal wake uses about 0.67 J at 3.7 V. Each extra second at 100 mA per cycle adds 111 µA to the mean current. When the router is down, Fern still samples every 15 minutes. It limits each connection attempt to seven seconds and eventually waits two hours between attempts. No reports reach the broker during that time. Setup, extra button presses and USB operation fall outside these estimates.

## The copper

[solver/](solver) has the questions we asked the open [board solvers](https://github.com/octoco-ltd/board-solvers), with their answers. At the radio's peak of 345 mA the copper between the battery's plug and the module takes 10 mV there and back. Revision B took 20 mV.

## For the next revision

- Measure how well the thermistor follows the cell, and whether a USB cable changes the soil reading.
- A plug for the probe that fits only one way round would be safer than three pins, if DFRobot ever packs one.
