# Gander · indoor alarm controller

The controller raises alarms locally even if both networks fail. It is for indoor low-voltage use. It has no alarm certification. It excludes fire and life safety, mains switching and sirens with their own batteries.

## Electrical limits

|Interface|Design requirement|
|---|---|
|J1–J4|Eight dry normally closed loops use individual returns and two remote resistors each. The cable run is at most 50 m each way.|
|J5|An isolated, regulated source supplies 12.0–13.8 V DC at the terminals and can deliver at least 2 A. The input takes at most 2 A. It stays shut for alternating current up to 20 V, for a reversed supply and outside 10–17 V.|
|J10|USB-C requests 15 V at 1.5 A. A dedicated 5 V, 0.5 A supply permits limited operation. The sources share a negative. The board takes one at a time.|
|J6 and J7|A 12 V electronic siren draws up to 1 A. The detectors share 300 mA. Each output has independent current limiting.|
|J8 and J9|Each isolated normally open contact switches a resistive load up to 0.4 A at 12 V DC, behind a fuse that resets itself.|
|J13 and J14|Use a finished, protected 2S1P 18650 pack with two leads, 7.2–7.4 V nominal, at least 3 Ah and 4 A continuous. It must accept the charge profile in POWER. A separate 10 kΩ bead senses cell temperature.|

The reserve target starts with a service-full pack at 10–35 °C. It includes 15 minutes of siren and detector power within 12 hours of supervision. The enclosure design ambient is 40 °C. Charge only from surplus power. Report deficits locally and remotely. Inhibit new arming if the pack is missing, too hot, too cold, flat or failed its last load check. Remind of the monthly check and show trouble when it is late.

## Operation

Detect closed, alarm, short and cut states held for 350 ms. Log line and lid tamper even while disarmed. Supervise the idle siren for a cut and a short, and the sounding one for its voltage. Report a box taken off the wall as tamper. The lights distinguish power, charge and armed state. The buzzer announces local events. A five-second press on PAIR while disarmed opens authenticated setup. The first setup stays open until settings are saved, later ones for ten minutes. FIRMWARE describes the setup over Wi-Fi. The button cannot disarm the panel. BOOT is inside the lid.

Keep the arm state, event sequence, zone map, pending alarms and network counters in durable storage. Preserve the outage timer through intermittent power. Drop both relays on a sustained deficit. Stop the siren within 15 minutes, and within 31 if the processor hangs. On reserve, shed the detectors then or at 6.6 V loaded battery voltage, whichever comes first. Continue contact supervision and mark affected detectors unavailable until powered and warmed up. Allow arming without them.

## Communications

Wi-Fi carries normal traffic. Two missed 30-second backend probes indicate a degraded link. Send urgent events over a ready Class A OTAA session immediately when offline or after five seconds without application acknowledgement. Deduplicate events by device and sequence. Queue them locally through outages. The gateway needs independent power and backhaul.

Use individual keys. Signed updates, rollback and UTC time are goals for a later firmware: version 1.2 has none of them. Keep elapsed time through sleep using the [ESP-IDF RTC timer](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/system/system_time.html). Once there is UTC time, record its age and flag uncertain timestamps after total power loss.

## Radio envelope

The channel plan follows [LoRa Alliance RP002-1.0.5](https://resources.lora-alliance.org/home/rp002-1-0-5-lorawan-regional-parameters) [p25](https://read.uberflip.com/i/1540208-rp002-1-0-5-lorawan-regional-parameters/24) and [p38](https://read.uberflip.com/i/1540208-rp002-1-0-5-lorawan-regional-parameters/37). EU868 uplinks use 868.1, 868.3 and 868.5 MHz with 125 kHz bandwidth at DR0–5. RX2 defaults to 869.525 MHz DR0. Gander leaves channels that a server adds unused.

- [EU 2025/105 Annex p15 row 48](https://eur-lex.europa.eu/eli/dec_impl/2025/105/oj/eng/pdf#page=15) allows 25 mW ERP for non-specific SRDs on 868.0–868.6 MHz with a ≤1% duty option. [ICASA Gazette 48643 Annex B PDF p11](https://www.icasa.org.za/uploads/files/Notice-to-amend-Annexure-B-of-the-Radio-Frequency-Spectrum.pdf#page=11) lists this band at 25 mW ERP, SANS 300 220. Use this shared non-specific allocation. The adjacent alarm allocation is separate. Adopt ≤36 seconds per rolling hour across this sub-band including joins and retries. Stricter network limits prevail. Start at +10 dBm conducted. Measured ERP including antenna gain and production error must stay below 13.98 dBm. Set the Wi-Fi and BLE country profile for the installation. [ICASA equipment approval](https://www.icasa.org.za/pages/type-approval) is a separate gate.

The design uses EU868 only. Local spectrum and equipment approvals still apply.

## Construction and sourcing

The controller fits a 120 × 68 mm, four-layer board with components on top. Spring plugs, the USB opening and the enclosure features follow CASE-INTERFACE. Include the mating plugs, crimps, bead and remote resistors in the installation kit.
