# Cabinet fan controller · Rev B

**Design example, not built yet.** Designed by GPT-6.3 Astra, reviewed by a second AI (Claude).

The target is a 24 V cabinet supply, a 5 V / 2 A auxiliary rail and a thermostatically switched two-wire fan. No firmware. The fan voltage follows the input. The design assumes a dry, ventilated enclosure and 0–40 °C local air at simultaneous full load. The thermal calculation below is a screening estimate. There is no qualified continuous rating yet.

Open fan.kicad_pro in KiCad 10. Keep Cabinet.kicad_sym, Cabinet.pretty, both library tables and models/ together. The A4 sheet is also in fan.pdf. Read top left to right for the supply and bottom left to right for the thermostat. BUS, 5V and GND join the two rows.

|Terminal|Pin 1, square|Pin 2|Connection|
|---|---|---|---|
|J1|IN+|GND|18–30 V DC, nominal 24 V, upstream current and branch protection|
|J2|5V+|GND|Auxiliary equipment, 2 A design load, no backfeed|
|J3|FAN+|SW−|24 V fan, 1.5 A running, isolated negative lead|

Keep J3.2 clear of chassis and other returns. Grounding it bypasses Q1. Select a fan that starts at 16.5 V, tolerates 30 V continuously and survives the clamped pulses below. Assume ≤3 A start for ≤100 ms, infrequent starts and no sustained regeneration. A fan rated only for 24 V ±10% is unsuitable. Use short twisted supply and fan pairs. Green D5 indicates 5 V present. Red D6 indicates voltage across J3. Neither confirms a safe voltage or fan rotation.

## Electrical design

Data sources and pin checks are in the evidence tables below. Values described as allowances or assumptions are engineering choices.

### Input, transients and fan

F1 is a slow 4 A fuse. Budget 1 V total for D1, fuse and supply routing at low line, so BUS ≥17 V for the calculation. Allow 10 mA on the logic rail including D5 and 3.1 mA for D6. With a deliberately low 70% buck efficiency assumption, load = 5 × 2.01 = 10.05 W. Input ≈ 10.05/(0.70 × 17) + 1.5031 = 2.35 A, or 59% of F1. Starting estimate 3.85 A, giving 1.48 A²s in 100 ms versus nominal melting 34.4 A²s. F1 cold drop ≈44 mV and loss 0.103 W at 2.35 A. Stored input energy at 30 V = ½ × 200 µF × 30² = 90 mJ. Limit plug-in current separately. Even at 8 A the fuse may take 60 s. Coordinate the cabinet breaker, leads and supply foldback. Assume ≤50 A sustained prospective DC fault current and a separate pulse source for surge testing.

D4 is bidirectional so a reversed 30 V input stays below its 33.3 V breakdown minimum. D1 blocks reverse supply and discharge into the input. A charged 30 V BUS and −30 V input place 60 V on D1. At a negative 48.4 V clamp that becomes 78.4 V versus 100 V. The 20% capacitive derating on 5 A gives 4 A. Use MDD’s 0.85 V maximum at 5 A and 25 °C as a screening allowance for D1–D3. At 2.35 A, D1 dissipates about 2.00 W for an estimated 50 °C rise. The typical 25 °C/W assumes 9.5 mm leads on a PCB. Actual lead lengths and mounting differ here.

Assume isolated differential pulses at 25 °C with current limited **through D4**. ST DS1284 p3 note 3 gives Vcl = Vtest − Rd × (Itest − I).

