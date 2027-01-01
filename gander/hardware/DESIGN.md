Design example, not built yet.

# Gander · circuit design

The controller keeps eight loops under local supervision when mains power or the network fails. Sheet 1 of [the schematic](Gander.pdf) shows the external kit. The remaining sheets follow the signal and power paths. Page numbers refer to the listed manufacturers’ datasheets. Load budgets, timing policies and calculated limits are design choices.

## 1 · Inputs and storage

### USB and adapter · sheet 2

U4 negotiates power on CC1 and CC2. This leaves D+ and D− available to the processor. U6 protects the data lines. TV5 protects the configuration pins. U10 limits inrush and blocks reverse current into USB. D1 blocks current into the adapter. The higher available voltage after losses supplies IN.

|Selection|Reason and source|
|---|---|
|R51 14 kΩ, R52 4.53 kΩ|U4 requests 15 V at 1.5 A with lower offers allowed. HUSB238 rev 2.0 pp8–9, tables 5–6.|
|C68 4.7 µF|Local bypass at VIN allows margin over the 1 µF recommendation for ceramic bias loss. HUSB238 rev 2.6 pp4, 9.|
|R78 and R79 22 Ω|Series damping sits at U1. Espressif hardware guidelines p21. U6 follows USBLC6-2SC6 pp1, 10.|
|R67 470 kΩ, R77 1.5 kΩ|The enable feed exceeds 350 kΩ. The current limit is about 3334/1500 = 2.22 A. TPS25947 pp7–11, 22, 29.|
|130 kΩ over 10 kΩ, C48 10 nF|Overvoltage trips at 16.24–17.46 V. The ramp is about 0.2 V/ms. TPS25947 pp7–11, 29.|
|C19 100 nF, C54 and C69 4.7 µF each|C19 bypasses IN locally. C54 stores charge on UC. C69 holds up OUT at the switch. TPS25947 pp61–63.|
|F1 and F2 3 A, F3 7 A|The adapter and USB fuses are rated 32 V DC. The pack fuse is rated 24 V DC. All have a 50 A interrupt rating. Bourns SF-1206F p1.|

TV1 stands off 15 V on the adapter side. TV4 stands off 22 V on USB. Both divert transient current to ground. Their specified clamps are 24.4 V at 24.6 A and 41 V at 35 A respectively (SMBJ15CA p3 and ESDA25P35 p2). The latter exceeds U10's 28 V absolute limit. The design relies on source impedance and transient energy limits. The last section names a clamp that stays lower. D1 and D2 use 60 V Schottky diodes. The loss allowance uses 0.70 V at 5 A and 25 °C (B560C p2).

### Charger · sheet 3

U5 bucks or boosts IN and can supplement it from the pack. The two-cell pack reduces the current required to support the siren. D2 conducts on reverse insertion downstream of F3. Use a protected pack and a keyed, metered harness.

|Selection|Reason and source|
|---|---|
|R66 8.2 kΩ|The charger starts autonomously in 2S mode at 750 kHz. CE is low for recovery. BQ25798 pp25–30, 69.|
|R68 26.7 kΩ, R16 10 kΩ|The external limit holds startup near 0.385 A at 4.8 V REGN. POWER gives the tolerance range. BQ25798 pp5, 15, 27.|
|R80 6.34 kΩ, R84 36.5 kΩ|A 10 kΩ bead sets the cold and hot cutoffs near 0 and 50 °C. BQ25798 pp13–14, 40–46 and Vishay NTCLE100E3 pp2, 4.|
|L2 2.2 µH|At 15.75 V, 1.76 µH and 675 kHz the ripple bound V/(4Lf) is 3.32 A peak to peak. The 5.44 A peak estimate is below the typical 10 A saturation current. BQ25798 pp133–135 and FXL0630 pp3–5.|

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

C44 and C45 set about 106 ms of delay each from 330 nF × 1.45 V / 4.5 µA. R32 feeds the idle siren through 10 kΩ. Two remote 1 kΩ resistors in series hold the intact line below 2.14 V. A cut raises it towards FIELD. U9 uses voltage feedback because a light sensor load can resemble an open circuit. R27 keeps it off at reset.

