# Air dial, revision 0.7: design notes

Claude designed this board with SheetsData, and other Claude sessions reviewed it. It's a design example and hasn't been built yet. AI can make mistakes, so use it at your own risk.

## Requirements

**What it is.** A round light for the desk, 69 mm across and 24 mm high, on a USB-C cable. A dial of 21 lights shows how stale the air is: every light is 100 ppm of CO2, from 400 to 2400. Green below 1000 ppm, amber from 1000, red from 2000: the three bands of the German environment agency (UBA guideline values, 2008). The length of the dial says the same as its colour, so it also works for people who can't tell red from green.

**What it does.** The firmware's rules are tested on a computer.
- Works on its own as soon as it has power. No account, no app, no network needed.
- The lid is the button: press for brightness (day, evening, off), hold it for three seconds to set the height above sea level and Wi-Fi, hold it while plugging in and let go after a few seconds to load firmware. If it jams, the light still works and shows it.
- It never shows an old or an unbelievable number. If the sensor doesn't answer for 20 seconds, repeats the same three values for a quarter of an hour, or reads less than outdoor air can have, the arc goes out and one light blinks. If the program itself hangs, the light restarts.
- **Blue asks for fresh air.** In a room that hasn't been aired for a week the first light turns blue: see "Calibration" below.
- **A USB-C port that offers 1.5 A or more** says so on its CC contacts, and the light reads it: then it starts at once, runs for ever, also while the computer sleeps, and the radio never stops the sensor.
- On any other computer's port it goes dark when the computer goes to sleep: lights, radio and sensor off, by calculation 13 to 22 mA, and back within seconds when the computer wakes. The USB rules allow a sleeping computer's device only 2.5 mA. The module could do that in light sleep, but it would leave the USB and never notice that the computer is awake again (`calc/power.txt`). It can only know all this if it has seen the computer awake: plugged into such a port of a computer that already sleeps, it takes it for a charger and keeps running.
- With Wi-Fi: a small page on the device itself, and values for a home system. The radio may be off for good. Bluetooth isn't used.

**Limits**

| | |
|---|---|
| Accuracy (SCD4x v1.7, p.3) | ±(50 ppm + 2.5 %) up to 1000 ppm, so ±75 ppm at 1000: less than one light. ±(50 ppm + 3 %) up to 2000: ±110 ppm, about one light. ±(40 ppm + 5 %) above: ±160 ppm at 2400 |
| Speed (p.3) | 63 % of a step in 60 s at best; the case must not make it slower |
| Calibration (p.13–14, p.21–22) | The sensor corrects itself: it takes the freshest air of 156 hours of measuring for outdoor air, 430 ppm today. In a room that is never aired that would slowly turn stale air into "good" air. So the firmware counts the hours since it last saw less than 580 ppm for three minutes, switches self-calibration off after 144, and asks for a window with a blue light after 168. If that doesn't help, the set-up page has a calibration in fresh air: five quiet minutes at an open window |
| Height above sea level (p.11–12) | must be set. Without it the light reads about 1 % too low for every 100 m, by the gas law |
| Surroundings | a dry room, 5 to 35 °C, not in the sun. By our calculation the sensor is about 12 °C warmer than the room, 15 at most while the radio listens, and it may be at 60 °C at most (p.4). The case has openings for the air, so no drinks, steam or rain. Not a safety device: Sensirion rules that out |
| Supply | any phone charger with 5 V and at least 1 A, or a USB-C port that offers 1.5 A or 3 A, as most newer laptops have. An older port gives 500 mA: everything together takes 468 mA at most, and the firmware keeps the sensor still while the radio joins a network, which leaves 325. **Not a hub without a supply of its own:** it may give only 100 mA. After plugging in, the light draws 102 to 137 mA for a millisecond, then waits with lights, sensor and radio until it knows the port: a fifth of a second if the port offers 1.5 A, a second at a computer, two seconds at a charger. It can't know whether a computer has *accepted* it: the module's USB part doesn't tell the firmware |

**Power budget** (mA from USB, port at 4.5 V, fuse at its worst; `calc/power.py`)

| | mA |
|---|---|
| At night, dial off | **47** (at 5 V) |
| Radio connected, 5 green lights | **about 85** (0.4 W, at 5 V) |
| Radio sending without a break, sensor resting | 281 |
| Sensor at its peak (up to 0.4 s in every 5), radio listening | 325 |
| **Both at once, for as long as they like** | **468** |
| Where the limiter behind the plug cuts in | 908 to 1081 |
| What a USB 2.0 port gives | 500 |

**What follows from this**
1. A current limiter right behind the plug, set to about 1 A. It is there for a fault and for a gentle start, and never cuts in otherwise. **It doesn't keep the light below 500 mA; what the parts take does**, with 32 mA to spare. So 802.11b stays off and the radio at 15 dBm: at 19 dBm it would be 524 mA. It doesn't catch the first millionths of a second: when you plug in, the small capacitors before it charge with a short peak of a few amperes, and a short circuit before the limiter is left to the fuse and the charger.
2. The radio gets a switching regulator. With a plain one, radio and sensor alone would need 587 mA.
3. Radio and sensor may work at the same time. With the port at 4.5 V and every part at its worst, 5V stays at 4.35 V; the switching regulator needs 4.0 V. Revision 0.6 had its limiter at 0.4 A, sank to 3.74 V there even with a reservoir of 330 µF, and relied on the firmware to keep the two apart. That reservoir, its diode and its resistor are gone.
4. The lights share 50 mA on average. For a moment they draw 170 mA, because each switches fully on and off a thousand times a second; 100 µF beside them covers that: 4.29 V at worst, 4.20 V while radio and sensor are both busy; they need 3.5 V. All 21 in red give about 0.6 candela, about 300 cd/m² behind white plastic, like a computer screen.
5. Firmware switches 802.11b off and limits the transmit power to 15 dBm, for Bluetooth too. The datasheet gives no current for the older modes at that power: **measure this on the first board.**

## Design rules

Each rule has its source and the number we use. Page numbers are those of the maker's datasheet. **SD** = read through SheetsData, **out** = read in the maker's own document, **own** = our own choice or calculation. The sums are in `calc/`: `power.py`, `impedance.py`, `geometry.py`, `chamber.py`, each with its output as `.txt`.

### 1. Supply

| # | Rule | Source | What we use |
|---|---|---|---|
| P1 | The radio's supply must deliver at least 0.5 A at 3.0–3.6 V | ESP32-C6-MINI-1 p.26 (SD) | 1 A regulator, 3.327 V. With 1 % resistors and ±1.25 % reference: 3.24 to 3.42 V |
| P2 | Output: 10 µH, 22 µF, 69.8 k over 22.1 k | LMR54410 p.19, Table 8-1 (SD) | the same. V = 0.8 × (1 + 69.8 / 22.1) |
| P3 | Input: 2.2 µF plus 100 nF directly at VIN and GND | LMR54410 p.22, p.25 (SD) | both on U3's side, at the end of the chip: C2 (100 nF) first, C1 behind it. Their ground runs straight under the chip to pin 2: 2.7 mm of copper from VIN to C2 and 2.9 mm back (0.6: the way back went round through the plane). The loop has 0.69 nH at 100 MHz with the capacitors, 0.79 before (`solver/`) |
| P4 | Inductor must saturate above the highest current limit | LMR54410 p.21; limit 1.9 A p.6; inductor 1.95 A p.12 (SD) | margin only 3 %, but our real peak is 0.44 A |
| P5 | Switch node short; feedback resistors at the FB pin, away from switch node and inductor; ground plane below | LMR54410 p.25–26 (SD) | switch node under 5 mm long, R7 and R8 within 3 mm of pin 3, 4.7 mm from the switch node |
| P6 | Module: 22 µF and 100 nF at pin 3 | ESP32-C6-MINI-1 p.40 (SD) | C16, C17 on the top side straight above pin 3, two vias each, within 3 mm |
| P7 | The sensor's supply must not move more than 30 mV because of other loads; own LDO recommended | SCD4x v1.7 p.4, p.5 (out) | U4 (TPS7A2033) feeds the sensor and its two pull-ups, nothing else. It passes 0.002 to 0.003 % at 1 kHz and at most 0.1 % at 100 kHz, typical figures with 1 V of headroom (p.7). At worst the headroom is now 1.05 V, so they hold: a dip of 0.1 V on 5V becomes 0.1 mV. Measure at TP8. |
| P8 | Sensor peak 205 mA must be available | SCD4x v1.7 p.4 (SD) | 300 mA LDO, limit 360 mA at least; needs 0.145 V at 300 mA (TPS7A20 p.6–7, SD), so it holds 3.3 V down to about 3.5 V on 5V, with full accuracy from 3.6 V. |
| P9 | VDD and VDDH joined close to the sensor | SCD4x v1.7 p.5 (SD) | on the island. The two pins are 8 mm apart, on opposite sides of the sensor |
| P10 | The LDO must be made for ceramic capacitors | TPS7A20 p.5: 1 to 200 µF, up to 100 mΩ; p.27: ceramic recommended (SD) | C10, C12 (10 µF each), C11. No bypass capacitor needed (p.23). The SPX3819 of stage 1 names only aluminium and tantalum (its p.7). |
| P11 | Little current before the computer has accepted the device; at most 10 µF at the plug, otherwise limit the inrush | TPS2553 p.23–24, on the USB rules (SD); USB 2.0 §7.2.4.1 | 9.6 µF before U8. Rail and U3 start together: **102 to 137 mA for about 1 ms** with the typical ramp times, 3 to 41 µC above 100 mA; USB's yardstick is 50 µC. Lights, sensor and radio stay off. |
| P12 | Plugging in rings: a 1 to 2 µH cable into bare ceramic capacitors reaches 8.4 to 10.2 V | own, `calc/power.py` | F1 (0.04 Ω or more) and the damper 1 Ω + 9.4 µF: 5.5 to 5.9 V; 6.25 V with a cable of 0.05 Ω; 6.87 V if one of C5 and C6 is missing. U8 may see 7 V (TPS2553 p.5). |
| P13 | The limiter must let everything through at once, and hold a fault | `calc/power.py`; TPS2553 p.21 Table 9-2 (SD) | U8 with 26.1 kΩ: 908 / 989 / 1081 mA. 440 mA more than the light ever needs. U8 may carry 1.2 A (p.5). |
| P14 | What the light takes must stay below the 500 mA of a USB 2.0 port | `calc/power.py` | 468 mA at most, port at 4.5 V, fuse at its worst, radio at 15 dBm. |
| P15 | U3 must get 4.0 V | LMR54410 p.7 (SD) | 4.35 V at worst with the port at 4.5 V; it holds until the plug sinks to 4.15 V. |
| P16 | A fault between plug and limiter must not last | own | F1: holds 1.5 A, 1.1 A at 60 °C, opens at 3 A, 8 V, 0.12 Ω at most (1206L p.1–2, SD). It is a slow fuse that works by heat, 0.3 s at 8 A: the charger's own protection comes first. |
| P17 | R1 must survive every plug-in | Vishay 20043 p.5: about 200 W for 10 µs (out) | 15 W, 74 µJ (`calc/power.py`). |
| P18 | Clean restart after a dip or a quick unplugging | Espressif schematic checklist (out) | U9 at 2.89 to 2.97 V, 140 ms (APX803S p.3, SD). Not the 3.08 V version: our supply may be 3.24 V and dips 46 mV when the radio starts. Between 2.97 and 3.0 V the module is just below its own minimum and U9 doesn't act yet. |