- 8/20 µs, 62 A gives 64.3 − 0.176 × (156 − 62) = 47.76 V, about 2.96 kW peak. The short-wave rating is distinct from the 1500 W long-wave rating.
- 10/1000 µs, 5 A gives 48.4 − 0.361 × (32 − 5) = 38.65 V, 193 W. At 32 A the table gives 48.4 V. Use 48.4 V as a conservative common voltage budget at room temperature.
- U1 has 60 V operating and 63 V absolute limits, C1/C2 63 V. D3 returns fan turnoff current to BUS. With a starting flyback current of 1.5 A, budget Q1 drain ≈48.4 + 0.85 = 49.25 V, only 5.75 V spare before 55 V. At 156 A D4 itself permits 64.3 V. Exclude that pulse. Wiring inductance, hot clamp shift, regenerative fan energy and negative switching spikes all need measurement. D1 prevents energy returning to the source.

### Fixed buck and heat

Grounded pin 5 keeps U1 enabled. C4 is the 100 nF local ceramic for fast edges, paralleled with two 100 µF electrolytics for energy and ripple sharing. D2 cathode is at SW. D2 must carry the inductor current during the off interval. The vertical lead loop is a compromise. Form it tightly, band toward the board, and check SW undershoot against TI's −1 V steady-state limit.

- Continuous conduction approximation D = (5 + 0.85)/(BUS − 1.4 + 0.85) gives 0.356 at 17 V and 0.199 at 30 V. At 30 V, ΔI = 5.85 × (1 − D)/(52 kHz × 100 µH) ≈ 0.90 A peak-to-peak. At 150 µH it would be 0.60 A.
- Screen the high line at 5.275 V, zero switch drop, 42 kHz and 80 µH. D = 6.125/30.85 ≈ 0.199 and ΔI = 1.46 A. Peak 2.01 + 1.46/2 = 2.74 A below 3.5 A minimum limit. RMS ≈ √(2.01² + 1.46²/12) = 2.05 A. L1 winding loss ≈ 2.05² × 0.118 = 0.50 W at room temperature plus core loss. Its 5.3 A thermal and 12 A saturation figures are typical. For 1.5 × ripple ≤2.548 A the effective inductance must stay above 68.8 µH at 42 kHz. Verify versus bias and temperature. A further 20% drop from 80 µH would exceed this capacitor selection margin even though peak current remains below 3 A.
- D2 sizing floor 1.2 × 2.01 = 2.41 A. High-line average ≈ 1.61 A and loss ≈ 1.37 W, suggesting 34 °C rise at the catalog thermal resistance. The vertical mounting changes this. The regulator fault limit can reach 7.5 A and exceed D2's continuous rating.
- C1 + C2 ≥160 µF at −20% versus 100 µF minimum. Input RMS current ≈ 2.01√(0.356 × 0.644) = 0.96 A. With the conservative 10 kHz factor this pair budgets 2 × 0.761 × 0.95 = 1.45 A. TI lifetime estimate 1.2 × (5/17) × 2.01 = 0.71 A. Check sharing between the cans.
- C3 is 1000 µF, a value in TI's application circuit, with 2.60 × 0.98 = 2.548 A ripple allowance using the 10 kHz factor against 1.5 × 1.46 = 2.19 A required. R9 raises the capacitor leg above 30 mΩ for stability. At 1% low and another 60 °C × 1200 ppm/°C downward drift the resistor alone gives 43.2 mΩ. Ripple RMS 1.461/√12 ≈ 0.422 A, about 20 mV RMS and 8.4 mW. Approximate ripple using 18 mΩ catalog impedance as an ESR proxy and 800 µF minimum is 1.46 × (0.047 + 0.018) + 1.46/(8 × 42000 × 0.0008) = 100 mV peak-to-peak. Measure real ESR, startup pulses and stability with downstream capacitance across J2. Low ESR loads can bypass the damping.
- A 30 mm × 2 mm × 35 µm trace at assumed resistivity 17.2 nΩ·m has 7.37 mΩ, or 17 mV at 2.35 A. The high-current trunks use 1.8–2 mm with short narrower sections at devices. Returns use the rear fill. Check J2 voltage at the screws under load.

