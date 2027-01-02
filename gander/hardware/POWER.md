# Power and reserve

USB-C feeds IN through F2 and U10. The 12 V adapter feeds IN through F1 and U11. The firmware measures both and lets one of them through: the adapter when it is good, USB otherwise. Both switches block current that wants to flow back. U5 supplies SYS from IN, the pack or both. U3 supplies logic and U7 supplies the field outputs. All supply negatives share ground.

## Input budget

U4 requests 15 V at 1.5 A. Its 14 kΩ and 4.53 kΩ straps permit lower offers. The USB data pins go to U1. The [Hynetek register guide, pp3–4](https://en.hynetek.com/uploadfiles/site/219/news/eb6cc420-847e-40ec-a352-a86fbeedd331.pdf#page=3) defines the attach, contract and 5 V current fields. FIRMWARE gives the register sequence.

|Qualified source|U5 ceiling|VINDPM|
|---|---:|---:|
|Dedicated 5 V default|0.35 A|4.3 V|
|5 V advertised 1.5 A|1.45 A|4.3 V|
|5 V advertised 2.4 or 3 A|1.85 A|4.3 V|
|9 V PD at least 1.5 A|1.45 A|7.6 V|
|12 or 15 V PD at least 1.5 A|1.45 A|10.6 V|
|12 V adapter, 11.0–14.3 V at the terminals|1.60 A|10.6 V|

Allow for controller current and regulation error. A PC can permit less than the default. For programming, disconnect field loads and use a data cable. U4 leaves legacy charger detection open. A PD host can decline data.

R68 and R16 set the initial U5 ceiling. For REGN in volts, the nominal current in amperes is (REGN × 10 / 36.7 − 1) / 0.8. At 5 V input and 20 mA REGN load, 4.6–5.0 V gives 0.317–0.453 A. With 1% resistors this becomes 0.294–0.478 A before IC error. REGN can reach 5.2 V at 15 V input. See BQ25798 pp5, 15, 27 and 60–63.

Start at 0.35 A. Keep charging, transmitters and new field loads off during the 500 ms qualification interval. Restore the low ceiling on detach, reset, droop or uncertainty even when the pack keeps U5 powered. Leave OTG disabled.

|Input assumption|Power at SYS|Load|
|---|---:|---:|
|4.4 V, 0.35 A, 85%|1.31 W|5.02 W watch|
|4.4 V, 1.45 A, 85%|5.42 W|5.02 W watch|
|14.25 V, 0.35 Ω cable, 1.45 A, 92%|18.33 W|18.90 W alarm|
|11.4 V adapter, 1.60 A, 0.31 Ω to IN, 92%|16.05 W|18.90 W alarm|

The battery supplies a deficit. Only surplus power is available for charging.

## Battery and charge limits

Use a finished protected 2S pack with independent cell and short-circuit protection. F3 protects the board downstream of J13. Keep the pack leads insulated and observe polarity. D2 shunts reverse current through F3. The diode pulse rating and fuse interrupt rating do not establish safe clearing for a particular pack.

|Setting|Value|
|---|---|
|Charge voltage|8.30 V|
|Current|Up to 0.60 A from surplus. 0.12 A for an untested or nearly empty pack, and from a USB charger that gives only 9 V, or 5 V at 3 A|
|Temperature|About 10–42 °C at the bead. The chip's own limits lie outside of that|
|Stops|While the siren sounds, and on droop or temperature trouble, after 12 h (24 h at 0.12 A), and when the firmware stops|

CE is high until the firmware pulls it low. Before that, and when it has gone, nothing charges, as long as the 3.3 V is there. Without it, for some milliseconds at every start or if U3 fails, the charger follows its own settings: at most 0.55 A from the supply, and up to 8.4 V and 1 A into the pack. A sound 3 Ah pack stands that. Should the firmware fail with the charger on, the charger's own watchdog stops it. R66 selects two cells, 750 kHz and a 7 V minimum SYS setting on external power. See BQ25798 pp10–15, 25, 40–46, 69 and 81–83.

Tape the insulated Vishay NTCLE100E3103JB0 bead to the rounded side of a cell. It measures 10 kΩ at 25 °C with 5% tolerance and B25/85 of 3977 K (pp2, 4). In kΩ, P is the parallel combination of the bead and 36.5. TS/REGN equals P/(6.34 + P).

|TS/REGN|Approximate temperature|Hardware action|
|---|---:|---|
|73.3%|0 °C|Stop charging below this temperature.|
|68.4%|8 °C|Reduce current in the cool band.|
|44.8%|37 °C|Reduce charge voltage and current in the warm band. The chip starts with 400 mV, the firmware sets 100 mV and 40 % of the current.|
|34.2%|50 °C|Stop charging above this temperature.|

An open sensor gives 85.2% and a short gives zero. Both suspend charging. Keep TS protection enabled. Overvoltage protection trips at 104 % of the regulated voltage. With 400 mV less, a full pack at 8.30 V would trip it on entering the warm band. With 100 mV less it trips at 8.53 V and does not (BQ25798 pp45, 52, 82). The pack must accept 8.20 V at up to 0.24 A between 37 and 45 °C.

## Every state of the pack

Each of these ran in the emulator with the firmware of this package (`test/qemu.py battery`), except for the reversed pack, which is worked out on paper. What happens without a pack also ran on a model of the supplies (`test/supplies.py`).

|The pack|What happens with a supply|What happens without one|
|---|---|---|
|Good, tested|Charges with 0.6 A. When it is full it rests until it is down at 8.1 V. Arming works.|The panel, the siren and the detectors run on it.|
|Missing, or its plug out|Gander notices it within seconds, or within a quarter of an hour if the charger holds the line up without a word. The panel works, also in an alarm: while the siren sounds the detectors pause, because one supply cannot carry both. It reports trouble and low battery and refuses new arming (reason 3).|Everything stops. The armed state is kept in flash and comes back with the supply.|
|Protection tripped|As missing at first. After half a minute the charger offers it 0.12 A for five seconds, and again every quarter of an hour. When the pack takes it, the charge goes on. It then counts as flat and untested.|Everything stops.|
|Flat, 6.1 V|Charges with 0.12 A. Arming is refused.|The detectors are switched off below 6.6 V. Zones with contacts go on. The siren stops when SYS falls below 5.8 V.|
|Cold, 1 °C at the bead|Does not charge. Arming works.|Runs.|
|Below 0 or above 49 °C|Does not charge, reports trouble, refuses new arming (reason 8).|Runs.|
|Bead missing or shorted|As too cold or too hot.|Runs.|
|Old: gives way by more than 0.5 V under the siren|The test fails. It charges with 0.12 A up to 7.8 V for another test. Arming is refused until a pack has passed.|The test fails.|
|Reversed|D2 conducts and F3 blows. The plug can go in one way only, so this needs wires crimped the wrong way round. Afterwards as missing.|Nothing runs.|

## Load model

The SYS budget is 12.6 V times field current divided by boost efficiency, plus 3.48 V times logic current divided by 0.85, plus 0.10 W. These efficiencies are assumptions.

|State|Field mA|Logic mA|Boost efficiency|SYS W|
|---|---:|---:|---:|---:|
|Watch|315|125|90%|5.02|
|Alarm|1350|125|93%|18.90|
|Reserve alarm|1320|55|88%|19.23|
|Reserve after shedding|5|55|70%|0.42|

At 6.2 V, with the siren, the detectors and both radios on, the pack gives 4.1 A. That lasts for minutes at the end of the reserve. A pack for 4 A continuous stands that, and one for 5 A has some room.

The step budget is 21.9 W or 3.78 A at the assumed 5.8 V loaded SYS floor. It allows 600 mA of logic current. Serialize transmission and chirps. Suppress transmission at siren start. On reserve drop the relays and shed the detectors by 15 minutes or below 6.6 V loaded BAT.

A 7.2 V, 3 Ah pack gives 11.66 Wh after factors of 80% for ageing, 75% accessible capacity and 90% allocation. The 12-hour budget is 0.25 × (19.23 + 1.72) + 11.75 × (0.416 + 0.01) ≈ 10.24 Wh including assumed battery path losses. That sum counts one siren period of 15 minutes with the detectors on. A repeat of five minutes without detectors takes about 1.33 Wh. After all four repeats about 1.1 Wh are left, so the reserve lasts about three hours in total. Actual runtime depends on the pack, temperature and radio duty.

## Heat

At the estimated 63 °C enclosure air temperature, 0.90 W in U7 at an assumed installed 50 K/W gives 108 °C. U5 at 1.4 W and 44.2 K/W would reach 125 °C before thermal regulation. Reduce charging first as thermal headroom falls. At 1.60 A U11 makes 0.38 W, or 0.64 W when it is hot, a third to a half of what the diode of revision A made. LAYOUT separates conductor heating from these device losses.

On watch about 1.5 W stay in the case, and about 2 W while the pack charges. At the assumed 5.1 K/W the air around the pack is then 8–10 °C warmer than the room. The firmware lowers the charging current above 37 °C at the bead and stops at 39.8–44.5 °C, so charging slows down in a room above about 27 °C and may pause above about 30 °C. Measure this in the first closed case.