P12 assumes that C5 and C6 keep 55 % of their value at 5.5 V. **Check with an oscilloscope on the first board.**

**What the port offers.** A USB-C port pulls one CC contact up, and the voltage across our 5.1 kΩ says how much it gives: 0.25 to 0.61 V the USB standard, 0.70 to 1.16 V 1.5 A, 1.31 to 2.04 V 3 A (TUSB320 p.6). R24 and R25 (47 kΩ) lead both contacts to IO4 and IO5, C45 and C46 (100 nF) keep the messages of USB Power Delivery out. Above 0.66 V for a fifth of a second the light believes it; below for 30 ms, no longer. The converter is off by 12 mV at most up to 1.3 V (ESP32-C6 datasheet v1.6 p.66), the nearest limit is 40 mV away. An ordinary A-to-C cable always says "the USB standard", also at a strong charger. Some bad ones claim 3 A at any port. That does no harm here: all of the light together stays below 500 mA.

**A short on a running board.** If somebody shorts 5V on the bench while the board runs, U8 needs about 2 µs to cut in (p.7). The current in the cable then swings VBUS above the 7 V that U8 may see, to 7.6–8.8 V in a simulation. It doesn't happen in the case. Plugging in with the short already there is gentle. So never touch TP10 with a grounded probe.

### 2. Lights

| # | Rule | Source | What we use |
|---|---|---|---|
| L1 | Supply 3.5–5.5 V, 5 mA per colour, 0.5 mA idle, **each colour fully on or off 1000 times a second** | SK6805-EC20 p.6 (SD) | 16 amber lights in step: 170 mA for a moment, 50 mA on average. C44 (100 µF) feeds the peaks: 4.29 V at worst, 4.20 V while radio and sensor are both busy; without it 3.0 V. |
| L2 | A "1" on the data line needs 0.6 × VDD | SK6805-EC20 p.6 (SD) | 3.30 V at 5.5 V supply; the C6 guarantees 0.8 × 3.3 = 2.64 V (p.26). So a level shifter |
| L3 | The shifter must accept 2.64 V | SN74LV1T34 SCLS743E p.6: 2.11 V (out) | 0.53 V margin |
| L4 | One capacitor at every light; about 500 Ω in the data line | SK6805-EC20 p.9 (SD) | 100 nF each, 470 Ω at the first |
| L5 | What lasts stays below about 150 mA, also if the firmware has a fault | TPS2553 p.7: 210 kΩ gives 110 / 130 / 150 mA (SD) | R9 within 3 mm of pin 5 (p.25). The 1 % resistor adds about 1 %. C44 fills in 5.4 ms; U5 may report a fault after 3 ms (p.7), so the firmware ignores it for 20 ms |
| L6 | Firmware limit well below the switch's lowest limit | own | 50 mA on average (it was 90). |
| L7 | Off during start-up: the control pin must not be pulled up at reset | Espressif schematic checklist, table of pin states (out) | IO3; IO18 to IO23 *are* pulled up at reset, 45 kΩ (p.26) against 10 kΩ would still be safe, 100 kΩ would not |
| L8 | Pads 0.8 × 0.7 mm, 0.5 mm apart | SK6805-EC20 p.5 (out) | own footprint |
| L10 | C44 beside U5; the lights' supply is a band round the whole dial, C14 and C15 at its two ends | own | band 0.5 mm wide at radius 25.4 mm, between the screw posts and the light capacitors |
| L11 | A black board must not cost light | own, `calc/chamber.py` | black alone would swallow about a quarter of what leaves the ring; white print round the lights brings the loss down to an eighth, so it wins back about half. The case's inner walls and the ring do the rest: print them in white |
| L9 | Dots blend when the plastic is at least one light spacing away | own, rule of thumb | 8.0 mm above lights that are 6.3 mm apart. The end of the arc fades over about three lights |

### 3. USB

| # | Rule | Source | What we use |
|---|---|---|---|
| U1 | 5.1 kΩ from each CC pin to ground, one resistor each | STUSB4500 p.29 (SD) | R3, R4 |
| U2 | 90 Ω differential ±10 %, parallel, equal length, few vias, unbroken ground below, ground beside it | Espressif PCB layout guide, USB (out) | see below. No vias, all on the underside |
| U3 | Protection part between plug and chip, tracks run *through* its pins; 100 nF at its supply pin | USBLC6-2 p.5, p.8 (SD) | U7 5 mm behind the plug, C7 1.9 mm from its pin 5, a via to ground at pin 2. Its two channels are used so that D- and D+ never cross |
| U4 | Series resistors close to the module, 22 or 33 Ω to start with | Espressif schematic checklist, USB (out) | 22 Ω. The optional capacitors are left out: U7 already adds 2.5 pF (p.2) |
| U6 | Clamps at the two CC contacts, close to the plug | own | D23, D24 (5 V, 14 V at 12 A, 45 pF at most: PESD5V0S1BL p.6, SD), 4.5 mm behind the contacts and before R24 and R25. U7 does the same for D+, D- and VBUS. |
| U5 | Length difference | own | 2.9 mm from one side of the plug, 4.6 mm from the other (17 and 26 ps). At 12 Mbit/s that doesn't matter |

**Impedance.** JLCPCB stack-up **JLC04161H-7628**, 1.6 mm, four layers (jlcpcb.com/impedance, 26 December 2026):

| Layer | Thickness | Use |
|---|---|---|
| L1 copper | 0.035 mm | lights, button, ground |
| Prepreg 7628, εr 4.4 | 0.2104 mm | |
| L2 copper | 0.0152 mm | ground, unbroken |
| Core, εr 4.6 | 1.065 mm | |
| L3 copper | 0.0152 mm | 3.3 V and 5 V; **ground under the USB pair** |
| Prepreg 7628, εr 4.4 | 0.2104 mm | |
| L4 copper | 0.035 mm | module, sensor, supplies, USB pair |

Track **0.25 mm, gap 0.20 mm**, ground copper 0.25 mm beside it: **91.3 Ω** (own field solver, solder mask included). The solver was checked on a single 0.36 mm track: 49.6 Ω, the IPC-2141 formula gives 49.1 Ω. JLCPCB's own calculator wasn't used; compare before ordering.

At 12 Mbit/s (ESP32-C6-MINI-1 p.20) a pair of 48 mm would also work at another impedance. We follow the rule because it's free.

### 4. Antenna

| # | Rule | Source | What we use |
|---|---|---|---|
| A1 | Antenna outside the board | Espressif PCB layout guide, "Positioning a Module" (out) | the board ends at the antenna line, y = −25.2 mm |
| A2 | Feed point at a corner of the board, at most 2 mm of board beside it | same, clearance figure | 1.5 mm. The board steps back 5.5 mm beside the tongue. **A compromise:** a full corner isn't possible on a round board |
| A3 | At least 15 mm free on the other side, and in all directions inside the case | same | lights 15.7 mm, screws 18.8 mm, USB plug 49 mm. On the board's own side it's closer: C16 and C17 are 3.2 mm from the antenna's line. The case wall is 0.5 mm away |
| A4 | No copper under the 5.4 mm antenna area, on any layer | ESP32-C6-MINI-1 p.44 (SD) | nothing there, not even board |
| A5 | Much ground copper and many vias near the antenna | Espressif guide (out) | a row of vias in front of the module and along the tongue; ground on all four layers along its edge |
| A6 | USB as far from the antenna as possible | Espressif guide (out) | opposite side of the board |

