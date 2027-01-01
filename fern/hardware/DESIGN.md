Design example, not built yet.

# Fern · Rev B

Fern measures the soil in a pot, and the light and the air right at the plant, every 15 minutes. It sends one retained MQTT report over Wi-Fi, waits for the broker to acknowledge it and sleeps. The [schematic](Fern.pdf) shows the circuit. The [firmware specification](FIRMWARE.md) defines the measurements and messages.

## Cell and charging

Use a protected 1,000 mAh 503450 lithium polymer pack with a 4.20 V charge rating, at least 0.5 A permissible charge and 1 A continuous discharge. Specify overcharge, overdischarge and short-circuit protection. Its lead needs a CJT A2001H-2P plug, which is of the JST PH type (two pins, 2.0 mm apart), with plus on pin 1. Packs have no standard polarity, so check yours with a meter. The pack shares BAT with the load, so sustained activity can delay charge termination.

| Circuit | How it works |
|---|---|
| Q1 and Q2 | Positive RAW turns on Q2, which pulls Q1’s gate low. Q1 conducts in both directions and drops about 29 mV at 345 mA using 85 mΩ. The 470 kΩ pull-up R17 holds the gate at BAT when Q2 is off. This is meant to block a reversed pack on a board without USB. On USB power Q1 may already conduct when you plug in the pack, so change the pack only with USB unplugged. |
| R26 and D3 | The 100 kΩ path lets USB bias a disconnected protector. With 300 kΩ assumed across the pack and R18 at 1 MΩ, RAW rises to 2.93 V from 4.2 V. Recovery depends on the pack. D3 limits negative BAT voltage if a reversed cell feeds R26. |
| U2 and R3 | The [MCP73831-2AC](https://www.microchip.com/en-us/product/MCP73831) sets 4.20 V ±0.75%. A 3.3 kΩ resistor selects 303 mA. Precharge is about 30 mA and termination is about 23 mA. |

At 5 V in and 3.7 V on BAT, U2 dissipates about 0.39 W. U2 lowers the current when it gets too hot. Fern can't measure the cell's temperature, so charge it indoors at 5–40 °C within the pack maker's limits, with a USB charger you trust, and stay in the room. A full charge takes longer than the ideal 3.3 hours of constant current.

## Supply, radio and USB

The [ESP32-C3 module](https://documentation.espressif.com/esp32-c3-wroom-02_datasheet_en.pdf) needs 3.0–3.6 V and a supply capable of at least 500 mA. The antenna extends 6 mm beyond the board. The [case drawing inputs](CASE-INTERFACE.md) keep metal and the cell away from it.

| Circuit | Design choice |
|---|---|
| U3 | The RT9080 supplies 3.3 V at up to 600 mA. Its 0.53 V maximum dropout at 600 mA implies 3.53 V loaded for a 3.0 V rail by this estimate. The 3.60 V radio threshold assumes modest cell sag. |
| C1–C7 | The charger, regulator and radio have local 10 µF reservoirs. C1 and C2 each need at least 4.7 µF effective capacitance under bias. C5 and C7 add 100 nF bypasses. |
| SW1 and EN | R4 and C8 delay enable by about 10 ms. R5–R7 bias the boot straps. WAKE grounds IO4 and IO9 for wake or ROM download. |
| J1 and D2 | Each CC pin has its own 5.1 kΩ pull-down. [D2](https://www.st.com/resource/en/datasheet/usblc6-2.pdf) protects both data lines. Each has 22 Ω in series. Use a regulated 5 V source rated for at least 500 mA. Fern has no PD negotiation. |
| Q5 and D1 | R23 (10 kΩ) discharges VBUS after firmware turns off the USB pull-up. Q5 then reports cable presence as a low on IO5. Q6 lets the charger light D1. Q7 drives the same light on battery. |

## Measurements

Firmware reads the sensors before starting Wi-Fi. R8 and R9 pull the two 100 kHz I²C lines up through 3.3 kΩ each. C9 and C12 bypass the sensors.

| Channel | Signal path |
|---|---|
| Soil | Q3 and Q4 switch BAT to J3. R21 drops about 110 mV at the [SEN0193](https://www.dfrobot.com/product-1385.html) nominal 5 mA. The probe needs at least 3.3 V. R10 and R11 are each 100 kΩ. Together they present 200 kΩ to its detector and halve the loaded output. C10 filters the ADC input. Fern sends no soil percentage on USB power, because it comes out of the pot to charge. |
| Cell | Two 1 MΩ resistors halve BAT. C11 gives a 50 ms time constant. Referred to BAT, divider tolerance, [ADC error and pin leakage](https://documentation.espressif.com/esp32-c3_datasheet_en.pdf#page=57) contribute about 42, 70 and 50 mV respectively, or about ±0.16 V together. |
| Air | The [SHT40-AD1F](https://sensirion.com/media/documents/33FD6951/6555C40E/Sensirion_Datasheet_SHT4x.pdf) sits on a slotted corner. In the case it has a small chamber that is open at the bottom. Just above the soil the air is damper, and often cooler, than in the rest of the room. Fern sends no air readings on USB power, for 15 minutes after it, and for 15 minutes after a cold start, because it may just have been charged. |
| Light | The top-facing [VEML7700-TT](https://www.vishay.com/docs/84286/veml7700.pdf) starts at one-eighth gain. Firmware increases sensitivity in dim light and corrects bright readings. It doesn't correct for the printed window, so use the value to compare days and places, not as an exact lux value. The sensor looks out of the front, so turn the front to the window. |

The probe itself must be the real [SEN0193](https://www.dfrobot.com/product-1385.html), or one with the same timer chip (TLC555) and the same two notches. Some copies have an NE555, which needs at least 4.5 V. The cable that comes with the probe doesn't fit J3: one end is a socket for Arduino pins. J3 has G, V and S on pins 1, 2 and 3, for −, + and A on the probe. The [README](README.md) shows how to make the cable and check it.

## Case and water

The back is one piece with the roof, and the roof reaches 3.4 mm over the front. A channel behind the front's edge catches what runs in there and lets it out at the bottom. The two clips and the slot to open them lie in that channel. The window and the soft button are glued in, and the light shines through a closed, thin spot. All other openings are in the bottom. The side bay with the probe has a drain of its own, and the battery lies behind closed ribs.

So the case is splash-resistant by design, not waterproof. The probe is the weak place: seal its cut edges and its small parts with varnish, and keep the case 15 mm above the soil. That leaves about 57 of the 72 mm of blade below the case for the soil.

<div style="break-before: page"></div>

## Energy and run time

The estimate reserves 300 mAh of the nominal 1,000 mAh for voltage cutoff, aging, self-discharge and margin. At 4.2 V, R17, R18 and the cell divider draw about 8.9, 4.2 and 2.1 µA. Allow 5 µA for the sleeping module, 2 µA for the charger, 4.1 µA for the regulator, 1.5 µA for the sensors and 2 µA for the clamp. Allow another 30 µA for the pack, flash, pins and leakage. The model counts 60 µA throughout each 900 s cycle. Dividing the active charge by 900 s and adding this sleep current gives the mean current.

The [timing model](FIRMWARE.md#deadlines-feedback-and-charge) assumes a local broker and a cached network. A normal report takes 2.2 seconds from wake to sleep. It includes 0.80 s at 35 mA for startup and sensing, 1.25 s at 100 mA for network setup and acknowledgements, 0.10 s at 345 mA for transmit bursts and 0.05 s at 30 mA for feedback. The [module current tables](https://documentation.espressif.com/esp32-c3-wroom-02_datasheet_en.pdf#page=24) provide the radio and sleep reference values.

| Network conditions | Active charge per cycle | Mean cell current | Time on 700 mAh |
|---|---:|---:|---:|
| A local broker acknowledges each report. | 189 mA·s | 270 µA | 108 days |
| A weak link needs 6.4 s of radio time. | 755 mA·s | 899 µA | 32 days |
| The router stays down and Fern tries every eighth sample. | 116 mA·s | 189 µA | 154 days |

A normal wake uses about 0.70 J at 3.7 V. Sixty days at this rate use 389 mAh. Each extra second at 100 mA per cycle adds 111 µA to the mean current. When the router is down, Fern still samples every 15 minutes. It limits each connection attempt to seven seconds and eventually waits two hours between attempts. No reports reach the broker during that time. Setup, extra button presses and USB operation fall outside these estimates.

## For the next revision

- Move the USB-C port to a side that stays dry, so that Fern can stay in its pot while it charges.
- Limit the current to the probe to about 40 mA. A short circuit in a wet probe now draws about 190 mA. That puts 0.8 W into R21, which is made for 0.1 W, for 0.2 seconds at every reading.
- Measure the cell's temperature, and stop charging below 5 °C and above 40 °C.
- Find out how much the USB port can give before charging with 300 mA. An old computer port may allow only 100 mA.
- Leave more margin at the cut-off voltage, or measure the cell more exactly. The reading can be 0.16 V too high, and then the probe gets hardly more than the 3.3 V it needs.
- Put the two USB resistors, R13 and R14, right beside the module, and run the two data lines over unbroken ground.
- Block a reversed pack on USB power as well.
