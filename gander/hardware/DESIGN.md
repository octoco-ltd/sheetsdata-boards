Design example, not built yet.

# Gander · circuit design

The controller keeps eight loops under local supervision when mains power or the network fails. Sheet 1 of [the schematic](Gander.pdf) shows the external kit. The remaining sheets follow the signal and power paths. Page numbers refer to the listed manufacturers’ datasheets. Load budgets, timing policies and calculated limits are design choices.

## 1 · Inputs and storage

### USB · sheet 2

U4 negotiates power on CC1 and CC2. This leaves D+ and D− available to the processor. U6 protects the data lines. TV5 protects the configuration pins. U10 limits inrush and blocks reverse current into USB. Q6 switches U10 off when the adapter carries the load.

|Selection|Reason and source|
|---|---|
|R51 14 kΩ, R52 4.53 kΩ|U4 requests 15 V at 1.5 A with lower offers allowed. HUSB238 rev 2.0 pp8–9, tables 5–6.|
|C68 4.7 µF|Local bypass at VIN allows margin over the 1 µF recommendation for ceramic bias loss. HUSB238 rev 2.6 pp4, 9.|
|R78 and R79 22 Ω|Series damping sits at U1. Espressif hardware guidelines p21. U6 follows USBLC6-2SC6 pp1, 10.|
|R67 470 kΩ, R77 1.5 kΩ|The enable feed exceeds 350 kΩ. The current limit is about 3334/1500 = 2.22 A. TPS25947 pp7–11, 22, 29.|
|130 kΩ over 10 kΩ, C48 10 nF|Overvoltage trips at 16.24–17.46 V. The ramp is about 0.2 V/ms. TPS25947 pp7–11, 29.|
|C19 100 nF, C54 and C69 4.7 µF each|C19 bypasses IN locally. C54 stores charge on UC. C69 holds up OUT at the switch. TPS25947 pp61–63.|
|F1 and F2 3 A, F3 7 A|All three are rated 32 V DC and interrupt up to 50 A. Bourns SF-1206F p1.|

TV4 stands off 16 V, above the 15.75 V that USB may reach, and holds a surge of 7.7 A for 1 ms to 26 V (SMF16A p2). U10 survives 28 V. TV5 starts to conduct at 18 V on the CC pins, whose limit is 25 V, and holds 1 A to 23 V (PESD15VS2UT table 6).

### 12 V adapter · sheet 8

U11 stands between the terminals and IN. It opens for regulated direct current and stays shut for the alternating current of a transformer. It blocks reverse current and a reversed supply (TPS26600 pp1, 7, 18–21).

|Part|What it does|
|---|---|
|R86 36.5 kΩ, R87 4.7 kΩ, C71 and C72 10 µF each|The supply has to be above 10.1–10.9 V **on average**, with a time constant of 83 ms. Below 9.3–10.0 V it lets go. The average of an alternating voltage doesn't get there: 20 V AC, measured at the open terminals, reaches 1.10 V at the pin, and at least 1.175 V is needed. A transformer with a rectifier behind it and no capacitor gets there now and then. Then U11 opens in short pulses, and the firmware switches it off.|
|R88 130 kΩ, R89 10 kΩ|Above 16.1–17.5 V it opens at once.|
|R90 6.34 kΩ|Current limit of 1.78–2.01 A.|
|C74 47 nF|The output rises slowly, so plugging in draws no surge.|
|TV1 SMBJ33CA|Stands off 33 V either way. The peaks of 20 V AC are 28 V and do not heat it. A transformer sold as 20 V can give 22 V without a load, with peaks of 31 V: that doesn't heat TV1 either, and U11 can open for a moment at most, with less than a volt behind it. It clamps at 53.3 V, and U11 takes 60 V.|
|Q4|The processor switches U11 off through its SHDN pin.|

U11 has a ground of its own, RTN, with the dividers, C74 and the copper that cools it. It may not touch GND: the chip joins the two inside, and that is how it blocks a reversed supply.

### Charger · sheet 3

U5 bucks or boosts IN and can supplement it from the pack. The two-cell pack reduces the current required to support the siren. D2 conducts on reverse insertion downstream of F3. Use a protected pack and a keyed, metered harness.

|Selection|Reason and source|
|---|---|
|R66 8.2 kΩ|The charger starts in 2S mode at 750 kHz. BQ25798 pp25–30, 69.|
|R68 26.7 kΩ, R16 10 kΩ|The external limit holds startup near 0.385 A at 4.8 V REGN. POWER gives the tolerance range. BQ25798 pp5, 15, 27.|
|R80 6.34 kΩ, R84 36.5 kΩ|A 10 kΩ bead sets the cold and hot cutoffs near 0 and 50 °C. BQ25798 pp13–14, 40–46 and Vishay NTCLE100E3 pp2, 4.|
|L2 2.2 µH|At 15.75 V, 1.76 µH and 675 kHz the ripple bound V/(4Lf) is 3.32 A peak to peak. The 5.44 A peak estimate is below the typical 10 A saturation current. BQ25798 pp133–135 and FXL0630 pp3–5.|

