# Commissioning and verification

Use a current-limited fixture, a protected pack, an isolated supply, an electronic load and independent temperature and current measurement. Disconnect gate machinery. Use a dummy siren load for prolonged tests and warn everyone before audible tests. Record the PCB revision, serial number, image hashes, source, pack, antenna and instrument uncertainties. Stop if the pack maker's limits cannot be met.

## Before connecting detectors

1. With the board off, check polarity, fuses, earth isolation and the two end resistors at each detector. Measure each unplugged loop. A closed loop should read 2,178–2,252 Ω, an open contact 8,910–9,120 Ω, a short 0–30 Ω and a cut at least 1 MΩ.
2. Verify that the charger sees two cells and that the correct thermistor is bonded to the cells. Start on a fixture without firmware and check that nothing charges once the 3.3 V is there. Check the external input limit, 0.35 A startup setting, source qualification, watchdog, 8.30 V setting and TS protection against the [TI charger datasheet](https://www.ti.com/lit/ds/symlink/bq25798.pdf). Sweep the temperature input with a simulator: charging must stop above about 42 °C and below about 10 °C and come back about 2 °C inside. Stop the processor for a minute during charging and check that the charger ends the charge. Verify CC and precharge current independently, particularly the **200 mA maximum** during recovery. A register request cannot establish a physical maximum.
3. Test each USB offer, a 12.0 V and a 13.8 V adapter alone, both supplies together, loss of PG and a held-low bus. With both connected, check that the adapter feeds IN and that USB takes over within a second when it goes, without a restart. Feed 9 V and 15 V DC and then 9, 12, 16 and 20 V AC from an isolating transformer into J5: IN has to stay dead, U11 and TV1 have to stay below 60 °C for an hour, and the page has to name the wrong supply. Pull the pack out with the panel armed, then change between USB and the adapter, with the siren silent and with it on: nothing may restart. Pull the plug of a full pack, with the charger done: Gander has to report it within a quarter of an hour. Scope BAT and SYS meanwhile. With the adapter alone U4 has no supply: check that SDA and SCL still rest at 3.3 V. If U4 pulls them down, R82 and R83 take it off the bus. Trip the protection of a pack by discharging it, connect the supply and check that it is woken. Swap plus and minus at J5. Check droop and detach before and during siren start, also with a siren that has 1000 µF inside: U8 limits the current into it for about 50 ms and gets hot. Scope SYS, FIELD at TP6 and logic. Check for watchdog defaults and any change in charger fault flags. Record current and overshoot with simultaneous transmission. Do not infer reserve life from voltage.
4. Compare the reconstructed 3.3 V rail against a meter at two supply levels. Require ≤35 mV error. Check the normalized ADC bands in FIRMWARE.md at both ends of the cable with each resistor condition. Verify three matching reads, unstable readings for 500 ms, lid, wall sensor and both switch diagnostics. Move the box away from its magnet and note the distance at which the sensor lets go: it should be 9 to 16 mm with an N35 magnet and up to 18 mm with an N52. Cut and short the siren's wire, with the siren off and on. Check AUX under load, after warm reset and through detector warm-up. Test overload only on a protected fixture. Confirm that the switch protects itself, that the local buzzer works and that no wire fault masks a later event.
5. Measure initial pack voltage, loaded sag and remaining drop two seconds after a one-second pulse with external supplies removed. Establish acceptance limits with the pack supplier. The form accepts 50–800 mV sag and 10–300 mV remaining drop. The suggested 500 and 100 mV are trial settings. Break one test off by plugging the supply in and check that the earlier result stands. Fail one test and check that a reset does not hide it. Verify that the smallest siren you mean to support, 0.15 A, draws at least 250 mA out of the pack. Test the intended reserve duration separately with realistic temperatures, ageing, radio use and repeat alarms.

## Walk test and communications

Check PAIR on a real phone, the ten-minute USB timeout and immediate USB closure when arming. Confirm Home exclusions, exit bypass and reclosure, entry, immediate contacts, always-on contacts, wrong codes, the three bypass chirps and fault clearing on both interfaces. Check alarm delivery before the siren edge with a packet capture and scope. Hold an always-on contact open after disarming and check refusal 7. Check one 15-minute alarm and four repeat starts. Keep opening a contact through each ten-minute gap. Scope GPIO21 through all four recovery restarts and confirm the original expiry. Sweep SYS across 5.8 V and 6.1 V while monitoring both radios. With SYS below 5.8 V hold the I²C bus low and check that the siren stays off. Measure the worst guard gap during flash erase and under memory pressure.

Halt the processor through its debug port with the siren on and check that U12 ends it after 16.5 to 31 minutes, and that the next alarm sounds again.

With a dummy siren load connected, put a scope on GPIO21. Keep Wi-Fi connected, close setup and USB data, arm and trip a zone. Withhold both acknowledgements until the automatic restart at one minute. Capture GPIO21 through the restart, then allow delivery. Check that the pin stays high without a low pulse through boot, goes low at the original siren deadline and responds to the next siren test.

Repeat with Wi-Fi shutdown deliberately stuck during the automatic restart. Keep the CPU running and the watchdog enabled. Record the reset cause and elapsed time. Verify that the one-second guard watchdog ends the stall without manual intervention and that GPIO21 passes the same hold and release checks. Losing the access point alone does not demonstrate a stuck shutdown.

Enable a private broker with per-device ACLs and QoS 1. Verify all discovered entities in Home Assistant, last will, duplicate and retained commands, unavailable zones and reconnection. Remove the gateway and then the broker. Measure the radio's RX1/RX2 timing, antenna path, EIRP, conducted power, interference and rolling airtime before enabling field use. Check regional and network limits independently. Withhold both acknowledgements. Check the first radio request by five seconds and subsequent attempts about 15 seconds apart. Exhaust the repeat allowance and trip another zone. A busy radio or exhausted budget can delay an alarm.

For installer recovery with a lost code, first establish ownership and arrange alternate protection. Isolate all loads and sources, then use a protected programming supply and BOOT. Only on an unfused unit with the supplied partition map, erasing the journal at 0x314000 for 0x40000 bytes destroys settings, alarm state, proof history and radio counters. Retire the old DevEUI and keys first. Keep the identity at 0x310000 unless the setup password was lost too. In that case replace the 0x4000-byte identity area and provision a new password. Start from cold, use a new DevEUI and keys, then repeat commissioning. Never restore a previous counter snapshot.

## Wire formats

MQTT uses gander/ID/event and a sequence unique within the journal until wrap or storage loss. FPort 10 carries ten bytes. Byte 0 is 0x10 plus the reason. Reasons 1–14 are alarm, tamper, mains lost, low battery, armed, disarmed, wrong code, fault, restored, bypass, refused, cleared, alive and battery test due. Byte 1 is disarmed, exiting, away, home, entry or triggered numbered 0–5. Byte 2 is the source. On refusal it gives reason 1 already armed, 2 storage or settings, 3 pack, 4 tamper, 5 test, 6 supply or sensor, 7 open immediate or always-on contact, 8 battery temperature or its sensor, or 9 no zone to watch in this mode (for Arm home an always-on zone doesn't count). For a due battery test it gives the days left, 0 on the day. Byte 3 bits 0–2 mean mains, low battery and trouble. Bytes 4–7 hold the sequence and 8–9 the battery mV, both big-endian. Zero means no reading or, for sequence, a heartbeat.

On FPort 11 send 0x11 for Away, 0x12 for Home or 0x13 for Disarm followed by a strictly increasing four-byte big-endian counter. For Disarm append six to eight ASCII digits. Protect these commands like the web code. A network session and a fresh counter authorize arming.

## Rebuild and reproduce

Use ESP-IDF 5.5.7 with its Xtensa tools, Make, Espressif QEMU, Xtensa GDB, Python 3.11 or later, a C11 and C++20 toolchain and Node. Set JINJA_PYTHON to a Python with Jinja2 for the template checks. Run from the firmware directory after sourcing the IDF export script. Keep the work directory outside this tree. Run the jobs in sequence.

```sh
export IDF_TARGET=esp32s3 IDF_COMPONENT_MANAGER=0 CMAKE_BUILD_PARALLEL_LEVEL=2
export SOURCE_DATE_EPOCH=1700000000 PYTHONDONTWRITEBYTECODE=1
D=$(mktemp -d)
sh test/reproduce.sh "$D"
cmp "$D/first/gander.bin" release/gander-esp32s3-app.bin
cmp "$D/first/gander-esp32s3.bin" release/gander-esp32s3.bin
(cd release && shasum -a 256 -c SHA256SUMS)
JINJA_PYTHON=python3 test/run.sh --mutants
python test/installer.py
python test/release.py "$D/first"
S="$D/sim"
idf.py -G 'Unix Makefiles' -B "$S" -DSDKCONFIG="$S/sdkconfig" -DGANDER_SIM=ON \
  '-DSDKCONFIG_DEFAULTS=sdkconfig.defaults;test/sdkconfig.sim' reconfigure
cmake --build "$S" --parallel 2
python test/qemu.py "$S"
python test/qemu.py "$S" battery
```

The reproduction script sets the epoch, builds twice and compares both images. The host suite includes the RadioLib model and the 24-hour simulation. The release script checks the merged image against the build, then runs it with the matching ELF and a local debugger socket. The OpenETH image needs free loopback ports 18883 and 18884. On a busy computer set GANDER_PATIENCE=6 before running it, or its clock runs ahead of the firmware. The second run goes through every state of the battery. The image has a known code, simulated proof and a crash command. Never put it on hardware. Remove the temporary build directories afterwards.

See [build-report.txt](build-report.txt) for observations and untested items. The physical checks above remain outstanding.