**Two-layer thermal screen.** At 17 V and 2 V saturation, D ≈ 5.85/15.85 = 0.369. Switch conduction ≈ 2 × 2.01 × 0.369 = 1.48 W. Add 30 V × 10 mA = 0.30 W bias and an assumed 0.40 W switching allowance. This deliberately combines different corners, giving about 2.184 W using unrounded duty. To keep junction below 125 °C in 40 °C air requires effective resistance below 38.9 °C/W including local heating.

KiCad filled-polygon areas on the actual two layers are approximately 1619 mm² for the main top GND region and 3661 mm² for the bottom. A separate 147 mm² front region is excluded. There are 18 vias around the top and sides of the grounded tab, outside its solder land. For 1.6 mm length, 0.4 mm bore, assumed 18 µm plating and copper conductivity 390 W/(m·K), a simple parallel barrel model gives 0.0016/(18π × 0.0004 × 0.000018 × 390) ≈ 10 K/W between faces before spreading. The rear area is not simply added to the top area.

TI p10 gives 32 °C/W at ≥1032 mm², 37 at 645 mm² and 50 at 323 mm². These imply 110, 121 and 149 °C respectively. Cutouts, necks and other hot parts reduce effective area. At 37 °C/W only 4 °C of additional local heating remains. With 10 °C additional heating the required resistance is ≤34.3 °C/W. A board-wide loss screen adding U1, D1, D2, L1, F1 and hot Q1 is about 6.3 W before minor losses. These estimates do not establish 40 °C performance. Test at 2 A with fan off and on, including still air and the actual enclosure. Reduce load or supply additional airflow if necessary.

### Thermostat and drive

RT1 and R1 form TEMP on U2−. At 25 °C RT1 sees 5 × 10/66 = 0.758 V, 75.8 µA and 57 µW. At 1 mW/°C the nominal self-heating estimate is 0.057 °C. R1 must exceed 5.275 V/0.1 mA = 52.75 kΩ even at low tolerance. 56 kΩ × 0.99 gives 55.44 kΩ and limits current to 95.2 µA. C6 gives a nominal (56k || 10k) × 100 nF = 0.85 ms time constant at 25 °C. Its initially discharged state can cause a fan pulse at startup. C5 is the local 100 nF bypass near pin 5.

R2 supplies SET on U2+. RV1 pins 1 and 2 are tied so loss of wiper contact leaves the full track, favoring cooling. RT1 open inhibits the fan, short commands on. Increasing temperature decreases TEMP. At crossover the divider ratios are equal. Define b = 4.7 + effective pot resistance in kΩ. With CMD low, SET's lower leg is b || 2200. With CMD high its upper leg is 100 || 2200. Thus for ideal rail swing, in kΩ,

- R_on = 56 × b / [100 × (1 + b/2200)]
- R_off = 56 × b × (1 + 100/2200) / 100
- T = 1/[1/298.15 + ln(R/10)/3380] − 273.15 °C.

R2 = 100 kΩ and R3 = 4.7 kΩ set the hot end near 2.63 kΩ, with the 10 kΩ track adding roughly 5.6 kΩ span. R4 = 2.2 MΩ changes the midpoint resistance ratio by (1 + 100/2200)(1 + 9.7/2200) ≈ 1.050 for roughly 1.4 °C deadband. Divider current ≤5.275/99k = 53.3 µA gives <32 µW in an 11 kΩ track. R4 power ≤5.275²/2.178M = 12.8 µW. R1 dissipates ≤0.51 mW.

|RV1 effective kΩ|On / off kΩ|On °C|Off °C|Difference °C|
|---:|---:|---:|---:|---:|
|0|2.626 / 2.752|64.86|63.30|1.57|
|2.5|4.019 / 4.215|51.07|49.59|1.48|
|5|5.408 / 5.679|42.09|40.66|1.43|
|7.5|6.794 / 7.143|35.52|34.12|1.40|
|10|8.177 / 8.606|30.39|29.00|1.39|