CE is high until the firmware pulls it low through U13. Without firmware nothing charges, and the board still runs from either supply.

C20, C25 and C53 put 100 nF directly at VBUS, SYS and PMID. C52 supplies 4.7 µF at REGN. The Kelvin battery sense and TS return avoid the switch nodes (BQ25798 pp139–140).

## 2 · Conversion and field loads

### Supplies · sheet 4

C30 bypasses U7 VIN with 100 nF. C31 connects the bootstrap pin to SW. Both paths stay on the top layer.

U3 starts automatically from SYS. Its output enables U7. The logic rail therefore comes up before the 12 V loads. The field switches start with their commands low.

|Block|Design choice and source|
|---|---|
|U3 buck|The 100 kΩ and 22.1 kΩ divider gives 0.596 × (1 + 100/22.1) = 3.29 V. C18 adds 47 pF of feed-forward compensation. C16 and C17 provide 22 µF each. TPS54302 pp4–5, 18, 21.|
|L1 6.8 µH|At 8.8 V input, 80% inductance and 290 kHz the ripple is 1.31 A peak to peak. A 600 mA step gives 1.26 A peak. Typical saturation is 6 A. TPS54302 pp4–5, 18 and FXL0630 pp3–5.|
|U7 boost|R21 and R22 set 0.600 × (1 + 191/10) = 12.06 V. C32 bypasses VCC with 2.2 µF. C67 closes the fast output loop with 100 nF. TPS61288 pp5–7, 16–18, 21.|
|L3 3.3 µH|At 5.8 V in, 12.6 V out, 88% efficiency, 2.31 µH and 440 kHz the estimated peak at 1.35 A out is 5.03 A. Typical saturation is 16 A. TPS61288 pp6–7, 16–18 and MWSA-S pp2, 8.|

Six 22 µF ceramics and the 100 µF polymer target at least 135 µF effective under bias, including 80 µF from C66. The polymer ESR limit is 24 mΩ (Panasonic 25SVPF100M pp1–2). With 9.33 Ω load and 3.96 µH, the estimated right-half-plane zero is 61.5 kHz. The 68 kΩ, 10 nF and 30 pF network targets about 3.76 kHz crossover at 135 µF using 180 µS and 13.5 A/V (TPS61288 pp16–18).

### Outputs · sheet 7

U8 and U9 isolate a shorted load from the other output. R30 and R31 set independent limits. The nominal current in amperes is 2000 divided by resistance in ohms. With 1% resistors and 15% device allowance the ranges are as follows (TPS1H200A-Q1 pp5–7, 11–15, 20, 23).

|Load|Resistor|Limit|Estimated start at low limit|
|---|---:|---:|---:|
|Siren|1.33 kΩ|1.265–1.747 A|49 ms for 1000 µF and 1.007 A|
|Sensors|3.90 kΩ|0.431–0.596 A|77 ms for 800 µF and 0.300 A|

C44 and C45 set about 106 ms of delay each from 330 nF × 1.45 V / 4.5 µA. R32 feeds the idle siren through 10 kΩ. Two remote 1 kΩ resistors in series hold the intact line below 2.14 V. A cut raises it towards FIELD. R98 and R99 bring that voltage to U13, which tells a cut, a short and a siren that stays without power apart. U9 uses voltage feedback because a light sensor load can resemble an open circuit. R27 keeps it off at reset.

R29 and R85 divide 10–12.6 V into 2.670–3.374 V at GPIO40. Their 27.4 kΩ and 10 kΩ values use 0.1% parts. The permitted range is 2.610–3.400 V across the logic supply limits (PICO-1 p18 and Yageo RT pp2, 5, 7).

## 3 · Supervision and reporting

### Controller and radios · sheet 5

The ESP32-S3-PICO-1 combines the processor, memory and 2.4 GHz radio. The 10 kΩ and 1 µF RUN network delays startup. SW1 selects recovery while GPIO46 stays low. The octal memory pins remain dedicated. ECC leaves 7.5 MiB of the 8 MiB PSRAM budget (PICO-1 v1.2 pp9–16, 29).

The E22 provides the independent 868 MHz path. Firmware starts SPI at 4 MHz, waits for BUSY, configures the 2.2 V TCXO supply on DIO3 and uses DIO2 for transmit switching. RX_EN gates reception (E22-M v1.5 pp6, 10, 13). The 1 kΩ series parts limit contention during startup (ESP32-S3 v2.2 pp18–19).

