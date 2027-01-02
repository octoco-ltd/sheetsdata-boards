# Gander • Rev B firmware interface

This interface describes Gander 1.2 on Revision B. The same file runs on Revision A: if U13 never answered, the board is a Revision A. Electrical limits are requirements for commissioning. The timings and retry limits are design choices. POWER defines the source budgets and ZONES defines the ADC limits. [Gander.pdf](Gander.pdf) has every connection.

## Controller

ESP32-S3-PICO-1-N8R8 v1.2 pp11–16,29. Numbers below are GPIO numbers, including alternate pad labels. Directions are relative to U1.

|GPIO|Pad|Board net|Function and initial state|
|---|---|---|---|
|0|5|BOOT_N|SW1 low during reset enters ROM downloader with 46 low|
|1,2|6,7|ADC1, ADC2|Zones 1,2 on ADC1 channels 0,1|
|3|8|VREF_ADC|High strap, then ADC1 channel 2 rail monitor|
|4–9|9–14|ADC3–ADC8|Zones 3–8 on ADC1 channels 3–8|
|10|15|KEY_N|Open drain, release to read SW3, sink for LED3|
|11,12,13,14|16–19|MOSI, SCK, MISO, NSS_N|SPI out, out, in, out. Deselect high|
|15,16|21,22|RX_EN, LR_RST_N|RX gate low, module reset active low|
|17,18|23,24|LR_IRQ, LR_BUSY|DIO1 and BUSY inputs|
|19,20|25,26|DM, DP|Native USB data, reserve both|
|21|27|BELL_CMD|High enables U8. Start low unless held through a recovery restart|
|38|43|AUX_CMD|High enables U9, cold low, respect retained hold|
|39|44|BELL_FAULT_N|U8 open-drain fault low, R28 pull-up|
|40|45|AUX_OK|Digital input, no pulls, high for healthy powered output|
|41,42|47,48|GATE_CMD, LIGHT_CMD|High closes K1/K2 NO contacts, start low|
|43|49|POWER_LED_N|Sink LED1 after ROM, no UART logs|
|44|50|LID_N|LOW when lid depresses SW2, high = tamper, R43 pull-up|
|46|52|BEEP|Low strap, then drive Q3 PWM|
|47,48|37,36|SDA, SCL|Open-drain I²C, start at 100 kHz|

Leave 33–37 and 45 free. Enable PSRAM ECC, budget 7.5 MiB usable (PICO pp9–10). Avoid pad JTAG and UART0 conflicts. For recovery, isolate the loads. Hold BOOT and momentarily bridge TP8 RUN to TP7 GND, then release BOOT. Use a non-PD USB data host for recovery. HUSB238 rev 2.6 p15 advertises no USB communication. Host data is uncertain with PD. Ensure pack power cannot leave the USB device attached to an unpowered host.

## Reset to service