### 5. Sensor

| # | Rule | Source | What we use |
|---|---|---|---|
| S1 | In the lowest, coolest part of the device | SCD4x design-in guide p.1, p.2 (out) | underside, facing down, 22 mm from the regulator |
| S2 | A slit in the board against heat | same, p.3 | 1.5 mm slot all round, one bridge 5 mm wide (JLCPCB minimum 1.0 mm). Heat path 70 K/W instead of 0.8 K/W with copper all round (simple one-dimensional estimate) |
| S3 | Only what must cross the bridge | own | four tracks: ground and supply 0.5 mm, SDA and SCL 0.2 mm. No planes. Drop 2 mV at 205 mA |
| S4 | Large opening close by, little trapped air, sealed from the inside of the case | same, p.2 | opening 9.5 mm; printed collar 0.4 mm round its cap, ending 0.4 mm short of its edge. Four supports in the base end 0.2 mm under the board, so a press on the lid never puts the sensor on the collar |
| S9 | No foam, glue or strongly smelling plastic near the sensor; fit it after everything else has cured | Handling Instructions SCD4x v2.0, p.3–5 (out) | PETG (body and ring also PLA), printed parts aired for some days, no glue in the case. |
| S5 | No draught, no direct sun, no vibration from the board | same, p.3–4 | faces the desk, 3 mm feet. The bridge is not soft: a press on the lid reaches the sensor, so the firmware drops the reading during a press. |
| S6 | Pull-ups to the sensor's supply, 10 kΩ as an example | SCD4x v1.7 p.5 (SD) | 5.1 kΩ: at 30 pF 0.13 µs rise time, 0.3 µs allowed at 400 kHz |
| S7 | "Do not connect" pads go to pads that lead nowhere | SCD4x v1.7 p.5 (out) | 14 pads |
| S8 | 0.6 mm round area at the relief hole free of solder and flux | SCD4x v1.7 p.24 (out) | rule area in our footprint; pads 1.5 × 0.8 mm from figure 4. KiCad's are 1.9 mm long and reach into it. |
| S10 | Supply on only when the module says so | own; TPS7A20 p.4, p.7 (SD) | IO0, 10 kΩ to ground. A stuck sensor can be restarted; its pull-ups can't feed an unpowered module. |
| S11 | The light warms its own sensor: take that off | own, `calc/warmth.py` | about 12 °C once everything is warm, by calculation, between 9 and 17. It moves with the lights (14 °C for each watt in the ring: 3.4 °C from dark to full) and a little with the radio. CO2 doesn't depend on it, temperature and humidity do. The firmware follows both with a lag of ten minutes; one comparison with a thermometer sets the rest. |

### 6. Start-up and programming

| # | Rule | Source | What we use |
|---|---|---|---|
| B1 | EN must not float; 10 kΩ and 1 µF | ESP32-C6-MINI-1 p.11, p.40 (SD) | R15, C18 and the reset chip U9 (P18). R21 (470 Ω) keeps C18's current at 7 mA, U9 takes 20 mA (p.2) |
| B2 | To load firmware: IO9 low **and** IO8 high | p.13, Table 4-3 (SD) | 10 kΩ up on both. IO9 has only a test pad: the module loads over USB by itself, and joining TP4 with TP1 is the way back in |
| B6 | A jammed lid must not stop the light | own | button on IO14, an ordinary pin; the firmware shows a held button. The lid's plunger ends 0.4 mm above the button. After the click the lid can go 0.45 mm further, then it stands on a foot of its own; until then the plunger's beam gives way (4.5 N/mm, by our finite-element model), so the button gets about 2 N, and about 5.5 N if somebody leans on the lid with 5 kg. Its maker allows 30 N (B3U p.1). `reports/case-fit.txt` has the tolerances. |
| B3 | No large capacitor on IO9 | Espressif schematic checklist (out) | none |
| B4 | IO15, IO4, IO5 also matter at reset, but not for us: IO4 and IO5 only choose an edge for SDIO | p.12, p.15 (SD) | IO15 not connected, CC on the other two; no eFuse is burnt |
| B5 | A way in if USB fails, and points to measure at | own | 13 pads: TX, RX, EN, BOOT, ground twice, all five supplies, SDA, SCL. |
| B7 | 499 Ω in the serial output against interference | Espressif schematic checklist, UART (out) | R23, 470 Ω, beside pin 31. |
| B8 | The firmware must know the board | own | IO23 goes to ground from 0.7 on. On 0.6 it is open. The firmware pulls it up for a moment and looks; it is never an output. |

### 7. Heat

| Part | Loss | Rise | Source |
|---|---|---|---|
| U3 at 316 mA | 142 mW at 88 % | +11 °C at 80 °C/W, +25 °C at 173 °C/W | LMR54410 p.5, p.8 |
| a linear regulator instead | 695 mW | +130 °C and more in SOT-23 | why we don't |
| U4, average 18 mA | 40 mW | +7 °C at 187 °C/W | TPS7A20 p.6 |
| U4 at 205 mA, if that lasted | 451 mW | +84 °C; stays below 125 °C up to 41 °C room | same |
| U8 into a short circuit | 5.9 W | shuts itself down from 135 °C | TPS2553 p.6, p.7 |
| F1 | 27 mW at 0.47 A | | 1206L p.1 |
| All 21 lights | 0.25 W together | 12 mW each | own |

The 88 % is a guess on the safe side: the datasheet's curve starts at 8 V input, not 5 V (90–92 % there).

Inside the closed case, room at 40 °C, by `calc/warmth.py`: the chips stay below 61 °C with the radio listening, and below 84 °C if it sent without a break; they may have 125 °C.

### 8. Soldering

| # | Rule | Source |
|---|---|---|
| M1 | Module: one pass only, peak 235–250 °C | ESP32-C6-MINI-1 p.46 (SD) |
| M2 | Sensor: one pass only, 245 °C at most, no vapour phase, no washing, no extra flux | SCD4x v1.7 p.26 (out) |
| M3 | Lights: tested at 260 °C twice | SK6805-EC20 p.12 (SD) |
| M4 | **So: top side first, underside last. Peak 235–240 °C, never above 245 °C, measured on the sensor's cap** | follows |
| M5 | Time: sensor under 60 s above 220 °C and under 30 s at the peak; module 60–90 s above 217 °C. The sensor's figures are limits, the module's a recommended profile, so the sensor wins: **55–60 s above 217 °C** | SCD4x v1.7 p.26, Table 41 (out); module p.46 (SD) |
| M6 | Bake if opened too long: lights level 4 (72 h), module level 3 (168 h), sensor level 1. Second side within 72 h of opening the lights | SK6805 p.3; p.46; v1.7 p.4 |
| M7 | No washing (sensor, button), no ultrasonic bath (module) | v1.7 p.26; B3U p.1; module p.47 |
| M9 | Paste under the module: too much lifts it, so nine windows of 1.12 mm on nine pads of 1.45 mm, 60 %; vias between the pads, not in them. | module p.40 (SD) |
| M8 | Gold finish (ENIG): flat pads for sensor, module and lights | own |

JLCPCB publishes two ovens (jlcpcb.com/capabilities/pcb-assembly-capabilities, 26 December 2026): *Economic* 255 ±5 °C, one side only, and *Standard* **240 ±5 °C**, both sides. An older help page of theirs says 245 ±5 °C. Only Standard fits. The order note is the note for the assembler.

**Frame.** Standard needs at least 70 × 70 mm, rails of 5 mm or more, and fiducials. Our board is 62 mm: it goes into a frame of our own with 5 mm rails **on all four sides**, 2 mm tooling holes, 1 mm fiducials 3.85 mm from the edge, and four break-off tabs. Two of them are 1.4 mm from two lights: cut all four, don't snap them.

### 9. Distances for the layout

| What | Number | Maker's minimum (jlcpcb.com/capabilities) |
|---|---|---|
| Track and gap, signals | 0.15 / 0.15 mm | 0.09 mm (3.5 mil) |
| Supply tracks | 0.4 to 0.8 mm on L4 (0.8 from the plug to the fuse), short pieces 0.3 mm; planes on L3: 5 V left, 3.3 V right, ground under the USB pair and the regulator | |
| Mask bridge between pads, black mask | narrowest gap 0.20 mm | 0.13 mm |
| Vias | 0.3 mm hole, 0.6 mm pad (0.5 mm under the module) | 0.15 / 0.25 mm |
| Copper to board edge and slot | 0.5 mm; 0.3 mm at the module's outer pads | 0.2 mm |
| Slot | 1.5 mm | 1.0 mm |
| Light pads to USB pins | 0.60 mm | |
| Light pads to board edge | 0.55 mm | 0.2 mm, routed ±0.2 mm |
| Screws | four M2 x 6, 2.2 mm holes, heads 4.4 mm wide at most | |

## What the reviews added

Net list, schematic, placement and routing were each reviewed against the makers' datasheets.