Decimals show calculation precision only. Midpoint slope magnitude ≈ 5 × 56 × 5.408/(56 + 5.408)² × 3380/315.24² = 13.7 mV/°C. A 10 mV offset contributes about 0.73 °C. Internal hysteresis, output headroom, divider tolerances, beta error, the ±10% pot and thermal bias add uncertainty. The beta fit extrapolates above 50 °C. A first-order estimate of the copper heat path along 15 mm is 2 × 390 × 0.00015 × 0.000035 / 0.015 = 0.27 mW/K. The FR-4 and air paths remain. Test the difference between RT1 and a shielded air probe at low and full load. Adjust RV1 on a slow rising ramp, then verify the falling trip. Keep the tongue away from direct fan discharge.

R5 limits initial charging to about 5.275/990 = 5.33 mA. R6 discharges the gate and consumes about 50 µA high. Assuming 4.75 V and a 0.7 V drop, worst resistor ratio gives 4.05 × 99/(99 + 1.01) ≈ 4.01 V. This is marginal and interpolates driver conditions. Verify ≥4 V on the actual gate. At 48 nC and assumed 2 mA average, switching takes about 24 µs. At 1.5 A, 35 mΩ gives 53 mV and 79 mW, or 158 mW at double resistance. Check starting and stalled currents.

D5 with R7 gives approximately (5 − 2.8)/1k = 2.2 mA. D6 with R8 gives (23.1 − 2)/10k = 2.11 mA. These use reference Vf values at other currents. Worst normal resistor powers assuming zero LED drop are 5.275²/990 = 28 mW and 30²/9900 = 91 mW. At 48.4 V R8 could see 237 mW briefly. Verify pulse endurance and visibility. D3 limits D6 reverse voltage during normal flyback.

## Evidence and library checks

Pages refer to the stated edition or the SheetsData document keyed by the BOM's LCSC number. Distributor inventory and order-code listings are unpaginated. Pad dimensions are measured from the project library in mm. Stock symbols were checked by pin number against the corresponding device. Diode band or LED K is pad 1. All resistors, ceramic capacitors, L1, F1 and the bidirectional TVS are interchangeable end for end.