R29 and R85 divide 10–12.6 V into 2.670–3.374 V at GPIO40. Their 27.4 kΩ and 10 kΩ values use 0.1% parts. The permitted range is 2.610–3.400 V across the logic supply limits (PICO-1 p18 and Yageo RT pp2, 5, 7).

## 3 · Supervision and reporting

### Controller and radios · sheet 5

The ESP32-S3-PICO-1 combines the processor, memory and 2.4 GHz radio. The 10 kΩ and 1 µF RUN network delays startup. SW1 selects recovery while GPIO46 stays low. The octal memory pins remain dedicated. ECC leaves 7.5 MiB of the 8 MiB PSRAM budget (PICO-1 v1.2 pp9–16, 29).

The E22 provides the independent 868 MHz path. Firmware starts SPI at 4 MHz, waits for BUSY, configures the 2.2 V TCXO supply on DIO3 and uses DIO2 for transmit switching. RX_EN gates reception (E22-M v1.5 pp6, 10, 13). The 1 kΩ series parts limit contention during startup (ESP32-S3 v2.2 pp18–19).

Each radio selects a ceramic antenna or coax with mutually exclusive links. The 2.4 GHz antenna starts with 1 pF, 2.7 nH and 3.9 nH. The 868 MHz network starts with a series jumper. The source match depends on the installed board. See PICO-1 p29, Johanson 2450AT18 p3, 0868AT43 p4 and [ANTENNAS](ANTENNAS.md).

### Loops and local controls · sheets 6 and 7

A 2.2 kΩ end resistor remains in circuit when the detector is closed. Opening the contact adds 6.8 kΩ. This separates alarm from a short or cut. A 4.7 kΩ pull-up, 15 kΩ shunt and 1 kΩ line resistor place all four states within the ADC range. The 10 µF reservoir filters the cable. A 22 kΩ resistor and 100 nF capacitor isolate the ADC input. [ZONES](ZONES.md) derives the thresholds from PICO-1 pp18–19 and ESP32-S3 p66.

GPIO3 measures a scaled copy of the logic rail. The 2.2 kΩ and 10 kΩ divider also keeps the boot strap above 0.75 VDD (PICO-1 pp14–18). Each line clamp returns at the connector. SMF15A pp1–3 specify 15 V stand-off and 1 µA leakage.

Q1 and Q2 drive the 12 V relay coils. Each 1315 Ω coil draws about 9 mA nominally. D4 and D5 carry turn-off current (G6K p3 and BAT54H p2). Q3 drives the magnetic buzzer at 2700 Hz and 50% duty (MLT-8530 p2). The lid closes SW2. PAIR shares the state LED through an open-drain pin. [FIRMWARE](FIRMWARE.md) defines the sampling interval and the power and alarm states.

## For the next revision

These points need new copper. Rev A works around them with its firmware or with a line in the instructions.

- **Two supplies that know each other.** USB and the 12 V adapter meet in two diodes, and the board cannot measure which of them carries the load. The next board should measure both and choose one.
- **An input that survives the wrong supply.** The 12 V terminals take regulated direct current only. An old alarm transformer gives about 16 V AC, which is up to 24 V at its peaks, and the clamp TV1 would burn. The next input should accept AC or block it.
- **Stronger clamps at USB.** TV4 can let 41 V through at 35 A, while U10 survives 28 V. ESDA20P50-1U1M stands off 18 V, limits to at most 31 V at 40 A and has the same package and land pattern (ST DS14419 rev 4, table 2 and pp9–10). It can take TV4's place on Rev A. JLCPCB had none in stock on 27 December 2026, so the parts list keeps the original. TV5 on the CC pins starts to conduct at 25 to 30 V, but the CC pins of U4 are rated 25 V. They need a clamp that starts lower.
- **A siren timer in hardware.** Today the processor ends the siren after 15 minutes. A small timer of its own should do that even when the processor hangs.
- **Clamps at the zone inputs of the processor.** They would protect it from a wrong voltage on a zone terminal, also when the board is off.
- **Plugs that fit in one place only.** The five two-way plugs can be swapped. The next board should code the supply, the siren, the detectors and the two relays differently.
- **A contact towards the wall.** The lid switch notices an open cover. It does not notice when somebody pulls the whole box off the wall.
- **Fuses for the relays.** The gate and light contacts are not fused on the board.