1. Read reset reason and retained state. Start monotonic timers. Force relays, chirp and RX gate off and NSS high. On cold start force the bell low. On warm restart preload its requested level before releasing GPIO21 hold. Leave GPIO38 held if retained, otherwise low by R27. Restore the flash journal and check the RTC mirror. Expire an interrupted exit or entry immediately. On a warm reset advance logical time by the RTC delta. Use the CRC-checked RTC mirror when at least as recent as flash. On clock loss charge one outstanding minute against an active deadline. Allow up to 15 minutes for the first alarm. Ten minutes after the end of a siren window, a new edge can start another five minutes. Openings during that gap do not extend it. Allow four more starts in a rolling day. A held contact does not keep restarting the siren. A disarm clears the current window. Complete power loss destroys elapsed-time evidence, so off time cannot count towards the daily reset. Never restart a gate pulse.
2. Start I²C and the ADC scan. Poll U5, as INT_N only reaches R35. Read live status before clearing latches. Immediately set a low input ceiling and inhibit charge during qualification. Validate cell count and charger settings below. Keep charging and comfort loads off during qualification. Alarm delivery has priority over normal load budgeting. A fresh positive SYS measurement below 5.8 V inhibits the siren. Keep the inhibit in the journal and release it only on a valid reading of 6.1 V or more. Losing the measurement keeps it. Keep radio permission through the dip.
3. Qualify the source continuously for 500 ms (POWER). Read U4 every 20 ms while USB is in use, monitor U5 power-good and DPM, and recheck before load increases. On detach, contract change or ambiguity revoke the old budget immediately, even with DC carrying IN. Polling leaves up to one interval of detection latency.
4. With sufficient budget, set GPIO38 high, then call `gpio_hold_en(GPIO_NUM_38)`. To change a held output preload the desired latch and direction, release with `gpio_hold_dis`, drive and re-hold. Check every return value. See [ESP-IDF GPIO hold](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-reference/peripherals/gpio.html#_CPPv412gpio_hold_en10gpio_num_t). Treat power loss as a cold start. Keep the scan active during reserve operation.
5. Verify AUX_OK after 250 ms, apply each detector's configured warm-up interval, and resume monitoring. Start Wi-Fi and any configured LoRaWAN fallback independently of the SYS inhibit. Restore a pending local alarm without waiting for either network.

## Source and charger

7-bit addresses. Register addresses are hexadecimal, field codes decimal unless prefixed. Read-modify-write reserved fields, write multi-byte values high byte first and verify by readback. Reject stale samples. Never enable OTG or ship mode.

**U4 HUSB238_002DD 0x08.** [Register information pp3–4](https://en.hynetek.com/uploadfiles/site/219/news/eb6cc420-847e-40ec-a352-a86fbeedd331.pdf#page=3). 01[6] attach, [5:3] PD response (1 success), [2] 5 V valid, [1:0] default, 1.5, 2.4, 3 A. 00[7:4] explicit voltage codes 1–4 = 5,9,12,15 V. 00[3:0] current codes 0–15 = 0.5,0.7,1,1.25,1.5,1.75,2,2.25,2.5,2.75,3,3.25,3.5,4,4.5,5 A. Use actual contract and observed IN together. No BC1.2 detection on the data pins.

|Qualified source|U5 input ceiling A|VINDPM V|
|---|---:|---:|
|Dedicated 5 V default / 01 / 10 / 11|0.35 / 1.45 / 1.85 / 1.85|4.3|
|9 V PD ≥1.5 A|1.45|7.6|
|12 or 15 V PD ≥1.5 A|1.45|10.6|
|12 V adapter chosen, IN 10.2–14.6 V|1.60|10.6|

Clamp to the lower permitted draw after tolerances and controller overhead. For PD 5 V require an explicit sufficient offer, cap at 1.45 A for 1.5 A or 1.85 A for ≥2 A. For unsupported or uncertain offers stay at ≤0.35 A and report limited supply. A PC may allow less. These ceilings do not prove USB compliance. On Revision B U13 measures both sources and the firmware picks one (below). Revision A cannot tell which source feeds IN: there the installer says in setup whether an adapter is wired to J5, and with both present the lower safe budget counts. A 15 V contract is accepted from 13.4 V at IN and held down to 12.6 V, because a long cable can lose another 0.8 V between 0.35 and 1.45 A. R82 and R83 allow isolation of U4 from the bus.

**U5 BQ25798 0x6B**, [TI SLUSDV2C](https://www.ti.com/lit/ds/symlink/bq25798.pdf) pp54–58. Register sequence and checks follow pp60–63,70–73,78,83,85–87,92,113–123.

|Register|Action|
|---|---|
|0A[7:6], 0F[0], 12[6]|Read CELL and require 1 for 2S (p69). Keep EN_BACKUP and EN_OTG clear (pp71,75).|
|06[8:0], 14[2:1]|Set 35 × 10 mA on every boot and loss of VBUS. Keep internal IINDPM enabled. Re-enable external limit for fallback. Verify conservative readback before clearing EN_EXTILIM bit 1. Allow clipping by the hardware divider.|
|11[6], 05, 06|Clear AUTO_INDET_EN. Set VINDPM in 100 mV steps while limited. After qualification release the external limit and set IINDPM in 10 mA steps. Verify writes and reapply at power-good edges, contract changes and watchdog recovery.|
|0F[5], 01[10:0], 03[8:0]|EN_CHG off until safe. Set 830 × 10 mV and at most 60 × 10 mA. REG08[5:0] = 3 sets 120 mA precharge. Set REG03 to 12 in recovery. Enable only from surplus, pause while the siren sounds, for temperature trouble, input droop or missing pack. CE is high until U13 pulls it low, so the charger waits for the firmware once the 3.3 V is there. 0E[2:1] = 3 gives a slow charge 24 hours instead of 12 (p69). 0F[6] drains BAT with 30 mA (p70). On Revision A CE is strapped low and the charger starts at 8.4 V and 1 A on its own.|
|09[5], 17|Set STOP_WD_CHG in REG09 so that an expired watchdog ends the charge (pp65, table 7-20). Set REG17 to 0xD2: 100 mV less in the warm band, 40 % of the current in the warm band and 20 % in the cool band. Read both back at start and every ten seconds. If either differs, stop charging and report service, with the alarm unaffected.|
|10[5:4], 10[2:0], 10[3]|Explicitly set VAC_OVP to 00 (26 V nominal per p9). Watchdog code 5 = 40 s. Pulse WD_RST every 10 s after checking the control loop. After a timeout reapply all policy, including current limits.|
|18[0], 1F[3:0]|TS_IGNORE always 0. Cold, cool, warm, hot respectively from bit 3 down. Stop on cold, hot or an invalid sensor. The warm and cool bands may charge, at the charger's own lower current.|
|1B, 1C, 1D, 20–21, 26–27|1B bits 7/6 current/voltage limiting, 3 PG, 0 VBUS present at IN. 1C[7:5] codes 0 idle, 1 trickle, 2 precharge, 3 CC, 4 CV, 6 top-off, 7 done. 1B[5] signals watchdog expiry. 1D[2] reports thermal regulation. 1D[0] only checks the undervoltage threshold. Read live faults before read-to-clear flags. Discard the first pair of latched flags only. Record live faults immediately. Bit 2 is CONV_OCP, a cycle-by-cycle event (pp93,103). Count three rising fault episodes before escalating an isolated converter indication. Other bits signal service immediately.|
|2E–30, 14[5]|Set 2E[7:6] to 11 for a single scan and [5:4] to 00 for 15 bits. Read after ADC_EN clears and restart. Reject scans older than 450 ms. Continuous mode has no completion indication (p47). Clear 2F[7:2] to enable all six required channels, set 2F[1] and 30[7:4] to skip the others (pp114–115). Enable IBAT sensing on battery when measuring, budget the extra current.|
|31,33,35,3B,3D,3F|IBUS, IBAT signed mA (negative IBAT discharge in battery mode), VBUS, VBAT, VSYS in mV, TS in 0.0976563% steps. Do not infer available pack capacity or supplement solely from IBAT.|

**U13 TLA2528 0x10**, [TI SBAS961](https://www.ti.com/lit/ds/symlink/tla2528.pdf) pp18–28. Write a register with opcode 08, read with 10. A conversion gives four bytes: throw the first sample away, it may belong to the channel before.

|Pin|Net|Use|
|---|---|---|
|AIN0|VDC_S|12 V terminals behind F1, divided by 11|
|AIN1|VUSB_S|USB socket behind F2, divided by 11|
|AIN7|BELL_S|Siren terminal, divided by 11|
|GPIO2|DC_OFF|High switches U11 off|
|GPIO3|USB_OFF|High switches U10 off|
|GPIO4|CE_N|Low lets U5 charge|
|GPIO5|WALL_N|High when the magnet in the wall is away. Believe it after 0.3 s: U15 looks only 13 to 37 times a second|
|GPIO6|TMR_OFF|High when U12 has ended the siren|

Order at the start: GPO_VALUE (0B) = 10, GPO_DRIVE_CFG (09) = 0C, GPIO_CFG (07) = 1C, PIN_CFG (05) = 7C, then read 05 back. Nothing switches by accident on the way, because the value is set before the pin becomes an output. U13 loses its settings only with the 3.3 V. Check 05 in every round.

Choosing a source, every 20 ms. Take three readings of the terminals about 2 and 3 ms apart. They have to agree within 0.6 V, which the two half-waves of a mains frequency never do.

- **Adapter**: 11.0–14.3 V for 500 ms, held down to 10.2 and up to 14.6 V. A dip counts after three rounds. After 100 ms with both on, USB goes off.
- **Weak adapter**: lost three times without ten good minutes between. It is reported, and USB carries the board for an hour if it is there. Five seconds unplugged start afresh.
- **USB**: 4.0 V or more at the socket and no good adapter. Then the adapter's switch is off.
- **Neither**: both switches stay on, at the lowest budget. Never switch both off.
- **No pack** (below 6.6 V): USB stays on beside the adapter, at 1.45 A, and a change between good budgets never passes through 350 mA. Nothing else could bridge a gap.
- **Wrong supply**: ten odd readings (a spread above 2 V or a peak above 15.5 V) switch U11 off until the terminals were quiet for a minute. A steady 3–11 V or 14.3–15.5 V is only reported, after ten seconds.
- **Nothing behind U11**: the terminals are good, USB is off and IN is dead for 1.5 s. USB comes back, and stays until the adapter is unplugged.

If U13 falls silent its switches stay as they were. The charger stops, the budget follows the rules for Revision A, trouble lasts as long as the silence, and the lid switch still guards. Look for it again every ten seconds. A board whose U13 never answered counts as Revision A. The pages show the revision, and a charger that does not start within a minute is trouble, so a dead U13 shows either way.

TS fraction f gives P = 6.34f/(1−f) kΩ and Rntc = 36.5P/(36.5−P). Use Vishay NTCLE100E3103JB0 pp2,4 curve. Open ≈85.2%, short ≈0. BQ25798 pp13–14,45–46,82 thresholds about 0/8/37/50 °C. Codes are 1024 × f. The firmware charges between codes 415 and 685, about 42 to 10 °C, and resumes between 433 and 672, about 40 to 12 °C. With the tolerances of the bead (5 %), its B value and the resistors, charging stops between 39.8 and 44.5 °C and starts between 7.7 and 12.5 °C. Codes up to 355 mean too hot (49 °C, back at 47 °C) and codes from 750 mean too cold (0 °C, back at 2 °C). Codes up to 90 or from 840 mean a missing or shorted bead. These three states raise trouble and refuse new arming with reason 8. Temperature and charger faults gate charging independently of the pack voltage test. Require live measurements, a silent siren, a qualified input and no DPM for charging. With 15 W or more the tested pack gets its full current. From 8 W, which is 9 V at 1.45 A or 5 V at 1.85 A, every pack charges at 120 mA. Below that it doesn't charge, and the page says so. A pack is untested, passed or failed. An untested pack charges at 120 mA from 5.8 V until it is full. A failed one charges at 120 mA below 7.8 V, so that a second test means something. A passed one takes up to 600 mA from 7.0 V and 120 mA below that. Low battery enters below 7.0 V and clears at 7.15 V. Keep hardware protection enabled. Verify current limits on a fixture, including autonomous startup.

## Power and fault states

- **Limited or uncertain**. Drop the relays and inhibit charge. On bus failure retry independently of the guard. Mark the reading invalid and clear bus trouble after three seconds of valid samples. Preserve detector power while armed unless the reserve policy or output supervision requires shedding it. The charger may retain its old setting until watchdog recovery.
- **Is there a pack?** The charger doesn't say. With charging on and no pack it holds BAT up itself, and with charging off BAT falls to about 2.5 V (p33). So when charging is on and less than 50 mA has flowed for a minute, stop the charge and drain BAT with 30 mA until a reading that is at least 0.7 s younger. A pack doesn't notice, and two capacitors are empty at once. A pack that shows 8.15 V or more then is full: leave charging off until it is down at 8.1 V. Ask again every 15 minutes. Overvoltage at BAT or SYS asks at once: a pack was pulled, or its protection has stopped the charge because one cell is full. In the second case leave it alone for 15 minutes. That overvoltage never counts against the supply.
- **Waking a pack**. BAT below 5.8 V for 30 s with a good supply: charge at 120 mA for five seconds. A pack whose protection has tripped takes the current, and then the charge goes on. Without a pack no more than 30 mA flow, which is what the charger drains itself. Then empty the line and try again after 15 minutes. After an hour without reaching 5.8 V wait for a day. Until the answer is there, the last voltage counts.
- **Pack test**. It starts from 7.6 V: below that a good pack can dip under 7.0 V, which counts as failed. The siren has to draw at least 250 mA out of the pack, which a siren of 0.15 A does. With less the earlier result stands, and the page asks for another siren. The result is written to the journal as failed when the test starts and becomes passed only at its end, so that a crash with a bad pack leaves a failed test. A test broken off by the supply or by leaving setup restores the earlier result. A passed test is due again after 30 days. Seven days before and on the day a reminder goes out as an event of its own (reason 14). A late test is trouble but does not prevent arming. Complete loss of power, a pack below 6.0 V or an unplugged pack makes the pack untested.
- **New arming**. At least one zone has to be watched in the mode asked for, or it is refused with reason 9. For Arm home an always-on zone does not count, because it is watched anyway. Require a passed pack test, acceptable voltage, 3.10–3.48 V logic, stable valid configured loops, required detector power, no active tamper, no test and no active supply fault. A pack that is too hot, too cold or without a sensor refuses arming. A historical warning or saturated event queue cannot lock out arming. Refuse a held-open always-on contact in either mode with reason 7. A new always-on opening still triggers when disarmed. Motion, delayed contacts and Home exclusions may be open. Motion zones whose power was shed on reserve do not block arming: they are bypassed and reported like an open zone. At exit expiry report each still-open protected loop as bypassed and give three chirps. Re-enable it on closure. A short, cut or persistent invalid resistance overrides bypass. Report refused requests with a reason.
- **No pack and a supply below 15 W**. An alarm after a start sends its message first and then sounds the siren, after 30 seconds at the latest, because the siren may pull the board down.
- **Outage**. In an alarm the pack may help the supply out. That is no outage. Save the logical start time of the outage in the journal. Preserve it through short recoveries and warm restarts. Shed AUX 895 s from that start or below 6.6 V loaded BAT on reserve. The timer runs on when the readings stop. On cold start or if the RTC moved backwards, treat a recorded outage as of unknown age and shed AUX immediately on reserve. Restore after five seconds of stable power and reapply detector warm-up. Keep supervising contact and tamper circuits. TX may coincide with siren startup. This and the repeat periods change the assumptions of POWER.md. Revalidate transient current and reserve life on hardware.
- **Outputs**. With the siren off, two 1 kΩ resistors at its far end hold the line near 2 V. Above 6 V the line is cut, below 0.4 V it is shorted. With the siren on, less than 8 V is a fault. A reported line has to come back to between 0.5 and 5.5 V. Judge the line 250 ms after the siren goes on and 3 s after it goes off, because a siren's own capacitor discharges slowly. Require three matching samples. A low GPIO39 can mean open load, overload or thermal shutdown (TPS1H200A-Q1 p14). Report it and retain the alarm command, leaving hardware protection in control. Do not cycle the command to defeat latch-off. GPIO40 low after AUX settling raises tamper and turns AUX off for 30 s before retry. A high does not prove remote voltage. Lid and wall, AUX and siren use trigger numbers 9, 10 and 11. The wall sensor counts from the first time it saw its magnet, and the page says whether it did. Only CLEAR with the code, while disarmed and off the wall, makes it wait for the magnet again. Faults that clear by themselves leave it alone. Clear stored warnings with an authenticated CLEAR or after ten healthy minutes. Active conditions remain visible. Gate pulses last 100–5,000 ms and light operation lasts at most one hour.

## Setup

Nothing that is stored may keep the setup network from starting. A country that the Wi-Fi driver doesn't know gets the driver's world setting. A zone that is set to Unused gives up its old fault.

## Zone task

See ZONES for calculation and wiring. ADC1 ATTEN3, calibrated. Wait 250 ms at startup. Every 20 ms discard first conversion after each channel change, take the median of nine, sample GPIO3 alongside and reconstruct the rail using the calibrated R3/R4 ratio (nominal 10/12.2). Require rail error ≤35 mV. Compute 3300 × calibrated channel mV / rail mV.

|Normalised mV inclusive|Meaning|Action|
|---|---|---|
|0–750|Short|Tamper always|
|950–1430|NC closed|Ready|
|1550–2040|Contact open|Alarm when armed and available|
|2230–2900|Cut|Tamper always|

Require three successive matches. At most 500 ms in gaps or unstable before resistance trouble. Never restart this timer on alternating bad readings. ADC failure or saturation is an invalid sample and also needs three matches. Continue electrical supervision of shed PIRs, suppress motion only during power loss and warm-up. Log lid opening even when disarmed. Report tamper locally and remotely, alarm when armed.

## Indicators, enrolment and reporting

- PWR LED1 low on. Steady qualified, one 100 ms pulse each 2 s on reserve, two on limited supply, three on service fault. Fault has priority.
- CHG LED2 driven by U5 STAT. BQ25798 p48 table 7-11, on during charge, 1 Hz flash on fault suspension, off when complete, disabled, HiZ or battery only. Off alone cannot identify a full pack.
- ARM LED3 steady armed, dark disarmed, 4 Hz alarm, a second on and a second off in setup. Release GPIO10 for 2 ms every 20 ms and sample SW3 at the end. Pressing it also lights the LED. Only a continuous 5 s disarmed press opens WPA2 setup on the unit access point. The first setup stays open until settings are saved, later ones for ten minutes. Require release before reuse. Never disarm by key. BZ1 MLT-8530 p2, 2700 Hz 50% PWM for local confirmation and trouble chirps. Alarm delivery takes priority and may overlap the buzzer. PAIR requires release before it opens setup again. AP+STA preserves the station link. USB Serial/JTAG pads and clock stay off except for ten minutes after enabling them in disarmed setup. Arming revokes access.
- U2 E22-M v1.5 pp6,10,13. Release reset, wait BUSY low with timeout, SPI 4 MHz initial. Configure DIO3 TCXO 2.2 V and DIO2 TX switch. RX_EN only for receive. Keep TX disabled unless the selected antenna path and country profile are known. Use REQUIREMENTS regional profile, Class A OTAA and a persistent frame counter. Leave Wi-Fi up. Use Class A receive windows after uplinks only. While the broker is away send a check-in every 120 s as long as the siren sounds and every 30 minutes otherwise, so that commands can arrive. Start with SF9 and increase through SF12 after missed replies. Join for fallback traffic or a daily check-in. Ordinary retries back off to one day. Alarm and tamper bypass ordinary delays. Join immediately on fallback demand and retry missed joins or uplinks at 15-second intervals per source within the airtime budget. Send data after a successful join. Keep separate persistent nonce and session records per DevEUI. Reserve frame counters ahead of transmission.
- **Airtime**. Limit airtime to 33 seconds in thirteen five-minute buckets including the current one. Reserve the last six seconds for a source without a transmission in the last hour. Try an unreported source ahead of repeats. Charge estimated time on air plus a 10 ms margin before launch. CRC-checked RTC records track session, next frame counter, remaining credit and airtime through warm restarts. After RTC loss skip to the flash counter reservation and charge any outstanding flash-outage credit, at most two seconds per new reservation. A reset in flight must assume a staged frame may have gone out.
- **Events**. The guard exposes a RAM event before scheduling the siren edge 100 ms later. The flash writer works independently and retries the latest snapshot. Of 64 pending entries, 12 are for alarms, 12 for tamper and 40 for other messages. Protect the first unconfirmed alarm until receipt. Replace other repeats of the same reason and source at the tail with a new sequence. Evict only within a full group and skip the protected entry. Serve newest alarms first, with the first alarm ahead of its own repeats, then tamper and ordinary traffic. Limit each source to one alarm and one tamper message per ten seconds. Defer a new alarm within that interval until eligible. Keep the live queue and RTC mirror current. Write the first incident, mode changes and siren deadlines promptly. Batch contact activity and receipts over 30 seconds. Complete power loss may replay an acknowledged event or lose a buffered repeat. Keep 16 recent records separately. MQTT QoS 1 PUBACK or a confirmed uplink ACK clears the matching sequence. Neither proves receipt by a person.
- **Recovery**. Fall back on disconnect, publication failure or five seconds without acknowledgement. The guard independently requests radio after five seconds with a pending alarm or tamper. Changing the head cannot reset that timer. With neither route confirmed, request a warm restart at 60 seconds and after further gaps of 5, 15 and 60 minutes. Never perform a recovery restart without settings. Defer a due restart while setup or USB data is active or an exit or entry delay is running. Restart as soon as those conditions clear if the emergency is still unconfirmed. Count the next gap from the actual restart request. Hold GPIO21 when sounding and retain the original deadline and retry count. Stop recovery when no emergency remains. Reset the four-restart allowance only once no emergency is pending, alarm mode has ended and tamper is clear. Verify GPIO continuity and the RTC delta on hardware. See BENCH.md for wire formats.
- **Control**. Public GET /state returns only the panel mode. The control page sends DETAILS plus the code for a private snapshot. The setup AP uses its unit password. Codes have six to eight digits. Use separate 2–32 second exponential delays for each IPv4 peer, each MQTT command topic and radio. Keep 16 recent successful addresses for 30 days in RTC, separate from 16 guest slots. After eight guest failures require at least four seconds for a failed check and 60 seconds of shared cooldown. Refused retries cannot extend it. Ten minutes of inactivity resets the burst allowance. MQTT supplies no publisher IP. Restrict publication to gander/ID/ha to Home Assistant by broker ACL. Other controllers use gander/ID/set. FPort 11 requires a fresh application counter, and Disarm also needs the code. Home Assistant uses binary sensors for used loops, tamper, siren, mains, low battery, trouble and relays. Voltage remains a measurement. The password text field retains a state topic rendering an empty string, with no minimum or pattern. Validate the digits on the panel.
- U12 ends the siren after 16.5 to 31 minutes if the processor cannot. It starts again from zero when BELL_CMD goes low, also in a restart, so the journal's deadline remains the real limit. The board has no current monitor at the remote loads and no clock across complete loss of power. Signed updates, UTC and external application probes are outside 1.2.