|Part and document|Data used and comparison|
|---|---|
|U1 [TI LM2576/LM2576HV SNVS107G](https://www.ti.com/lit/ds/symlink/lm2576.pdf) pp3–7|p3 HVS 1 VIN, 2 switching OUT, 3 GND including tab, 4 feedback, 5 active-low enable. Verified against local HVS-5 derived from the HVS-12 base of KiCad's fixed family. p4 HV absolute 63 V, output −1 V steady, operating junction −40 to 125 °C, absolute 150 °C. KTT/KC simulated θJA 42.6/32.4 °C/W, note 3. p5 HV 5 V, 8–60 V in at 0.5–3 A. The printed HV limits are transposed, so 4.75–5.275 V is a screening span. p6 oscillator 52 kHz typical, 42–63 kHz over temperature. p7 1.4 V typical, 2 V maximum saturation at 3 A, 3.5–7.5 A limit, IQ ≤10 mA.|
|U1 same PDF pp10, 15–16, 19–21, 26, 31, 44|p10 Fig 6-17 copper thermal points above. p15 ≥100 µF and Eq 2. p16 ESR below 30 mΩ risks instability, ripple ≥1.5 × ΔI. pp19–20 fixed circuit 1000 µF and catch diode ≥1.2 × load. p21 Fig 8-5. p26 short low impedance grounds. p31 HVSX-5.0/NOPB KTT. p44 KTT0005B 1.7 pitch, 1.07 × 2.16 lead lands, 10.8 tab width. KiCad TO-263-5_TabPin3 has 1.1 × 4.6 extended leads at 1.7, 9.4 × 10.8 ground land, four paste windows. Check paste volume and tab voiding on assembly.|
|F1 [Littelfuse 452/454, 26 June 2024](https://datasheet.ersaelectronics.com/static/datasheets/littelfuse/littelfuse-045202-5mrl.pdf) pp1,2,4|p1 200% opens in 1–60 s. p2 004 is 4 A, 125 V, 50 A interrupt at 125 V AC/DC, 18.6 mΩ cold, 34.40 A²s nominal. p4 452 package and pad drawing, 1.96 × 3.15 lands with 2.95 gap. Exactly the KiCad NANO2-451_453 geometry. Device Fuse symbol.|
|D1–3 MDD (Microdiode Electronics) SR520 THRU SR5200, Rev 2024A1 p1, SR5100 column, C36491|100 V recurrent, 5 A average with 9.5 mm leads, 20% capacitive reduction, 150 A single 8.3 ms half sine surge, VF ≤0.85 V at 5 A and 25 °C, typical θJA 25 °C/W on PCB with 9.5 mm leads (note 2). DO-201AD body 7.20–9.50 long, Ø5.0–5.6, leads Ø1.2–1.3 and ≥25.4 long each. D_Schottky 1 K, 2 A. DO-201AD Ø1.6 holes, 3.2 pads. D1 horizontal 15.24 pitch. D2/D3 5.08 upright with anode bent down.|
|D4 [ST SMCJ30CA-TR DS1284 rev 11](https://www.st.com/resource/en/datasheet/smcj30ca.pdf) pp1,3,6–7,10|p1 1500 W. p3 30 V working, 33.3 V minimum breakdown, 48.4 V at 32 A with 0.361 Ω long pulse and 64.3 V at 156 A with 176 mΩ short pulse. pp6–7 SMC 7.75–8.15 overall, recommended 1.54 × 3.14 pads with 5.11 gap. D_SMC uses 3.3 × 2.5 at 6.8 pitch with extra toe and heel length but narrower width. Inspect fillets. D_TVS has two equivalent pins. p10 FBR marking.|
|L1 SXN SMMS1770 C2976973 pp1,3|p3 101M 100 µH ±20% at 100 kHz, DCR 110/118 mΩ typical/max, 12 A typical saturation, 5.3 A typical temperature-rise current. p1 17.5 ±0.5 × 17.15 ±0.30 × 7 max, land drawing 19.5 outer, 12.5 inner and 12.4 wide. L_SXN_SMMS1770 uses 4 × 14 at ±7.75, matching outer span with additional copper. Device L.|
|C1–3 Panasonic FR C407952 and C128518 pp1,5, [J101 model](https://industrial.panasonic.com/ww/products/pt/aluminum-cap-lead/models/EEUFR1J101) and [V102 model](https://industrial.panasonic.com/ww/products/pt/aluminum-cap-lead/models/EEUFR1V102)|p1 ±20%, correction factors 0.95 and 0.98 at 10 kHz. p5 100 µF 63 V, 761 mA, 63 mΩ, Ø10 × 12.5 and 1000 µF 35 V, 2600 mA, 18 mΩ, Ø12.5 × 20. Ripple 100 kHz at 105 °C, impedance 100 kHz at 20 °C. Ø0.6 leads, pitch 5. Radial footprints Ø10/12.5, 5 pitch, holes 1/1.2. C_Polarized 1 positive, 2 negative. C3 negative is ESR.|
|D5 [NationStar NCD0805G1 drawing](https://uploadcdn.oneyac.com/attachments/files/brand_pdf/nationstar/NCD0805G1.pdf) printed p1 and C84260 electrical table p1. D6 NCD0805R1 C84256 pp2–3|Green mark at K pin 1, body 2 × 1.2, recommended gap 0.90 and outer 2.50. Green 20 mA max, 2.5/2.8/3.6 V at 5 mA. Red p2 2 × 1.25, 1 K. p3 25 mA max, 1.6/2.0/2.6 V at 20 mA. Both reverse 5 V. LED_0805 lands 0.975 × 1.4 on 1.875 pitch, gap 0.90. LED symbol 2 A.|
|R9 [Yageo RL1206FR-070R047L](https://yageogroup.com/component-documentation/download/specsheet/RL1206FR-070R047L) p1|47 mΩ ±1%, ±1200 ppm/°C, 0.25 W at 70 °C, 0.1 V continuous at rated power. 3.1 × 1.6 body. Device R with 1.125 × 1.75 pads at 2.925.|
|J1–3 [Kefa KF301-5.0 drawing](https://www.estartrade-ic.com/wp-content/uploads/2023/08/KF301-5.0-2P-datasheet.pdf) p1|2 poles at 5 pitch, 7.7 depth, 10 high, Ø1 pins, Ø1.20 +0.10/−0.00 holes. UL 16 A and 300 V. Conn_01x02 numbering assigned here. MX126 proxy has 5 pitch, 7.8 depth and 2.8 pads. 1.30 drills give (2.80 − 1.30)/2 = 0.75 nominal ring. Mouths face outward.|
|C4–6 Samsung CL21B104KCFNNNE, SheetsData C28233 p62 row 163|CL21B104KCFNNN# 100 nF ±10%, X7R, 100 V, 1.35 maximum thickness. C28233 listing specifies 0805. Nonpolar C symbol and two 1.00 × 1.45 pads at 1.90 pitch.|
|Q1 [Infineon IRLZ44NPbF](https://www.infineon.com/assets/row/public/documents/24/49/infineon-irlz44n-datasheet-en.pdf) pp 1, 2, 8|p1 55 V, gate ±16 V, front G D S and drain tab. p2 maximum 35 mΩ at 4 V gate, 21 A and 25 °C, total charge 48 nC at datasheet test point. p8 TO-220AB 2.54 pitch. Q_NMOS_GDS 1 G, 2 D, 3 S. TO-220-3_Vertical holes enlarged to 1.2, pads 1.905 × 2.|
|U2 Microchip MCP6561T-E/OT, SheetsData C117501 pp 1, 3, 15, 18 and [OT drawing p27](https://atta.szlcsc.com/upload/public/pdf/source/20171228/C153284_15144475883461215034.pdf#page=27)|p1 rail-to-rail input, push-pull. p3 1.8–5.5 V, IQ 130 µA max at 25 °C, ±10 mV offset and 1–5 mV hysteresis at VCM = VSS, high ≥VDD−0.7, low ≤0.6 at specified 3/8 mA loads for 1.8/5.5 V. p15 standard MCP6561 column 1 OUT, 2 VSS, 3 +, 4 −, 5 VDD, exactly Comparator MCP6561-OT. Avoid R and U pin variants. p18 10–100 nF within 2 mm, C5 adjacent. OT SOT-23-5 0.95 pitch matches pads 1.325 × 0.60 at 0.95 on the three-pin side.|
|RT1 Murata NCP18XH103F03RB, SheetsData C13564 p2|10 kΩ ±1% at 25 °C, B25/50 3380 K ±1%, B25/80 reference 3428 K. 5 V max, 0.1 mA operating at 25 °C, typical dissipation 1 mW/°C. 1.6 × 0.8 nonpolar Thermistor_NTC on R_0603 with 0.80 × 0.95 pads at 1.65 pitch.|
|RV1 [Bourns 3296W-1-103LF](https://www.bourns.com/docs/Product-Datasheets/3296.pdf) pp 1–2|p1 ±10%, 0.5 W at 70 °C, 2 wiper between 1 and 3. p2 W inline 2.54 pitch, approximately 0.51 leads. 103 = 10 kΩ per C34846 listing. R_Potentiometer pin 2 wiper matches 3296W_Vertical with pads 1, 2, 3 at x = 0, −2.54, −5.08, Ø0.8 drills.|
|R1–8 UNI-ROYAL 0805W8F series, SheetsData C17414 p4 and BOM listing IDs|p4 2.00 × 1.25 nominal, 1/8 W at 70 °C for standard series. F parts 1% per listings. Four-digit codes use first three digits × 10^last in ohms. 5602 = 56k, 1003 = 100k, 4701 = 4.7k, 2204 = 2.2M, 1001 = 1k, 1002 = 10k. R symbol, two interchangeable pads 1.025 × 1.4 at 1.825.|

## Fabrication and assembly

76 × 56 mm at the outline centerline, **16 mm wider and 16 mm taller** than 60 × 40, or 11 mm more in each dimension than A. The extra width keeps the 17.5 mm magnetics and output can clear of the switch and makes room for the input fuse and wider suppressor. The extra height puts copper around the regulator, separates the control row from SW and leaves room for the mounting pattern and isolated sensor. Four insulated M3 standoffs at (4,4), (72,4), (4,52), (25,52) mm from top left, positive down. Limit heads to 6 mm diameter. Support the board at the connectors when tightening. Never clamp the tongue.

Order 1.6 mm FR-4, two layers, 1 oz copper on each, black mask, white print, routed outline. The 2 mm open slot is in Edge.Cuts. Allow the router radius at its root. The mask web minimum is 0.10 mm. Front paste only. The rear legend is the SheetsData logo alone, 4 mm tall, with no via under it. gerbers/ uses the original KiCad sheet origin, including both metric Excellon files. The job file counts the outline stroke in its bounding box.

[JLCPCB published PCB capabilities](https://jlcpcb.com/capabilities/pcb-capabilities), accessed 2026-12-26, unpaginated. Rules below are in mm. Common limits are set conservatively where KiCad combines categories.

|Feature|Published two-layer 1 oz limits|Project|
|---|---|---|
|Track and spacing|0.10/0.10, different-net SMD lands 0.15|0.10 width, 0.15 clearance floor, 0.20 default net class|
|Plated ring|0.18 minimum, 0.25 preferred|0.18 minimum, vias 0.8/0.4 give 0.20, all component rings ≥0.25|
|Hole clearance|Via and NPTH to track 0.20, PTH 0.28|0.28|
|Hole to hole|0.20 via, 0.45 pad|0.45|
|Via drill/diameter|0.15/0.25, preferred drill ≥0.20|0.30/0.50 floors plus ring rule|
|Routed edge, nonplated slot|0.20 copper setback, 1.0 slot|0.50 setback, 1.0 groove setting, 2.0 actual opening|
|Legend|1 high, 0.15 stroke, 0.15 pad clearance|1 / 0.15 / 0.15, board labels 0.16 stroke, logo 0.16 at its thinnest|
|Finished PTH tolerance|+0.13/−0.08|1.30 terminal holes finish at 1.22–1.43 versus 1.00 nominal pins and Kefa’s 1.20–1.30 range|

CPL.csv includes all 31 devices on Top in millimeters, X right, Y up, negative Y as in the fabrication data. Rotation is KiCad front-view counterclockwise modulo 360. Used footprint origins for SMT and upright diodes. For the other leaded parts moved pin-1 anchors to nominal body centers using the project geometry. Confirm JLC's library rotation and placement preview, especially U1, U2, polarized parts and outward-facing terminals. Assemble SMT first. Hand fit formed diodes and other through-hole parts if the assembler cannot insert them. Check the resistor, ceramic, trimmer and mounting clearances with physical samples before volume assembly.

The SheetsData logo footprint is ours, from our brand files. The other local symbols, footprints and STEP files derive from the [KiCad 10 libraries](https://www.kicad.org/libraries/license/) by KiCad library contributors, CC BY-SA 4.0 with the KiCad exception. Changes include the HVS value alias, Q1 drills, silk widths and project-relative models. The terminal and fuse STEP files are simplified dimensional proxies drawn for this project. The terminal shell covers the physical envelope. Screw heads and wire openings are illustrative. Other generic models also omit tolerances.

### Procurement snapshot

SheetsData check_bom on BOM.csv, 26 December 2026. Most counts are from LCSC. The snapshot does not establish JLCPCB assembly availability. No inventory reserved. RT1 is flagged NRND. Retained it for the characterized curve and available inventory. Requalify any replacement against the same B interval, tolerance and dissipation.

|Order code|LCSC|Stock (units, mostly LCSC) · 26 December 2026|
|---|---|---:|
|KF301-5.0-2P|C474881|76610|
|0452004.MRL|C99551|9155|
|SR5100|C36491|21375|
|SMCJ30CA-TR|C133648|1799|
|LM2576HVSX-5.0/NOPB|C41906|708|
|SMMS1770-101M|C2976973|1496|
|EEUFR1J101|C407952|505|
|EEUFR1V102|C128518|893|
|RL1206FR-070R047L|C728500|3700|
|IRLZ44NPBF|C38774|3560|
|MCP6561T-E/OT|C117501|5596|
|3296W-1-103LF|C34846|24954|
|NCP18XH103F03RB|C13564|598030|
|CL21B104KCFNNNE|C28233|685670|
|NCD0805G1|C84260|331890|
|NCD0805R1|C84256|2657150|
|0805W8F5602T5E|C17756|149700|
|0805W8F1003T5E|C149504|1458600|
|0805W8F4701T5E|C17673|1132500|
|0805W8F2204T5E|C26113|20500|
|0805W8F1001T5E|C17513|25117600|
|0805W8F1002T5E|C17414|23737700|

## Case

A printed case for a 35 mm DIN rail with a 1 mm flange, 82 × 62 × 36 mm without the clip. Designed by Claude around the 3D model of this board and checked against it: no part touches. Measured from the solids, not printed yet.

- C3 is drawn at its real 20 mm and may be 2 mm taller. The stock KiCad model of the footprint is 12.5 mm.
- The wall between the board and the sensor passes through the 2 mm slot with 0.5 mm on either side.
- **Load in the closed case: 1 A on the 5 V output in 40 °C air.** Estimated air inside about 60 °C, regulator junction 88–94 °C typical and 109–119 °C with every worst case together. At 2 A the same estimate gives up to 180 °C, so the full 2 A is for the open board or forced air.
- Hang the sensor's end down and leave 10 mm free on both long sides.
- ASA or ABS. D1 runs hot about 2 mm from the wall, where PETG would soften.

Printing, screws and assembly are described at the top of case.py.

## Limits

KiCad 10.0.1 ERC and refilled DRC with schematic parity returned zero violations, zero unconnected pads and zero footprint errors. Reports include the project’s ignored checks. No individual clearance waivers. The top and oblique renders and a raster of fan.pdf were inspected. These checks cover database consistency and nominal geometry only. No prototype, temperature, loop stability, fault, surge, emissions, immunity or endurance results exist.

- If U1 fails short, the input voltage can reach the 5 V output at J2. There is **no independent 5 V fault cutoff**.
- An open RT1 leaves the fan off. Never rely on this thermostat as the only protection against overheating.
- Use insulated mounting hardware because ground copper runs under the screw heads.
- Expect C1 beside D1 to run hot. Measure its case temperature at full load and check capacitor life.
- Check rotation in JLCPCB’s placement preview before approving assembly.

Before connecting real equipment, inspect polarity and exposed tab clearance, check resistance, and start with a protected bench supply and dummy loads. Test 18, 24 and 30 V including unloaded startup, 0.5, 1 and 2 A and load steps with the intended cable and capacitance. TI's tabulated regulation starts at 0.5 A. Check oscillation, ripple, drain and switch-node excursions with short probe returns. Log tab, case, capacitor and air temperatures to equilibrium with the fan off and on, then repeat the threshold sweep. Verify fan starting, stall, reverse input, hot plug, branch protection, downstream fault protection and each proposed surge on controlled fixtures. The calculations above are design targets for these tests.
