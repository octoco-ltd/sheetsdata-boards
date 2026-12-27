# Gander 1.0 for Rev A

Gander watches eight normally closed circuits, the lid and both field outputs. It sounds a local alarm and tries MQTT or optional LoRaWAN. It works without Home Assistant.

**Nobody has powered a Rev A board yet. Keep another alarm in service.** Use Gander indoors with low-voltage equipment. It has no alarm certification. Keep it away from fire and life-safety duties, mains switching and self-powered sirens.

## Load the firmware

Use an ESP32-S3-PICO-1 with 8 MiB flash and ESP-IDF 5.5.7. Verify both files.

```sh
(cd release && shasum -a 256 -c SHA256SUMS)
```

Stop on any mismatch. Disconnect field loads. Use a non-PD USB host and a suitable supply. Hold BOOT, briefly bridge TP8 RUN to TP7 GND, remove the bridge and release BOOT. Replace PORT with the serial device name.

On a new board, run both commands. Keep the 16-character setup password printed by the first. It writes only a blank identity area.

```sh
python provision.py PORT
python -m esptool --chip esp32s3 --port PORT write_flash 0 release/gander-esp32s3.bin
```

To update a disarmed panel with this partition layout, flash only the application.

```sh
python -m esptool --chip esp32s3 --port PORT write_flash 0x10000 release/gander-esp32s3-app.bin
```

Reset with BOOT released. Disconnect the cable before switching off the host. Never load a test build or restore an old journal onto a working panel.

## Wire the board with power off

Wire zones 1–8 in order across J1–J4, two per connector. Give each loop its own return. At the detector put 2.20 kΩ in series and 6.80 kΩ across the normally closed contact. Use 1% resistors and up to 50 m each way with at most 30 Ω total wire and contact resistance. A short or cut indicates tamper. A bridge across the contact can look closed.

* J6 drives a 12 V electronic siren up to 1 A. Fit two 1 kΩ resistors in series across it at the siren. A short can hide a cut.
* J7 supplies detectors through separate pairs, up to 300 mA total. J8 pulses the gate and J9 switches a light for up to an hour. These normally open dry contacts take resistive loads up to 0.5 A at 12 V DC.
* Use an isolated, regulated 12.0–13.8 V adapter rated for at least 2.5 A on J5 or a dedicated USB-C source offering 15 V at 1.5 A on J10.
* Connect a finished, independently protected 2S pack rated for at least 3 Ah and 4 A continuous to J13. Check polarity with a meter. Fix the insulated 10 kΩ NTCLE100E3103JB0 bead to the cells and connect it to J14. **The charger can start before firmware runs.** The pack must accept 8.40 V nominal, up to 8.455 V with tolerance, and 1 A. Read the board power notes and [bench checks](BENCH.md) first.

## Set up and check the pack