Each radio selects a ceramic antenna or coax with mutually exclusive links. The 2.4 GHz antenna starts with 1 pF, 2.7 nH and 3.9 nH. The 868 MHz network starts with a series jumper. The source match depends on the installed board. See PICO-1 p29, Johanson 2450AT18 p3, 0868AT43 p4 and [ANTENNAS](ANTENNAS.md).

### What ends the siren · sheet 8

The processor ends the siren after 15 minutes. U12 does so if the processor hangs with the siren on. It is a counter that runs only while the siren is switched on, and after 24.8 minutes (16.5 to 31 with every tolerance) it pulls the siren's input low and stays there until the processor switches the siren off. R91, C75 and R92 set its clock, D7 holds it, and U13 can read it (74HC4060 pp7–10).

### Supervision · sheet 9

U13 measures the 12 V terminals, the USB socket and the siren line, and switches U10, U11 and the charger. It sits on the I2C bus at address 0x10. Its outputs are inputs until the firmware sets them, so without firmware both supplies are on and the charger is off (TLA2528 pp14–22). R103 holds the charger off and hangs on the 3.3 V. Without the 3.3 V, for some milliseconds at every start or if U3 fails, the charger works by itself: at most 0.55 A from the supply, up to 8.4 V and 1 A into the pack, with its own timer and temperature limits. The firmware takes the adapter when it is good, and USB otherwise, and never switches both off.

U15 is a Hall sensor. A magnet of 10 × 3 mm in the wall holds it low. When somebody takes the box off the wall, the field goes and the panel raises tamper, like the lid switch (DRV5032 pp1, 5–7).

### Loops and local controls · sheets 6 and 7

A 2.2 kΩ end resistor remains in circuit when the detector is closed. Opening the contact adds 6.8 kΩ. This separates alarm from a short or cut. A 4.7 kΩ pull-up, 15 kΩ shunt and 1 kΩ line resistor place all four states within the ADC range. The 10 µF reservoir filters the cable. A 22 kΩ resistor and 100 nF capacitor isolate the ADC input. [ZONES](ZONES.md) derives the thresholds from PICO-1 pp18–19 and ESP32-S3 p66.

GPIO3 measures a scaled copy of the logic rail. The 2.2 kΩ and 10 kΩ divider also keeps the boot strap above 0.75 VDD (PICO-1 pp14–18). Each line clamp returns at the connector. DZ1–DZ8 stand off 33 V either way, and RZ13–RZ83 are 0.75 W, so a zone survives 12 V, 24 V DC and a 20 V AC transformer on its terminals. D11–D18 then lead what comes through into U14, a 2.5 V shunt, and the processor's inputs stay at 3.4 V or below, also when the board is off. A negative voltage ends in the lower half of the same diode, at about −0.75 V. That is lower than a pin of the processor should see, but RZ14–RZ84 let less than 1 mA through.

Q1 and Q2 drive the 12 V relay coils. Each 1315 Ω coil draws about 9 mA nominally. D4 and D5 carry turn-off current (G6K p3 and BAT54H p2). F4 and F5 open when a contact is shorted and close again when it has cooled: they hold 0.75 A at 25 °C and about 0.52 A in air of 63 °C, and trip at 1.5 A (nSMD075-24V p2). Q3 drives the magnetic buzzer at 2700 Hz and 50% duty (MLT-8530 p2). The lid closes SW2. PAIR shares the state LED through an open-drain pin. [FIRMWARE](FIRMWARE.md) defines the sampling interval and the power and alarm states.

## What revision B changed

|Revision A|Revision B|
|---|---|
|Two diodes joined USB and the adapter, and nothing on the board could tell which one carried the load.|Two switches, both voltages measured, one supply chosen.|
|An old alarm transformer would have destroyed the 12 V input.|The input stays shut for it, and the setup page says so.|
|The supply's plug also fitted the siren and the detectors.|J5 is a three-way socket. Its plug does not go into a two-way one.|
|Only the processor ended the siren.|A timer without a processor ends it too.|
|12 V on a zone terminal would have reached the processor.|It ends in a clamp.|
|A battery that was missing or had switched itself off was not noticed while the charger ran.|The charger looks for it, and wakes it.|
|The USB clamp let through up to 41 V, more than U10 takes.|26 V.|
|The charger worked without firmware.|It waits for the firmware.|
|Nobody noticed a box pulled off the wall.|A sensor does.|
|The relay contacts had no fuse.|Each has one that resets itself.|

Left as it was: the four two-way plugs for the siren, the detectors and the two relays still look alike. Swapping them breaks nothing. A siren on the detectors' socket sounds at once, and a siren that is missing from its own socket is reported as cut.