| Review | Checked | What it added |
|---|---|---|
| Net list | all 207 pins, all 58 resistors and capacitors | a fuse behind the plug, a reset chip that holds the module until its supply is steady, a regulator for the sensor that is made for ceramic capacitors, 100 µF beside the lights, the button on an ordinary pin so that a jammed lid can't stop the light |
| Schematic | all 214 pins, the limits of every new part | the sensor may draw 205 mA for 0.4 s at a time, so the firmware keeps long sending away from it; a test pad for the reservoir |
| Placement | 33 distances, a trial routing of the whole board | every test pad beside the tracks it measures, wide ground contact under the regulator, ground along the antenna's edge, a table of how the factory's library turns each part |
| Routing and files | 368 of 368 pins, and the copper joined again from the Gerber files alone: no break, no short | the angles of the underside in the placement file count as seen from below, the way two established KiCad exporters write them for JLCPCB, and the white marks on the board have the last word; all four tabs of the frame are cut, not snapped |
| Revision 0.7 | schematic, placement and routing, each by somebody who got only the files | the C1 and C2 loop measured against 0.6, a support of the case kept clear of the test pad TP9, rules that guard the screw posts, the supports and the USB pair. For the firmware: 81 faults planted by somebody else, and a test for each that matters |

## Changes

| | |
|---|---|
| **0.7, 1 January 2027** | **Radio and sensor may work together:** limiter about 1 A (R2), larger fuse (F1), more damping (C5, C6); reservoir C42 with R19, D22 and TP13 gone. **The light reads what the port offers** (R24, R25, C45, C46, IO4, IO5), with clamps at both CC contacts (D23, D24). C1 and C2 at the end of U3, their ground straight under it. IO23 tells the revision. USB socket with tabs of 1.20 mm (USB4105-GF-A-120). TP9 out from under a support of the case. The SheetsData logo on the front. Firmware 0.3.0, a case to match, and the files for the factory in this folder. Outline, holes, lights, sensor, button and plug are where they were. |
| 0.6, fifth issue, 27 December 2026 | Case: the base clips on, the board hangs in the body on four screws M2 x 6, the lid is held from inside, the scale is on the rim, and its source is in the download. Firmware 0.2.0: colours change at 1000 and 2000 ppm, the evening is darker at every value, a silent sensor shows as a fault, pages no longer stop the sensor, height above sea level is asked for, and a ready image is in the download. No change to schematic, board, Gerber files, parts and placement. |
| 0.6, fourth issue, 26 December 2026 | Firmware added. Its rules are tested on a computer. No change to schematic, board, Gerber files, parts and placement. |
| 0.6, third issue, 26 December 2026 | USB plug: USB4105-GF-A-060 instead of USB4105-GF-A, because that one isn't for sale at JLCPCB. Same maker's drawing, same pads, shell tabs 0.60 instead of 0.95 mm. The name changes in the drawing, the board file and the lists. **No net, no copper and no Gerber file changes.** |
| 0.6, second issue | Placement file: angles of the underside corrected. Order note: white marks decide, all four tabs are cut. Four sentences in the notes corrected. **No change to schematic, board and Gerber files.** |
| 0.6 | Black solder mask, white print round the lights |
| 0.5 | Board routed |
| 0.4 | After the review of the schematic: a test pad for the reservoir, a resistor in the serial output, four screw holes |
| 0.3 | After the review of the net list: fuse, reset chip, 100 µF for the lights, switched supply for the sensor, button on its own pin |

## Rules for the firmware

- *First lines:* pull-up of IO6 off (it would push 0.3 V into the unpowered sensor), count the start in flash, look at the button. Button held for one to nine seconds and let go: start the loader. Held longer: the lid is stuck, start as usual, and don't open the set-up. Never use IO12 and IO13 for anything but USB, and wait for the loader at every start with the button held: so the closed case can always be programmed.
- *After three starts within a minute* (a weak port, a hub without supply): radio off, dial on, one light blinks. No endless restarting.
- Radio, sensor and lights stay off until the port offers 1.5 A for a fifth of a second, or USB frames have been seen for a second, or two seconds have passed without any (a charger).
- 802.11b is switched off before Wi-Fi starts; transmit power 15 dBm at most, set after the start (the limit is lost otherwise). Bluetooth has the same limit, or stays off: at 19 dBm it draws 309 mA (module p.27).
- **Sensor and radio.** With an offer of 1.5 A or more they don't care about each other. Otherwise the sensor stops before the radio joins a network or sets up Wi-Fi: `stop_periodic_measurement`, then half a second, counted from the moment when the command has arrived. Pages and values leave while the sensor measures, in pieces of 240 bytes (0.47 ms), 25 ms apart. On revision 0.6 that is what keeps its supply up; on 0.7 it only keeps the light further below 500 mA.
- Lights: 50 mA on average, idle current included, by adding up the values before sending them. In the evening every light has an eighth of its value. The alarm line (LIMIT_N) is ignored for 20 ms after switching them on; after that it means dimming and a note in the log. It doesn't say which of the two limiters it was.
- The computer was there and then went quiet, and its port offers no more than the USB standard: lights, sensor and radio off. No light sleep: it takes the module off the USB (ESP-IDF 5.5.7 switches the pads off), and the computer's return would go unnoticed.
- A reading taken while the button is pressed is thrown away. A button held longer than 10 s shows as one blinking light.
- After 20 s without a reading, if the sensor doesn't start, or if it repeats all three values for a quarter of an hour or the same CO2 for an hour: no arc, the first light blinks, and `/values` says "sensor fault". Below 300 ppm: no arc at once, and after a minute the first light blinks blue.
- The main loop answers the watchdog; if it hangs for ten seconds, the chip restarts and the lights go dark. They would keep their last colour otherwise.
- Sensor: height above sea level must be set (it shifts the reading). While nobody has set it, the last light glows pale: at 1700 m a true 1150 ppm would read about 955 and look green.
- What the 580 ppm can't catch: a room whose freshest air of the week has 550 ppm counts as aired, and the sensor then takes that for 430. It reads 120 too low from then on, a little more than one light. So the README says: air until only one or two lights are left. The line can't be much lower, because an accurate sensor may be 61 off (p.3) and a city has more than 430.
- Calibration in fresh air is refused above 700 ppm, or if the last three minutes differ by more than 60. Sensirion wants the sensor to be at least five days old for it (SCD4x v1.7 p.3).
- If the radio keeps the air for a quarter of an hour, the chip restarts.
- The sensor's own temperature offset is 0, the firmware takes the warmth off itself. Self-calibration with 430 ppm as its target (SCD4x v1.7 p.14), a first period of 156 h instead of 44 (p.21), and off in a room that isn't aired. If it stops answering, its supply is switched off for a second.

**Test firmware, not written yet** (every board, two to three minutes): prints module number, starts and the reason of the last one; sensor on, address 0x62, serial number, self-test, off again; lights red, green, blue one after the other along the dial; waits for a press; looks for a known Wi-Fi network and prints its strength; sleeps on command; one line PASS or FAIL. Voltages by hand: TP10 within 0.1 V of TP9, TP2 3.24 to 3.42 V, TP8 3.3 V on and under 0.1 V off, TP7 equal to TP10 on.

**Taking the board out of its frame:** cut all four tabs with side cutters. At the back two lights are 1.4 mm away, at the front U9 1.2 mm and R18 1.7 mm. Top side down, brush the dust off, keep it out of the button (Omron) and off the sensor.

**First board only,** out of its case, on a surface that takes heat, from a bench supply set to 5 V and 1.5 A:
- *The two limiters.* Hold the module in reset (TP EN to ground), so that lights, sensor and radio stay off. Connect an electronic load to TP10 and ground **before** you switch the supply on, and raise it slowly: 5V should fold back between 0.91 and 1.08 A. Stop there, U8 gets hot. For U5 the firmware has to run and the lights have to be on but dark: 22 Ω, 2 W or more, from TP7 to ground should read 2.4 to 3.3 V.
- Radio without a break while the sensor measures.
- Plugging in and out within a second, also with a C-to-C cable.

## To measure on the first board