1. While disarmed, release PAIR and hold it for five seconds. Join **Gander-xxxx** with the setup password and open [192.168.4.1](http://192.168.4.1/). Setup lasts two minutes. Allow ten minutes between openings. Arming closes setup.
2. Enter your 2.4 GHz WPA2 network, MQTT host and port, country and a six to eight digit panel code. Choose eight unpredictable digits. The optional MQTT login lets Gander use its own broker account. Without a broker, enter the address of your router. Saving replaces all settings and restarts Gander. Choose DC only if USB power is permanently isolated.
3. For a first test on a charged pack, try **500 mV** maximum sag and **100 mV** maximum remaining drop. This allows a brief dip but requires most of it to recover. Verify both limits with your pack supplier before relying on them. Name and select each loop type. Tick Home for night protection. Set entry, exit and detector warm-up times. Always-on contacts ignore Home and entry delay. Unused zones get no supervision.
4. With the settings saved, warn everyone and protect hearing. On a charged pack alone, reopen setup and choose **Check pack with siren**. It sounds for one second. Gander needs at least 500 mA discharge and checks recovery two seconds later. Confirm the page says **Pack checked** and reconnect external power. Repeat after complete power loss and at least every 30 days. Test reserve life separately.

## Arm and disarm

Open the numeric IPv4 address from your router’s DHCP list. The public page shows panel state. Each action needs the code. **Show details** lists zones, battery, faults and recent events. Check that each command took effect.

**Arm away** covers all used zones. **Arm home** includes the zones you ticked and always-on contacts. Close immediate and always-on contacts first. You can pass motion detectors and use the entry door during exit. Three chirps mean an open zone is bypassed until it closes. For a long refusal chirp, see **Show details**.

**Disarm** cancels the delays or silences the siren. An immediate contact during entry triggers at once. The lid, damaged loops, failed detector supply and siren wire raise tamper while armed. An always-on contact can trigger even while disarmed. If a reset interrupts exit, Gander arms immediately. If it interrupts entry, the alarm sounds.

The first siren period lasts up to 15 minutes. Ten minutes after it ends, a new opening can sound it for five minutes. Gander allows four repeats in a rolling day and one alarm event per zone every ten seconds. Below 5.8 V on SYS the siren stops until SYS reaches 6.1 V or the reading is lost. The radio stays on.

## Lights and sounds

| Indicator | What it means |
|---|---|
| PWR | Steady means qualified power. One, two or three flashes every two seconds mean reserve, limited supply or trouble respectively. |
| CHG | Steady means charging. Flashing indicates suspension on a fault. Darkness alone does not establish a full pack. |
| ARM | It is dark when disarmed and steady during arming and watch. It flashes once a second in setup and four times a second in alarm. PAIR also lights it. |
| Buzzer | A short chirp confirms a change. One or two chirps a second mark exit or entry. A chirp every ten seconds means trouble or tamper. A longer tone every two seconds signals an active alarm. |

## Home Assistant

Give the router, access point and broker backup power. A mains cut can otherwise stop the MQTT message. LoRaWAN can still work with an independently powered gateway and backhaul.

Enable [MQTT discovery](https://www.home-assistant.io/integrations/mqtt/). Discovery adds the alarm panel, zone and system sensors, relay states and last trigger. Enter your panel code in the [MQTT text](https://www.home-assistant.io/integrations/text.mqtt/) field **Clear faults with code** to clear repaired faults.

ID is the twelve lowercase hexadecimal digits of the station MAC. Give Gander read access to both command topics. Only Home Assistant should publish to `gander/ID/ha`. Other controllers use `gander/ID/set`, which has a separate retry timer.

Check `gander/ID/availability` before trusting retained `gander/ID/state`. Events arrive on `gander/ID/event`. Deduplicate by ID and seq. Send ARM_HOME, ARM_AWAY, DISARM, CLEAR, GATE, LIGHT_ON or LIGHT_OFF followed by one space and the code to `gander/ID/set`. Never retain commands. An acknowledgement does not prove anyone saw the alarm.

## LoRaWAN

Enable radio only after checking antenna selection and local approval. Use private Class A OTAA, LoRaWAN 1.0.x, EU868, 868.1, 868.3 and 868.5 MHz only, with a +10 dBm conducted ceiling. Enter JoinEUI and DevEUI as 16 hexadecimal digits each, most significant first, and AppKey as 32. Install [the decoder](lorawan-decoder.js) on FPort 10. Provide independent power and backhaul for the gateway.

Gander tries radio when MQTT disconnects or a message goes five seconds without acknowledgement. Alarms and tamper bypass ordinary delays and retry about every 15 seconds while airtime remains. Other joins slow to once a day. Gander also checks in daily. Only an uplink opens receive windows. [BENCH.md](BENCH.md) gives the message formats.

## When something is wrong

* Check wiring, lid, supply and pack before clearing faults. Repaired faults clear after ten healthy minutes. **Clear faults** keeps the event log. Triggers 1–8 are loops, 9 is the lid, 10 is detector power and 11 is the siren.
* Detector power retries after 30 seconds. On reserve it turns off about 15 minutes after the outage began or below 6.6 V. An automatic restart keeps that timer running. After complete power loss during a recorded outage, detector power stays off until the supply recovers. Relays drop on supply failure.
* A suitable supply allows slow recovery at 120 mA from 5.8 V to below 7.2 V without a pack check. After a check Gander can request up to 600 mA at 8.30 V. Charging requires roughly 15–32 °C at the bead. For a deeply discharged, damaged, hot or unresponsive pack, disconnect it safely and consult the supplier. Never bypass protection.
* Once configured, Gander restarts if neither route confirms an alarm or tamper within one minute. It can restart again after another 5, 15 and 60 minutes. The siren timer keeps running. Automatic restarts wait until setup and USB data are off and any exit or entry delay has ended. Without a broker or gateway these restarts are normal.
* A wrong code delays that address or MQTT topic for 2 to 32 seconds. After repeated failures all unknown addresses share one attempt a minute. Someone who keeps guessing can hold you up for hours. Then use Home Assistant or a phone that got in during the last 30 days, and take the guest off your network.
* If you forget the code while disarmed, replace the settings in setup. While armed, PAIR cannot help. Arrange alternate protection and have the installer isolate the loads and recommission with fresh radio credentials. A lost setup password also requires installer recovery.

## Security

Isolate HTTP and MQTT on a trusted network. Both carry secrets in clear text. Restrict broker access and logging. USB data is off during normal use. Setup can enable it for ten disarmed minutes. Physical access to BOOT permits flash reads and firmware replacement. For irreversible hardening on a fresh unit, read [Espressif's ESP32-S3 procedure](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/security/security-features-enablement-workflows.html) before enabling flash encryption or Secure Boot V2. These supplied images and recovery steps assume an unfused board.

## Evidence and limits

[The build report](build-report.txt) covers the release boot, emulated faults and host models. No live installation, RF coverage, physical output, charging safety or endurance has been verified. Version 1.0 has no BLE setup, signed remote update, rollback, UTC history, capacity gauge or independent hardware siren timeout. A failed switch, processor, supply or communication path can defeat an alarm.
