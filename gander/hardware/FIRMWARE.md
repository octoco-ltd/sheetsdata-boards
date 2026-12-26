# Gander • Rev A firmware interface

This interface defines the firmware for Revision A. The timings and retry limits are design choices. POWER defines the source budgets and ZONES defines the ADC limits. [Gander.pdf](Gander.pdf) shows the connections.

## Controller

See ESP32-S3-PICO-1-N8R8 v1.2 pp11–16 and 29. Numbers below are GPIO numbers, including alternate pad labels. Directions are relative to U1.

|GPIO|Pad|Board net|Function and initial state|
|---|---|---|---|
|0|5|BOOT_N|Hold SW1 and GPIO46 low at reset to enter the ROM downloader.|
|1,2|6,7|ADC1, ADC2|Read zones 1 and 2 on ADC1 channels 0 and 1.|
|3|8|VREF_ADC|Hold the strap high at reset. Then monitor the rail on ADC1 channel 2.|
|4–9|9–14|ADC3–ADC8|Read zones 3–8 on ADC1 channels 3–8.|
|10|15|KEY_N|Use open drain. Release the line to read SW3 and sink current to light LED3.|
|11,12,13,14|16–19|MOSI, SCK, MISO, NSS_N|Set MOSI, SCK and NSS_N as outputs. Read MISO. Drive NSS_N high to deselect U2.|
|15,16|21,22|RX_EN, LR_RST_N|Start with RX_EN low. Pull LR_RST_N low to reset U2.|
|17,18|23,24|LR_IRQ, LR_BUSY|Read DIO1 and BUSY as inputs.|
|19,20|25,26|DM, DP|Reserve both pins for USB data.|
|21|27|BELL_CMD|Start low. Drive high to enable U8.|
|38|43|AUX_CMD|Start low on cold boot. Preserve the held state on wake. Drive high to enable U9.|
|39|44|BELL_FAULT_N|Read the active-low open-drain fault signal from U8. R28 pulls it high.|
|40|45|AUX_OK|Disable the pulls. A high input indicates a powered output.|
|41,42|47,48|GATE_CMD, LIGHT_CMD|Start low. Drive high to close the normally open contacts of K1 and K2.|
|43|49|POWER_LED_N|Sink current through LED1 after ROM startup. Disable UART logging.|
|44|50|LID_N|SW2 pulls the line low when the lid closes. R43 pulls it high on tamper.|
|46|52|BEEP|Hold the strap low at reset. Then drive Q3 with PWM.|
|47,48|37,36|SDA, SCL|Use open-drain I²C. Start at 100 kHz.|

Leave 33–37 and 45 free. Enable PSRAM ECC and budget 7.5 MiB of usable memory (PICO pp9–10). Avoid pad JTAG and UART0 conflicts. For recovery, isolate the loads. Hold BOOT and momentarily bridge TP8 RUN to TP7 GND, then release BOOT. Use a non-PD USB data host for recovery. HUSB238 rev 2.6 p15 advertises no USB communication. Host data is uncertain with PD. Ensure pack power cannot leave the USB device attached to an unpowered host.

## Reset to service

