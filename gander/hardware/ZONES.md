# Eight supervised loops

Repeat for i = 1…8. The first digit identifies the zone, so RZi3 in zone 2 is RZ23. Give each loop its own return conductor, separate from sensor power. At the far end put **both** resistors inside the detector, after the last metre of wire. Use one dry contact per zone. Use separate power pairs for PIRs. The normal contact is closed.

```
3V3 ─ 4k70 RZi1 ─┬─ Si ─ 1k00 RZi3 ─ Zi ── 50 m ── 2k20 REi1 ──┬─ NC ─────┬─ return
                 │                    │                         └─ 6k80 REi2┘
                 ├─ 15k RZi2 ─ GND    └─ DZi, 33 V both ways ─ field GND
                 ├─ 10 µF CZi1 ─ GND
                 └─ 22k RZi4 ─ ADCi ─ 100 nF CZi2 ─ GND
                                └─ D1i ─ 2.5 V clamp U14
```

Values are design selections. Ranges below require ±1% **in service** for all six resistors, including temperature and ageing. Bin or use tighter parts if needed. RE parts go on insulated field tags. Replace any single end-of-line resistor with the pair shown. Wet contacts, electronic open collectors, multiple detectors, bridging the correct resistor into the line and cross-shorts to other zones are outside this four-state model. A short across the contact alone looks closed.

## Limits and reproducible calculation

A 50 m run uses 100 m of copper. Limit the resistance of the leads, terminals and closed contact to 30 Ω at operating temperature. Keep pair capacitance below 100 pF/m (5 nF total). Require at least 1 MΩ of insulation resistance. These limits apply to the installed pair. For example 0.2 mm² at assumed hot 0.021 Ω mm²/m gives 10.5 Ω before contacts. Intact line resistances in the table are acceptance bounds measured at the terminal with the board removed. Use contacts suitable for the available sub-mA wetting current.

See ESP32-S3-PICO-1 v1.2 pp11–12,19 tables 3-5/6 and [S3 v2.2 p66](https://documentation.espressif.com/esp32-s3_datasheet_en.pdf#page=66), tables 5-5/6. Use ADC1 with ATTEN3. The calibrated range is 0–2900 mV. The total error allowance is ±50 mV after hardware and software calibration. DNL ±4 LSB and INL ±8 LSB describe nonlinearity, already covered by the total error allowance under test conditions. The reference conditions use 100 nF at the pin, a DC signal, 25 °C and Wi-Fi disabled. PICO p18 quotes 50 nA digital input leakage. The input bias budget is 90 nA, or 2 mV through 22 kΩ. Sampling error has a separate allowance.

## Measure the rail on GPIO3

R3 (2.2 kΩ) and R4 (10 kΩ) divide the rail. C9 (100 nF) sits across R4. With 1% parts the ratio is 0.817–0.823. This gives 2.53–2.87 V and holds the strap above 0.75 VDD (PICO pp14–18). The divider must settle before RUN rises. Retain default USB JTAG. Calibrate the fitted ratio and channel against a meter at two rails. Sample beside the loop readings. Require reconstructed rail error ≤35 mV over temperature or report trouble.

Use **3300 × calibrated ADC mV / measured rail mV**. Set U = RZi1, D = RZi2 and L = RZi3 plus the line resistance. The parallel resistance is H = 1/(1/U + 1/D + 1/L). The ideal ratio is H/U. For each state vary every resistor ±1%, line within bounds and rail 3100–3480 mV. Expand pin voltage by H × 10 µA leakage + 2 mV bias + 50 mV calibration + 40 mV noise, acquisition and thermal allowance. Apply the rail error with the opposite sign in the denominator.

|Line|Ω|Predicted mV|Accept normalised mV|
|---|---:|---:|---:|
|Short|0–30|428–686|0–750|
|Closed|2178–2252|1043–1339|950–1430|
|Alarm open|8910–9120|1689–2017|1550–2040|
|Cut|≥1 M|2329–2691|2230–2900|

The smallest predicted separation is 312 mV between alarm and cut. Retain the prior state in a guard band for at most 500 ms, then report resistance trouble. Saturation, ADC failure and persistent instability are trouble. Trigger an alarm on opening when armed. Log shorts and cuts as tamper even when disarmed. Use contacts that are closed when all is quiet: the setup has no option for the other kind. With PIR power shed, indicate those zones unavailable and continue electrical supervision. Suppress spurious motion reports during the detector’s specified restart interval.

## Timing and immunity

- Require effective 6–12 µF on Si and 80–120 nF at ADC. With H at most 3.62 kΩ, the main time constant stays below 44 ms. The pin filter adds up to 2.7 ms and the cable adds up to 19 µs. Wait 250 ms after startup. Discard the first conversion after each channel change. Take the median of nine calibrated samples per channel every 20 ms. Require three successive equal classifications. Events held for 350 ms must register. Unstable samples share one timeout.
- Connect the cathodes of TV2 and TV3 to their lines. Each GOODWORK SMF15A has a 15 V stand-off rating and 1 µA leakage at that voltage. It clamps at 24.4 V at 8.2 A on a 10/1000 µs pulse (pp1–3). DZ1–DZ8 are SMF33CA: 33 V either way, 53.3 V at 3.8 A. Each zone clamp returns through four local ground vias. The 500 V/42 Ω 8/20 µs design target gives 11.9 A prospective on either polarity. The clamp rating uses a different waveform. The installation targets are ±8 kV contact and ±15 kV air. The circuit excludes lightning. Connect dry contacts only, never a supply or a powered output. By mistake a zone survives 12 or 24 V DC and a 20 V AC transformer for as long as it takes to notice: RZi3 is rated 0.75 W and takes 0.34 W at 20 V AC, and D1i leads the current past the processor. The input then sees 3.4 V at most, and about −0.75 V at less than 1 mA in the negative half-wave. The zone reads as cut or unstable meanwhile.