1. That 5 V doesn't dip or overshoot when plugged in, when the radio sends and when the lights pulse, and whether the lights pulse in step (oscilloscope on TP7, TP9, TP10).
2. The radio's real current at reduced power.
3. Radio range: the antenna sits at the front corner of a tongue, not at the corner of a large board, and close to the case wall. Compare signal strength with Espressif's own board at the same spot.
4. That the sensor reacts within a minute in its case (Sensirion's own test: breathe on it) and reads no more than 0.5 °C too warm after the offset is set.
5. That the dots blend into a ring, and that the brightness is pleasant.
6. That the sensor survived soldering: readings against a second meter after five days.
7. That a press of about 4 N clicks everywhere on the back half of the lid, and that the lid never holds the button down.
8. That it goes dark with the computer and comes back with it, and what it draws meanwhile. Also that no computer lets a quiet USB device sleep while it is awake itself: the light would go dark then.
9. That the sensor's supply stays within 30 mV while the radio sends (TP8).

## For the next revision

- Move the four screw holes outwards: looked at for 0.7 and left. The two at the back stand against the band that feeds the lights, and the case now gives each screw more than 4 mm of thread.
- A connector or a USB part that tells the firmware when a computer has accepted the device. The module's own USB part can't. It would matter only at a computer's port that offers no more than the USB standard.
- A clamp for VBUS that protects U8 when 5V is shorted on a running board.

## Footprints: ours, the maker's, KiCad's

"Largest difference" is the biggest deviation in position or size of any pad. All in millimetres.

| Footprint | Land pattern from | Compared with KiCad's | Largest difference | Result |
|---|---|---|---|---|
| SOT-23-6_TI_DBV0006A | TI DBV0006A, TPS2553 p.37 | Package_TO_SOT_SMD: SOT-23-6 | 0.225 (pad 6 width: ours 1.1, KiCad 1.325) | maker's pattern used; KiCad's pads reach further under the body |
| SOT-23-5_TI_DBV0005A | TI DBV0005A, SN74LV1T34 p.24 | Package_TO_SOT_SMD: SOT-23-5 | 0.225 (pad 5 width: ours 1.1, KiCad 1.325) | maker's pattern used; KiCad's pads reach further under the body |
| SOT-23-6L_ST | USBLC6-2 rev 7 p.13 | Package_TO_SOT_SMD: SOT-23-6 | 0.125 (pad 6 width: ours 1.2, KiCad 1.325) | maker's pattern used; KiCad's pads reach further under the body |
| SOT-23_Diodes | APX803S p.8 | Package_TO_SOT_SMD: SOT-23 | 0.575 (pad 3 width: ours 0.9, KiCad 1.475) | maker's pattern used; KiCad's pads are longer and lower |
| PTC_1206L | 1206L p.4 | Fuse: Fuse_1206_3216Metric | 0.25 (pad 2 width: ours 1, KiCad 1.25) | maker's pattern used |
| L_SWPA4030S | SWPA4030S p.4 | Inductor_SMD: L_Sunlord_SWPA4030S | none | the same |
| B3U-1000P | B3U p.1 | Button_Switch_SMD: SW_SPST_B3U-1000P | 0.1 (pad 2 width: ours 0.8, KiCad 0.9) | maker's 0.8 mm used, KiCad has 0.9 |
| SK6805-EC20 | SK6805-EC20 p.5 | LED_SMD: LED_WS2812B-2020_PLCC4_2.0x2.0mm | 0.265 (pad 4 x: ours 0.65, KiCad 0.915) | KiCad's belongs to another light (WS2812B-2020) with other pin numbers: not used |
| SCD4x | SCD4x v1.7 p.24 | Sensor: Sensirion_SCD4x-1EP_10.1x10.1mm_P1.25mm_EP4.8x4.8mm | 0.4 (pad 9 height: ours 1.5, KiCad 1.9) | KiCad follows an older edition: longer pads, no word about the relief hole; only one of the two has: separate paste openings |
| USB4105-GF-A | GCT drawing USB4105 B4 | KiCad's own, taken over | none | contact order B12/A1, B9/A4, B8, A5, B7, A6, A7, B6, A8, B5, B4/A9, B1/A12 also agrees (22 pads checked) |
| ESP32-C6-MINI-1 | ESP32-C6-MINI-1 p.44 | KiCad's own, taken over | none | the 15 mm free zone is drawn on our board instead (61 pads checked) |
| C_0402_1005Metric | chip 1.0 x 0.5 mm | KiCad's own, taken over | - | solder shows 0.26 mm at the end, 0.06 mm at the side, 0.05 mm inside |
| R_0402_1005Metric | chip 1.0 x 0.5 mm | KiCad's own, taken over | - | solder shows 0.28 mm at the end, 0.07 mm at the side, 0.01 mm inside |
| D_SOD-882 | body 1.0 x 0.6 mm | KiCad's own, taken over without its mark for pin 1 | - | two pads of 0.4 x 0.7 mm, 0.7 mm apart, as Nexperia draws them for SOD882 |
| C_0603_1608Metric | chip 1.6 x 0.8 mm | KiCad's own, taken over | - | solder shows 0.43 mm at the end, 0.07 mm at the side, 0.17 mm inside |
| C_0805_2012Metric | chip 2.0 x 1.25 mm | KiCad's own, taken over | - | solder shows 0.45 mm at the end, 0.10 mm at the side, 0.05 mm inside |
| R_0805_2012Metric | chip 2.0 x 1.25 mm | KiCad's own, taken over | - | solder shows 0.42 mm at the end, 0.07 mm at the side, 0.30 mm inside |
| CP_3528-21 | 3.5 x 2.8 mm, contacts 0.8 x 2.2: TPE p.1 | KiCad's own, taken over | - | solder shows 0.46 mm at the end, 0.09 mm at the side, 0.08 mm inside |

JLCPCB accepts IPC-7351B "medium" and "low" density only (terms of its assembly service). The chip parts are KiCad's medium-density patterns; the makers' patterns for the SOT-23 parts lie between medium and low.

Mask: openings as large as the pads (JLCPCB: 1:1 since June 2025); the sensor has 0.1 mm more on each side, as its maker draws it (1.7 x 1.0 opening on a 1.5 x 0.8 pad).

## Note for the assembler

*This goes with the order, in the field for remarks and as a file.*

**Board:** Air dial, revision 0.7. **Service:** JLCPCB Standard PCBA, both sides, 5 pieces. Black solder mask, white print, gold finish (ENIG). The white area round the lights is print and belongs there.

1. **Solder the TOP side first** (lights and button). **Send us a photo of the top side and wait for our yes.** Then **solder the BOTTOM side last** (CO2 sensor U2, radio module U1, USB plug, power).
   - The lights D1 to D21 have **no mark on top**. The small notch is **underneath**, on the side of DOUT and VDD. The dot on our board is at the *other* side, at GND (pin 1). Seen from above, the dark chip inside the light lies on the GND/DIN side, next to our dot (`order/light-direction.png`). Turned by 180 degrees, plus and minus swap on all 21.
2. The sensor U2 and the module U1 may go through the oven **once only**. Do not send the bottom side through a second time, not for repairs either.
3. Oven for the bottom side, measured **on the metal cap of the sensor U2**:
   - peak **235 to 240 °C, never above 245 °C**, less than 30 seconds at the peak
   - **55 to 60 seconds above 217 °C**
   - no vapour-phase oven
4. **Do not wash the boards** and do not put them in an ultrasonic bath. No extra flux on U2 or U1.
5. The white membrane on top of U2 must stay on. Do not touch it, wet it, tape it or blow on it. Pick U2 up at the centre with a nozzle with a plastic tip, less than 4.4 mm outside diameter, less than 5 N.
6. The lights D1 to D21 are moisture level 4: solder the second side within 72 hours of opening their bag, otherwise bake first. U1 and C44 are level 3 (168 hours).
7. Please X-ray U1 and U2: their pads are underneath.
8. **USB plug J1:** the four shell tabs are soldered with paste, in the same pass as the rest of the bottom side. They are 1.20 mm long and end 0.4 mm inside the board, so please print enough paste to fill the slots. No wave, no soldering iron: two lights sit 0.7 mm from those holes on the other side. **Please inspect these four joints after soldering:** they hold the plug.
9. **The white marks on the board decide.** Pin 1 is marked in white for every chip (U1 to U9) and for C44 (bar: plus). D23 and D24 have no mark: they work both ways round. `order/underside-marks.png` shows them all. **If our angles disagree with the white marks on the board, the marks are right: please ask us before soldering.**
   - How our file counts: on the top as KiCad does; on the bottom counterclockwise *as you look at the bottom* (180° minus KiCad's angle, plus the turn of the part in your library).
   - Right in the preview: the antenna of U1 and the opening of the plug J1 point off the board, and pin 1 of every chip lies at its white dot.
   - Wrong: the antenna or the plug points into the board. Then the angles of the whole bottom side are being read the other way. Please stop and ask us.
   - **Also check U2 and C44, even if antenna and plug look right.**
10. **Place of the plug J1.** Our file puts it 1.31 mm from the middle of KiCad's footprint, worked out for the library part of its sister USB4105-GF-A (C3020560). Please check in the preview that every contact lies on its pad; if not, the pads are right.
11. No glue and no coating anywhere on the board.
12. Leave the boards in their frame. We cut them out, all four tabs with cutters: lights sit 1 mm from two of them.
13. **U2 is often out of stock.** Please order it for these boards before you start. Don't put another part in its place, also not the SCD40, without asking us.

Sources: Sensirion SCD4x datasheet v1.7 p.26 and Handling Instructions v2.0 p.4–5; Espressif ESP32-C6-MINI-1 datasheet v1.5 p.46–47; SK6805-EC20 datasheet p.3.

## Net list: every pin of every part

Checked by script: every pin once, no net with a single pin, a source for every pin.
Page numbers are those of the maker's datasheet; for the sensor version 1.7. "-" = not connected.

### U1  ESP32-C6-MINI-1-N4, radio module

| Pin | Name | Net | Source | Remark |
|---|---|---|---|---|
| 1 | GND | GND | p.10, p.40 |  |
| 2 | GND | GND | p.10, p.40 |  |
| 3 | 3V3 | 3V3 | p.10, p.40 |  |
| 4 | NC | - | p.10-11 | not connected inside the module |
| 5 | IO2 | LED_DATA | p.10-11 | no pull-up at reset (Espressif schematic checklist) |
| 6 | IO3 | LED_EN | p.10-11 | no pull-up at reset, so the ring stays off until firmware says otherwise |
| 7 | NC | - | p.10-11 | not connected inside the module |
| 8 | EN | EN | p.11, p.40 | 10 k and 1 uF; must not float |
| 9 | IO4 | CC2_ADC | p.10-11, p.14 | measures what the port offers; at reset it only chooses an edge for SDIO |
| 10 | IO5 | CC1_ADC | p.10-11, p.14 | the same for the other contact |
| 11 | GND | GND | p.10, p.40 |  |
| 12 | IO0 | SENSOR_EN | p.10-11 | switches the sensor's supply; no pull-up at reset, so the sensor stays off until firmware says otherwise |
| 13 | IO1 | LIMIT_N | p.10-11 | low while one of the two current limiters is limiting |
| 14 | GND | GND | p.10, p.40 |  |
| 15 | IO6 | SDA | p.10-11 | also the low-power I2C pin |
| 16 | IO7 | SCL | p.10-11 | also the low-power I2C pin |
| 17 | IO12 | USB_DN_M | p.10-11 | USB D- |
| 18 | IO13 | USB_DP_M | p.10-11 | USB D+ |
| 19 | IO14 | BUTTON | p.10-11 | button; an ordinary pin, so a jammed button can't stop the start-up |
| 20 | IO15 | - | p.10-11 | unused; strapping pin, ignored as long as no eFuse is burnt (p.15) |
| 21 | NC | - | p.10-11 | not connected inside the module |
| 22 | IO8 | IO8 | p.11, p.13 | must be high to load firmware; floats by default (p.12) |
| 23 | IO9 | BOOT | p.11, p.13 | test pad only; low at reset = load firmware |
| 24 | IO18 | - | p.10-11 | unused |
| 25 | IO19 | - | p.10-11 | unused |
| 26 | IO20 | - | p.10-11 | unused |
| 27 | IO21 | - | p.10-11 | unused |
| 28 | IO22 | - | p.10-11 | unused |
| 29 | IO23 | GND | p.10-11 | tells the firmware: revision 0.7 or later; an input, never an output |
| 30 | RXD0 | RXD0 | p.10-11 | test pad |
| 31 | TXD0 | TXD0 | p.10-11 | through R23 to a test pad |
| 32 | NC | - | p.10-11 | not connected inside the module |
| 33 | NC | - | p.10-11 | not connected inside the module |
| 34 | NC | - | p.10-11 | not connected inside the module |
| 35 | NC | - | p.10-11 | not connected inside the module |
| 36 | GND | GND | p.10, p.40 |  |
| 37 | GND | GND | p.10, p.40 |  |
| 38 | GND | GND | p.10, p.40 |  |
| 39 | GND | GND | p.10, p.40 |  |
| 40 | GND | GND | p.10, p.40 |  |
| 41 | GND | GND | p.10, p.40 |  |
| 42 | GND | GND | p.10, p.40 |  |
| 43 | GND | GND | p.10, p.40 |  |
| 44 | GND | GND | p.10, p.40 |  |
| 45 | GND | GND | p.10, p.40 |  |
| 46 | GND | GND | p.10, p.40 |  |
| 47 | GND | GND | p.10, p.40 |  |
| 48 | GND | GND | p.10, p.40 |  |
| 49 | GND | GND | p.10, p.40 | heat pad, nine vias |
| 50 | GND | GND | p.10, p.40 |  |
| 51 | GND | GND | p.10, p.40 |  |
| 52 | GND | GND | p.10, p.40 |  |
| 53 | GND | GND | p.10, p.40 |  |

### U2  SCD41-D-R2, CO2 sensor

| Pin | Name | Net | Source | Remark |
|---|---|---|---|---|
| 1 | DNC | - | v1.7 p.5 | solder to a pad that goes nowhere |
| 2 | DNC | - | v1.7 p.5 | solder to a pad that goes nowhere |
| 3 | DNC | - | v1.7 p.5 | solder to a pad that goes nowhere |
| 4 | DNC | - | v1.7 p.5 | solder to a pad that goes nowhere |
| 5 | DNC | - | v1.7 p.5 | solder to a pad that goes nowhere |
| 6 | GND | GND | v1.7 p.5 |  |
| 7 | VDD | 3V3_S | v1.7 p.5 |  |
| 8 | DNC | - | v1.7 p.5 | solder to a pad that goes nowhere |
| 9 | SCL | SCL | v1.7 p.5 |  |
| 10 | SDA | SDA | v1.7 p.5 |  |
| 11 | DNC | - | v1.7 p.5 | solder to a pad that goes nowhere |
| 12 | DNC | - | v1.7 p.5 | solder to a pad that goes nowhere |
| 13 | DNC | - | v1.7 p.5 | solder to a pad that goes nowhere |
| 14 | DNC | - | v1.7 p.5 | solder to a pad that goes nowhere |
| 15 | DNC | - | v1.7 p.5 | solder to a pad that goes nowhere |
| 16 | DNC | - | v1.7 p.5 | solder to a pad that goes nowhere |
| 17 | DNC | - | v1.7 p.5 | solder to a pad that goes nowhere |
| 18 | DNC | - | v1.7 p.5 | solder to a pad that goes nowhere |
| 19 | VDDH | 3V3_S | v1.7 p.5 | infrared source; joined to VDD beside the sensor |
| 20 | GND | GND | v1.7 p.5 |  |
| 21 | GND | GND | v1.7 p.5 | four pads under the sensor |

### U3  LMR54410DBVR, 3.3 V switching regulator

| Pin | Name | Net | Source | Remark |
|---|---|---|---|---|
| 1 | CB | CB | p.3 | 100 nF to SW |
| 2 | GND | GND | p.3 |  |
| 3 | FB | FB | p.3 | never short to ground |
| 4 | EN | 5V | p.3 | may be tied to VIN; must not float |
| 5 | VIN | 5V | p.3 |  |
| 6 | SW | SW | p.3 |  |

### U4  TPS7A2033PDBVR, 3.3 V regulator for the sensor only

| Pin | Name | Net | Source | Remark |
|---|---|---|---|---|
| 1 | IN | 5V | p.4 |  |
| 2 | GND | GND | p.4 |  |
| 3 | EN | SENSOR_EN | p.4, p.7 | above 0.9 V = on; the module gives 2.64 V |
| 4 | N/C | - | p.4 | not connected inside |
| 5 | OUT | 3V3_S | p.4 |  |

### U5  TPS2553DBVR, supply switch of the lights

| Pin | Name | Net | Source | Remark |
|---|---|---|---|---|
| 1 | IN | 5V | p.4 |  |
| 2 | GND | GND | p.4 |  |
| 3 | EN | LED_EN | p.4 | high = on |
| 4 | FAULT | LIMIT_N | p.4 | open drain, low = limiting |
| 5 | ILIM | ILIM_LED | p.4 | 210 k = 110 / 130 / 150 mA (p.7) |
| 6 | OUT | 5V_LED | p.4 |  |

### U6  SN74LV1T34DBVR, level shifter

| Pin | Name | Net | Source | Remark |
|---|---|---|---|---|
| 1 | NC | GND | SCLS743E p.4 | not connected inside; to ground so that SN74LV1T125 also fits |
| 2 | A | LED_DATA | SCLS743E p.4 |  |
| 3 | GND | GND | SCLS743E p.4 |  |
| 4 | Y | LED_DATA_5V | SCLS743E p.4 |  |
| 5 | VCC | 5V_LED | SCLS743E p.4 |  |

### U7  USBLC6-2SC6, USB protection

| Pin | Name | Net | Source | Remark |
|---|---|---|---|---|
| 1 | I/O1 | USB_DN | p.1 | from the connector |
| 2 | GND | GND | p.1 |  |
| 3 | I/O2 | USB_DP | p.1 | from the connector |
| 4 | I/O2 | USB_DP | p.1 | to the module; pins 3 and 4 are one node |
| 5 | VBUS | VBUS | p.1, p.5 | 100 nF beside it |
| 6 | I/O1 | USB_DN | p.1 | to the module; pins 1 and 6 are one node |

### U8  TPS2553DBVR, input current limiter

| Pin | Name | Net | Source | Remark |
|---|---|---|---|---|
| 1 | IN | VBUS | p.4 |  |
| 2 | GND | GND | p.4 |  |
| 3 | EN | VBUS | p.4 | high = on: always on |
| 4 | FAULT | LIMIT_N | p.4 | open drain, shared with U5 |
| 5 | ILIM | ILIM_IN | p.4 | 26.1 k = 908 / 989 / 1081 mA (p.21) |
| 6 | OUT | 5V | p.4 |  |

### U9  APX803S-29SA-7, reset chip

| Pin | Name | Net | Source | Remark |
|---|---|---|---|---|
| 1 | GND | GND | p.2 |  |
| 2 | RESET | RST_N | p.2 | open drain, low below 2.93 V and for 140 ms or more after that |
| 3 | VCC | 3V3 | p.2 |  |

### J1  USB4105-GF-A-120, USB-C connector

| Pin | Name | Net | Source | Remark |
|---|---|---|---|---|
| A1 | GND | GND | GCT drawing USB4105 rev B4 |  |
| A4 | VBUS | VBUS_IN | GCT drawing USB4105 rev B4 |  |
| A5 | CC1 | CC1 | GCT drawing USB4105 rev B4 | 5.1 k to ground (STUSB4500 p.29), clamp D23, to IO5 through R24 |
| A6 | Dp1 | USB_DP | GCT drawing USB4105 rev B4 |  |
| A7 | Dn1 | USB_DN | GCT drawing USB4105 rev B4 |  |
| A8 | SBU1 | - | GCT drawing USB4105 rev B4 | unused |
| A9 | VBUS | VBUS_IN | GCT drawing USB4105 rev B4 |  |
| A12 | GND | GND | GCT drawing USB4105 rev B4 |  |
| B1 | GND | GND | GCT drawing USB4105 rev B4 |  |
| B4 | VBUS | VBUS_IN | GCT drawing USB4105 rev B4 |  |
| B5 | CC2 | CC2 | GCT drawing USB4105 rev B4 | 5.1 k to ground (STUSB4500 p.29), clamp D24, to IO4 through R25 |
| B6 | Dp2 | USB_DP | GCT drawing USB4105 rev B4 | joined to A6 |
| B7 | Dn2 | USB_DN | GCT drawing USB4105 rev B4 | joined to A7 |
| B8 | SBU2 | - | GCT drawing USB4105 rev B4 | unused |
| B9 | VBUS | VBUS_IN | GCT drawing USB4105 rev B4 |  |
| B12 | GND | GND | GCT drawing USB4105 rev B4 |  |
| SH | SHELL | GND | GCT drawing USB4105 rev B4 | four pins |

### F1  1206L150THWR, resettable fuse

| Pin | Name | Net | Source | Remark |
|---|---|---|---|---|
| 1 | 1 | VBUS_IN | p.1 | holds 1.5 A, opens at 3 A |
| 2 | 2 | VBUS | p.1 |  |

### D23, D24  PESD5V0S1BL, clamps for the CC contacts

| Pin | Name | Net | Source | Remark |
|---|---|---|---|---|
| 1 | K1 | CC1 (D23), CC2 (D24) | p.3 | works both ways round |
| 2 | K2 | GND | p.3 |  |

### L1  SWPA4030S100MT, inductor

| Pin | Name | Net | Source | Remark |
|---|---|---|---|---|
| 1 | 1 | SW | p.12 |  |
| 2 | 2 | 3V3 | p.12 |  |

### SW1  B3U-1000P, button

| Pin | Name | Net | Source | Remark |
|---|---|---|---|---|
| 1 | 1 | BUTTON | p.1 |  |
| 2 | 2 | GND | p.1 |  |

### D1 to D21  SK6805-EC20, the ring

D1 sits front left, the count runs clockwise seen from above. Pins from the datasheet, p.4.

| LED | 1 GND | 2 DIN | 3 VDD | 4 DOUT |
|---|---|---|---|---|
| D1 | GND | LED_D1 | 5V_LED | LED_D2 |
| D2 | GND | LED_D2 | 5V_LED | LED_D3 |
| D3 | GND | LED_D3 | 5V_LED | LED_D4 |
| D4 | GND | LED_D4 | 5V_LED | LED_D5 |
| D5 | GND | LED_D5 | 5V_LED | LED_D6 |
| D6 | GND | LED_D6 | 5V_LED | LED_D7 |
| D7 | GND | LED_D7 | 5V_LED | LED_D8 |
| D8 | GND | LED_D8 | 5V_LED | LED_D9 |
| D9 | GND | LED_D9 | 5V_LED | LED_D10 |
| D10 | GND | LED_D10 | 5V_LED | LED_D11 |
| D11 | GND | LED_D11 | 5V_LED | LED_D12 |
| D12 | GND | LED_D12 | 5V_LED | LED_D13 |
| D13 | GND | LED_D13 | 5V_LED | LED_D14 |
| D14 | GND | LED_D14 | 5V_LED | LED_D15 |
| D15 | GND | LED_D15 | 5V_LED | LED_D16 |
| D16 | GND | LED_D16 | 5V_LED | LED_D17 |
| D17 | GND | LED_D17 | 5V_LED | LED_D18 |
| D18 | GND | LED_D18 | 5V_LED | LED_D19 |
| D19 | GND | LED_D19 | 5V_LED | LED_D20 |
| D20 | GND | LED_D20 | 5V_LED | LED_D21 |
| D21 | GND | LED_D21 | 5V_LED | - (end of the chain) |

### Capacitors and resistors

| Part | Value | Pin 1 | Pin 2 | Why, source |
|---|---|---|---|---|
| C1 | 2.2 uF 25 V X5R | 5V | GND | buck input, LMR54410 p.22 |
| C2 | 100 nF 50 V X7R | 5V | GND | buck input, closest to the pins, LMR54410 p.22 |
| C3 | 100 nF 50 V X7R | CB | SW | bootstrap, LMR54410 p.3, p.16 |
| C4 | 22 uF 25 V X5R | 3V3 | GND | buck output, LMR54410 p.19 |
| C5 | 4.7 uF 25 V X5R | VBUS_D | GND | plug-in damper, calc/power.py |
| C6 | 4.7 uF 25 V X5R | VBUS_D | GND | plug-in damper, calc/power.py |
| C7 | 100 nF 50 V X7R | VBUS | GND | beside U7, USBLC6 p.5 |
| C8 | 1 uF 25 V X5R | 5V | GND | sensor regulator input, TPS7A20 p.5 (1 uF) |
| C9 | 100 nF 50 V X7R | 3V3 | GND | beside the reset chip, own choice |
| C10 | 10 uF 10 V X5R | 3V3_S | GND | sensor regulator output, TPS7A20 p.5 (1 to 200 uF, ceramic) |
| C11 | 100 nF 50 V X7R | 3V3_S | GND | on the sensor island, own choice |
| C12 | 10 uF 10 V X5R | 3V3_S | GND | on the sensor island, own choice |
| C13 | 100 nF 50 V X7R | 5V | GND | light switch input, TPS2553 p.4 (0.1 uF or more) |
| C14 | 10 uF 10 V X5R | 5V_LED | GND | start of the ring, TPS2553 p.21 |
| C15 | 10 uF 10 V X5R | 5V_LED | GND | end of the ring, TPS2553 p.21 |
| C16 | 22 uF 25 V X5R | 3V3 | GND | module supply, ESP32-C6-MINI-1 p.40 |
| C17 | 100 nF 50 V X7R | 3V3 | GND | module supply, ESP32-C6-MINI-1 p.40 |
| C18 | 1 uF 25 V X5R | EN | GND | start-up delay, ESP32-C6-MINI-1 p.40 |
| C19 | 100 nF 50 V X7R | 5V_LED | GND | level shifter, own choice |
| C20 | 22 uF 25 V X5R | 5V | GND | 5 V rail, calc/power.py |
| C21 | 100 nF 50 V X7R | 5V_LED | GND | beside D1, SK6805-EC20 p.9 |
| C22 | 100 nF 50 V X7R | 5V_LED | GND | beside D2, SK6805-EC20 p.9 |
| C23 | 100 nF 50 V X7R | 5V_LED | GND | beside D3, SK6805-EC20 p.9 |
| C24 | 100 nF 50 V X7R | 5V_LED | GND | beside D4, SK6805-EC20 p.9 |
| C25 | 100 nF 50 V X7R | 5V_LED | GND | beside D5, SK6805-EC20 p.9 |
| C26 | 100 nF 50 V X7R | 5V_LED | GND | beside D6, SK6805-EC20 p.9 |
| C27 | 100 nF 50 V X7R | 5V_LED | GND | beside D7, SK6805-EC20 p.9 |
| C28 | 100 nF 50 V X7R | 5V_LED | GND | beside D8, SK6805-EC20 p.9 |
| C29 | 100 nF 50 V X7R | 5V_LED | GND | beside D9, SK6805-EC20 p.9 |
| C30 | 100 nF 50 V X7R | 5V_LED | GND | beside D10, SK6805-EC20 p.9 |
| C31 | 100 nF 50 V X7R | 5V_LED | GND | beside D11, SK6805-EC20 p.9 |
| C32 | 100 nF 50 V X7R | 5V_LED | GND | beside D12, SK6805-EC20 p.9 |
| C33 | 100 nF 50 V X7R | 5V_LED | GND | beside D13, SK6805-EC20 p.9 |
| C34 | 100 nF 50 V X7R | 5V_LED | GND | beside D14, SK6805-EC20 p.9 |
| C35 | 100 nF 50 V X7R | 5V_LED | GND | beside D15, SK6805-EC20 p.9 |
| C36 | 100 nF 50 V X7R | 5V_LED | GND | beside D16, SK6805-EC20 p.9 |
| C37 | 100 nF 50 V X7R | 5V_LED | GND | beside D17, SK6805-EC20 p.9 |
| C38 | 100 nF 50 V X7R | 5V_LED | GND | beside D18, SK6805-EC20 p.9 |
| C39 | 100 nF 50 V X7R | 5V_LED | GND | beside D19, SK6805-EC20 p.9 |
| C40 | 100 nF 50 V X7R | 5V_LED | GND | beside D20, SK6805-EC20 p.9 |
| C41 | 100 nF 50 V X7R | 5V_LED | GND | beside D21, SK6805-EC20 p.9 |
| C43 | 100 nF 50 V X7R | VBUS | GND | input limiter, TPS2553 p.4 (0.1 uF or more) |
| C44 | 100 uF 6.3 V polymer, 35 mohm | 5V_LED | GND | feeds the lights' current pulses, calc/power.py, p.2 |
| C45 | 100 nF 50 V X7R | CC1_ADC | GND | with R24: 4.7 ms |
| C46 | 100 nF 50 V X7R | CC2_ADC | GND | with R25: 4.7 ms |
| R1 | 1 ohm 1 % 0.5 W pulse-proof | VBUS | VBUS_D | plug-in damper, calc/power.py |
| R2 | 26.1 kohm 1 % | ILIM_IN | GND | input limit 908 / 989 / 1081 mA, TPS2553 p.21 |
| R3 | 5.1 kohm 1 % | CC1 | GND | USB-C sink, STUSB4500 p.29 |
| R4 | 5.1 kohm 1 % | CC2 | GND | USB-C sink, STUSB4500 p.29 |
| R5 | 22 ohm 1 % | USB_DP | USB_DP_M | close to the module, Espressif schematic checklist, USB |
| R6 | 22 ohm 1 % | USB_DN | USB_DN_M | close to the module, Espressif schematic checklist, USB |
| R7 | 69.8 kohm 1 % | 3V3 | FB | LMR54410 p.19 |
| R8 | 22.1 kohm 1 % | FB | GND | LMR54410 p.19 |
| R9 | 210 kohm 1 % | ILIM_LED | GND | light limit 110 / 130 / 150 mA, TPS2553 p.7 |
| R10 | 10 kohm 1 % | LED_EN | GND | ring off during start-up, own choice |
| R11 | 10 kohm 1 % | 3V3 | LIMIT_N | TPS2553 p.6 (test value) |
| R12 | 470 ohm 1 % | LED_DATA_5V | LED_D1 | SK6805-EC20 p.9 (about 500 ohm) |
| R13 | 5.1 kohm 1 % | 3V3_S | SDA | I2C pull-up, SCD4x v1.7 p.5 |
| R14 | 5.1 kohm 1 % | 3V3_S | SCL | I2C pull-up, SCD4x v1.7 p.5 |
| R15 | 10 kohm 1 % | 3V3 | EN | ESP32-C6-MINI-1 p.40 |
| R16 | 10 kohm 1 % | 3V3 | IO8 | ESP32-C6-MINI-1 p.40 |
| R17 | 10 kohm 1 % | 3V3 | BOOT | Espressif schematic checklist, strapping pins |
| R18 | 10 kohm 1 % | LED_DATA | GND | no floating input on U6, own choice |
| R20 | 10 kohm 1 % | SENSOR_EN | GND | sensor off during start-up, own choice |
| R21 | 470 ohm 1 % | EN | RST_N | limits the current out of C18 to 7 mA, APX803S p.2 (20 mA at most) |
| R22 | 10 kohm 1 % | 3V3 | BUTTON | own choice |
| R23 | 470 ohm 1 % | TXD0 | TX_OUT | against radio interference, close to the module, Espressif schematic checklist, UART (499 ohm) |
| R24 | 47 kohm 1 % | CC1 | CC1_ADC | what the port offers; keeps a discharge out of the module |
| R25 | 47 kohm 1 % | CC2 | CC2_ADC | the same |

### Test pads

| Pad | Net |
|---|---|
| TP1 | GND |
| TP2 | 3V3 |
| TP3 | EN |
| TP4 | BOOT |
| TP5 | TX_OUT |
| TP6 | RXD0 |
| TP7 | 5V_LED |
| TP8 | 3V3_S |
| TP9 | VBUS |
| TP10 | 5V |
| TP11 | SDA |
| TP12 | SCL |
| TP14 | GND |

### All nets

| Net | Pins |
|---|---|
| GND | 117: C1.2, C2.2, C4.2, C5.2, C6.2, C7.2, C8.2, C9.2, C10.2, C11.2, C12.2, C13.2, C14.2, C15.2 ... |
| 5V_LED | 49: C14.1, C15.1, C19.1, C21.1, C22.1, C23.1, C24.1, C25.1, C26.1, C27.1, C28.1, C29.1, C30.1, C31.1 ... |
| 3V3 | 14: C4.1, C9.1, C16.1, C17.1, L1.2, R7.1, R11.1, R15.1, R16.1, R17.1, R22.1, TP2.1, U1.3, U9.3 |
| 5V | 11: C1.1, C2.1, C8.1, C13.1, C20.1, TP10.1, U3.4, U3.5, U4.1, U5.1, U8.6 |
| 3V3_S | 9: C10.1, C11.1, C12.1, R13.1, R14.1, TP8.1, U2.7, U2.19, U4.5 |
| VBUS | 8: C7.1, C43.1, F1.2, R1.1, TP9.1, U7.5, U8.1, U8.3 |
| EN | 5: C18.1, R15.2, R21.1, TP3.1, U1.8 |
| USB_DN | 5: J1.A7, J1.B7, R6.1, U7.1, U7.6 |
| USB_DP | 5: J1.A6, J1.B6, R5.1, U7.3, U7.4 |
| VBUS_IN | 5: F1.1, J1.A4, J1.A9, J1.B4, J1.B9 |
| CC1 | 4: D23.1, J1.A5, R3.1, R24.1 |
| CC2 | 4: D24.1, J1.B5, R4.1, R25.1 |
| LIMIT_N | 4: R11.2, U1.13, U5.4, U8.4 |
| SCL | 4: R14.2, TP12.1, U1.16, U2.9 |
| SDA | 4: R13.2, TP11.1, U1.15, U2.10 |
| BOOT | 3: R17.2, TP4.1, U1.23 |
| BUTTON | 3: R22.2, SW1.1, U1.19 |
| CC1_ADC | 3: C45.1, R24.2, U1.10 |
| CC2_ADC | 3: C46.1, R25.2, U1.9 |
| FB | 3: R7.2, R8.1, U3.3 |
| LED_DATA | 3: R18.1, U1.5, U6.2 |
| LED_EN | 3: R10.1, U1.6, U5.3 |
| SENSOR_EN | 3: R20.1, U1.12, U4.3 |
| SW | 3: C3.2, L1.1, U3.6 |
| VBUS_D | 3: C5.1, C6.1, R1.2 |
| CB | 2: C3.1, U3.1 |
| ILIM_IN | 2: R2.1, U8.5 |
| ILIM_LED | 2: R9.1, U5.5 |
| IO8 | 2: R16.2, U1.22 |
| LED_D1 | 2: D1.2, R12.2 |
| LED_D10 | 2: D9.4, D10.2 |
| LED_D11 | 2: D10.4, D11.2 |
| LED_D12 | 2: D11.4, D12.2 |
| LED_D13 | 2: D12.4, D13.2 |
| LED_D14 | 2: D13.4, D14.2 |
| LED_D15 | 2: D14.4, D15.2 |
| LED_D16 | 2: D15.4, D16.2 |
| LED_D17 | 2: D16.4, D17.2 |
| LED_D18 | 2: D17.4, D18.2 |
| LED_D19 | 2: D18.4, D19.2 |
| LED_D2 | 2: D1.4, D2.2 |
| LED_D20 | 2: D19.4, D20.2 |
| LED_D21 | 2: D20.4, D21.2 |
| LED_D3 | 2: D2.4, D3.2 |
| LED_D4 | 2: D3.4, D4.2 |
| LED_D5 | 2: D4.4, D5.2 |
| LED_D6 | 2: D5.4, D6.2 |
| LED_D7 | 2: D6.4, D7.2 |
| LED_D8 | 2: D7.4, D8.2 |
| LED_D9 | 2: D8.4, D9.2 |
| LED_DATA_5V | 2: R12.1, U6.4 |
| RST_N | 2: R21.2, U9.2 |
| RXD0 | 2: TP6.1, U1.30 |
| TXD0 | 2: R23.1, U1.31 |
| TX_OUT | 2: R23.2, TP5.1 |
| USB_DN_M | 2: R6.2, U1.17 |
| USB_DP_M | 2: R5.2, U1.18 |

### Compared with KiCad 10.0.1

| Part | KiCad symbol | Result |
|---|---|---|
| U1 | RF_Module:ESP32-C6-MINI-1 | same names on every shared pin |
| U2 | Sensor_Gas:SCD41-D-R2 | pin 19: datasheet VDDH, KiCad VDD. Not in the symbol: pins 1, 2, 3, 4, 5, 8, 11, 12, 13, 14, 15, 16, 17, 18 |
| U3 | Regulator_Switching:LMR50410 | same names on every shared pin |
| U4 | Regulator_Linear:TPS7A20xxxDBV | same names on every shared pin |
| U6 | Logic_LevelTranslator:SN74LV1T34DBV | same names on every shared pin |
| U7 | Power_Protection:USBLC6-2SC6 | same names on every shared pin |
| J1 | Connector:USB_C_Receptacle_USB2.0_16P | same names on every shared pin |
| D1 | LED:SK6805 | pin 1: datasheet GND, KiCad DOUT; pin 2: datasheet DIN, KiCad VSS; pin 3: datasheet VDD, KiCad DIN; pin 4: datasheet DOUT, KiCad VDD |
| D1 | LED:WS2812B-2020 | pin 1: datasheet GND, KiCad DOUT; pin 2: datasheet DIN, KiCad VSS; pin 3: datasheet VDD, KiCad DIN; pin 4: datasheet DOUT, KiCad VDD |

What we do with that:

- **LEDs:** neither KiCad symbol fits. `SK6805` is an older part of the same family with other pin numbers, `WS2812B-2020` is another maker's. We draw our own symbol and footprint from p.4 and p.5.
- **Sensor:** pin 19 is VDDH, KiCad calls it VDD; same net here. The 14 "do not connect" pads are in the footprint but not in the symbol, so KiCad won't warn if one gets connected. We add them to our own symbol as no-connect pins.
- **LMR54410:** no symbol; its datasheet (p.1) calls the LMR50410 pin-compatible and the names agree.
- **Reset chip:** no APX803S in KiCad; own symbol from its p.2.
- **TPS2553:** no symbol in KiCad; own symbol from p.4. Pin 3 is active high here and active low in the TPS2552.
- **USB-C, module, regulator, shifter, ESD part:** agree.