1. Read reset reason and retained state. Start monotonic timers. Turn off the bell, relays, chirp and RX gate. Drive NSS high. Leave GPIO38 held if retained, otherwise low by R27. Load durable arm state, pending alarm and elapsed outage time. A reboot must never disarm, extend a siren timeout or restart a gate pulse.
2. Start I²C and the ADC scan. Poll U5, as INT_N only reaches R35. Read live status before clearing latches. Immediately set a low input ceiling and inhibit charge during qualification. Validate cell count and charger settings below. Keep Wi-Fi, TX and new loads off until the input limit is raised or a healthy pack is demonstrated.
3. Qualify the source continuously for 500 ms (POWER). Read U4 every 20 ms while USB is in use, monitor U5 power-good and DPM, and recheck before load increases. On detach, contract change or ambiguity revoke the old budget immediately, even with DC carrying IN. Polling leaves up to one interval of detection latency.
4. With sufficient budget, set GPIO38 high, then call `gpio_hold_en(GPIO_NUM_38)`. To change a held output preload the desired latch and direction, release with `gpio_hold_dis`, drive and re-hold. Check every return value. See [ESP-IDF GPIO hold](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-reference/peripherals/gpio.html#_CPPv412gpio_hold_en10gpio_num_t). Treat power loss as a cold start. Keep the scan active during reserve operation.
5. Verify AUX_OK after 250 ms, apply each detector's configured warm-up interval, and resume monitoring. Establish LoRaWAN fallback and Wi-Fi when power permits. Restore a pending local alarm without waiting for either network.

## Source and charger

Use 7-bit device addresses. Register addresses are hexadecimal. Field codes are decimal unless prefixed. Read-modify-write reserved fields, write multi-byte values high byte first and verify by readback. Reject stale samples. Never enable OTG or ship mode.

**U4 uses address 0x08.** See the [HUSB238_002DD register guide, pp3–4](https://en.hynetek.com/uploadfiles/site/219/news/eb6cc420-847e-40ec-a352-a86fbeedd331.pdf#page=3). Read the contract and check IN before raising the input limit. The data pins have no BC1.2 detection.

|Field|Meaning|
|---|---|
|01[6]|This bit indicates attachment.|
|01[5:3]|A PD response of 1 means success.|
|01[2]|This bit indicates a valid 5 V supply.|
|01[1:0]|Codes 0–3 select default current, 1.5 A, 2.4 A and 3 A respectively.|
|00[7:4]|Codes 1–4 select 5, 9, 12 and 15 V.|
|00[3:0]|Codes 0–15 select 0.5, 0.7, 1, 1.25, 1.5, 1.75, 2, 2.25, 2.5, 2.75, 3, 3.25, 3.5, 4, 4.5 and 5 A.|

|Qualified source|U5 input ceiling A|VINDPM V|
|---|---:|---:|
|Dedicated 5 V default / 01 / 10 / 11|0.35 / 1.45 / 1.85 / 1.85|4.3|
|9 V PD ≥1.5 A|1.45|7.6|
|12 or 15 V PD ≥1.5 A|1.45|10.6|
|Verified regulated DC only|1.60|10.6|

Clamp to the lower permitted draw after tolerances and controller overhead. For PD 5 V require an explicit sufficient offer, cap at 1.45 A for 1.5 A or 1.85 A for ≥2 A. For unsupported or uncertain offers stay at ≤0.35 A and report limited supply. A PC may allow less. These ceilings do not prove USB compliance. A U4 NACK alone cannot identify DC. No separate J5 sense exists. On overlap use the lower safe budget, ≤1.45 A even with a qualified high-voltage source. Never add ratings. R82 and R83 allow isolation of U4 from the bus.

**U5 uses address 0x6B.** See the BQ25798 register map in TI SLUSDV2C pp54–58. The checks follow pp60–63, 70–73, 78, 83, 85–87, 92 and 113–123.

|Register|Action|
|---|---|
|06[8:0], 14[2:1]|Set 35 × 10 mA on every boot and loss of VBUS. Keep internal IINDPM enabled. Re-enable external limit for fallback. Verify conservative readback before clearing EN_EXTILIM bit 1. Allow clipping by the hardware divider.|
|11[6], 05, 06|Clear AUTO_INDET_EN. After qualification release external limit, set VINDPM in 100 mV steps then IINDPM in 10 mA steps. Read back on every attach, change and watchdog recovery.|
|0F[5], 01[10:0], 03[8:0]|Keep EN_CHG off until charging is safe. Set 830 × 10 mV and at most 60 × 10 mA. Enable only from surplus, pause for alarm, temperature trouble, input droop or missing pack. CE is strapped low. Autonomous recovery can use 8.4 V and 1 A before firmware (POWER).|
|10[2:0], 10[3]|Select watchdog code 5 for 40 s. Pulse WD_RST every 10 s after checking the control loop. After a timeout reapply all policy, including current limits.|
|18[0], 1F[3:0]|Keep TS_IGNORE at zero. Bits 3–0 indicate cold, cool, warm and hot respectively. Stop charging on any of these flags or an invalid sensor reading.|
|1B, 1C, 20–21|Read 1B bits 7 and 6 for current and voltage limiting. Bit 3 indicates power good. Bit 0 indicates VBUS at IN. Decode 1C[7:5] as idle (0), trickle (1), precharge (2), CC (3), CV (4), top-off (6) or done (7). Record both fault bytes and latch service on serious or repeated faults.|
|2E, 14[5]|Set ADC_EN bit 7. Clear bit 6 for continuous conversion and bits 5:4 for 15-bit samples. Enable IBAT sensing during battery measurements. Allow for the extra current.|
|31,33,35,3B,3D,3F|Read IBUS and IBAT in signed mA. Negative IBAT indicates discharge in battery mode. Read VBUS, VBAT and VSYS in mV. TS uses 0.0976563% steps. Do not infer available pack capacity or supplement solely from IBAT.|

The TS fraction f gives P = 6.34f/(1−f) kΩ and Rntc = 36.5P/(36.5−P). Use the Vishay NTCLE100E3103JB0 curve on pp2 and 4. An open sensor gives about 85.2%. A short gives zero. Hardware thresholds are near 0, 8, 37 and 50 °C (BQ25798 pp13–14, 45–46 and 82). Use a conservative 10–35 °C charging window pending pack approval. A warm full pack can trip BATOVP. Log, stop charging and requalify. Keep hardware protection enabled.

## Power and fault states

- **If power is limited or uncertain**, suspend new loads. Drop relays. Suspend charging. Without proven reserve leave AUX off, limit radios, indicate trouble and keep scanning. If I²C fails, treat the last limit change as unconfirmed. Attempt recovery, block load increases and raise service.
- **During watch**, monitor the rails. Require 3V3 within 3.10–3.48 V and check SYS against the 5.8 V loaded floor (POWER). FIELD design range 11.5–12.6 V is a fixture measurement at TP6. GPIO40 only monitors the AUX divider. Inhibit new arming on failed, absent, flat or out-of-range pack, invalid zones or loss of required PIR power. Require a supervised monthly load test against commissioned pack sag and recovery limits. A voltage reading alone cannot prove pack presence. Block arming until the pack passes the test.
- **During an outage or sustained deficit**, conserve pack energy. On PG loss or persistent DPM with falling pack voltage, log and notify, drop relays and reduce TX duty. Keep the outage timer running through brief power returns. Allow pack supplement. Suppress TX at siren start. Stop the siren within 15 min in every mode. On reserve shed AUX at 15 min or below 6.6 V loaded BAT, whichever comes first. Continue contact, tamper and siren supervision. Below the validated SYS floor shed nonessential loads immediately. Restore only on a stable source and restart detector warm-up. POWER defines the 12-hour reserve budget.
- **Check the outputs** as described in TPS1H200A-Q1 pp6, 11–15, 20 and 23. With J6 off, RE91 and RE92 provide 2 kΩ at the siren. A low GPIO39 after settling flags probable cut. A short can mask a cut. With J6 on, fault low means protection trouble. Log and cycle IN low, retry about once per second only during alarm and within proven thermal limits. Never reset the alarm timer. GPIO40 low after AUX start means loss of output. Latch AUX off for service, mark affected zones unavailable. U9 diagnostics are disabled. A high input cannot confirm the remote voltage. Use three consistent 20 ms samples after settling. Keep both dry contacts off until an authenticated command with a bounded duration. Keep both contacts open after reset.

## Zone task

See ZONES for calculation and wiring. Calibrate ADC1 with ATTEN3. Wait 250 ms at startup. Every 20 ms discard first conversion after each channel change, take the median of nine, sample GPIO3 alongside and reconstruct the rail using the calibrated R3/R4 ratio (nominal 10/12.2). Require rail error ≤35 mV. Compute 3300 × calibrated channel mV / rail mV.

|Normalised mV inclusive|Meaning|Action|
|---|---|---|
|0–750|Short|Report tamper in every state.|
|950–1430|NC closed|Mark the loop ready.|
|1550–2040|Contact open|Raise an alarm when armed and available.|
|2230–2900|Cut|Report tamper in every state.|

Require three successive matches. Report resistance trouble after 500 ms of unstable readings or readings in a gap. Never restart this timer on alternating bad readings. ADC failure or saturation means trouble. Keep checking the wiring of unpowered PIRs. Suppress motion reports only during power loss and warm-up. Log lid opening even when disarmed. Report tamper locally and remotely. Raise an alarm when armed.

## Indicators, enrolment and reporting

- Drive LED1 low to light PWR. Keep it on with qualified power. Every two seconds, flash it for 100 ms once on reserve, twice on limited power or three times for a service fault. Faults take priority.
- U5 STAT drives LED2 (CHG). It lights during charge and flashes at 1 Hz on fault suspension. It goes dark on completion, disable, HiZ or battery operation (BQ25798 p48 table 7-11). Off alone cannot identify a full pack.
- Light LED3 (ARM) when armed and turn it off when disarmed. Flash at 4 Hz for an alarm or 1 Hz during enrolment. Release GPIO10 for 2 ms every 20 ms and sample SW3 at the end. Pressing it also lights the LED. Only a continuous 5 s disarmed press opens 2 min authenticated BLE setup. Require release before reuse. Never disarm by key. Drive BZ1 at 2700 Hz with 50% duty for local confirmation and trouble chirps (MLT-8530 p2). Serialize chirps and TX.
- Release U2 reset and wait for BUSY to go low. Set a timeout. Start SPI at 4 MHz. Set DIO3 to 2.2 V for the TCXO and use DIO2 for transmit switching. Assert RX_EN only during reception (E22-M v1.5 pp6, 10 and 13). Keep TX disabled unless the selected antenna path and country profile are known. Use REQUIREMENTS regional profile, Class A OTAA and a persistent frame counter. Silence Wi-Fi/BLE during receive windows.
- Maintain local alarm through link failures. Fall back to LoRaWAN immediately when offline or after 5 s without an application acknowledgement. Two missed 30 s backend probes mean degraded WAN. Deduplicate durable events by device and sequence. Queue offline and back off within airtime limits. Keep UTC sync age, mark uncertain after total power loss. Use individual keys, signed updates and rollback. See REQUIREMENTS for radio, security and reserve acceptance.
