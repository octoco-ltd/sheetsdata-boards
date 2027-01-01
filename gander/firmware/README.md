# Gander 1.2 for Rev B and Rev A

A design example. Nobody has built it yet, and this firmware has run in an emulator only.

Gander watches eight normally closed circuits, the lid and both field outputs. It sounds a local alarm and tries MQTT or optional LoRaWAN. It works without Home Assistant.

**Keep another alarm in service.** Use Gander indoors in dry rooms with low-voltage equipment. It has no alarm certification. Keep it away from fire and life-safety duties, mains switching and self-powered sirens.

## What is new in 1.2

* **Gander picks its supply.** It measures the 12 V terminals and the USB socket, runs from the adapter when that is good and from USB otherwise. There is nothing to choose in setup.
* **The wrong supply does no harm and gets named.** The transformer of an old panel gives alternating current. Gander keeps its input shut and says why. It also says so for 9 V or 15 V adapters.
* **A weak adapter or a loose wire gets three tries.** Then USB takes over for an hour, if it is there, and Gander reports it.
* **Gander notices when the box leaves the wall.** It looks for a magnet on the wall behind it. It starts to watch once it has seen the magnet, and the page says so: **Watches the wall**.
* **The siren's wire is watched in both directions**: a cut, a short, and a siren that gets no voltage while it should sound.
* **The battery waits for the firmware.** It isn't charged before the firmware runs, or after it has stopped. A charger that does not start is reported.
* **A missing battery is noticed while the charger runs**, and one whose protection has tripped is woken.
* **A 9 V USB charger fills the battery too**, slowly. One that can't is named.
* **Without a battery Gander keeps going**, also when one supply replaces the other. In an alarm it then switches the detectors off, so that the siren has enough.

This needs board revision B. On revision A the same file works as version 1.1 did.

An update from 1.0 or 1.1 keeps your settings and the event log. Test the battery once after it.

## Load the firmware

Do this with the bare board on the table, before it goes into the case and before it has a battery. You need a computer with a USB-A socket, a USB-A to USB-C cable that also carries data, and [Python](https://www.python.org/downloads/) 3.10 or later. Open a terminal in this folder, the one with `provision.py` in it.

1. Install the two tools. On a Mac or on Linux first make a place for them. Type the second of these lines again in every new terminal:

   ```sh
   python3 -m venv ~/gander-tools
   . ~/gander-tools/bin/activate
   ```

   Then, on every computer (esptool 5.7.0 and esp-idf-nvs-partition-gen 0.4.0 are known to fit):

   ```sh
   python -m pip install esptool esp-idf-nvs-partition-gen
   ```

2. Check that the files arrived whole. Compare the two long numbers with `release/SHA256SUMS`. Stop if one differs.

   ```sh
   cd release
   shasum -a 256 -c SHA256SUMS                         # Mac and Linux
   certutil -hashfile gander-esp32s3.bin SHA256        # Windows, one file at a time
   cd ..
   ```

3. Connect nothing else to the board. Hold the small button **BOOT** on the board, plug in the USB cable, and let go of the button after a second. All three lights stay dark: the chip is waiting for its program.

4. Find the name of the new port. On a Mac it looks like `/dev/cu.usbmodem101`, on Linux like `/dev/ttyACM0`, and on Windows like `COM5`, in the Device Manager under Ports. Put it in place of PORT below.

5. Give the board its password and its program. The first command prints a **setup password** of 16 characters once. Write it down and keep it: you need it on your phone, and it can't be read back. It writes only into an empty place.

   ```sh
   python provision.py PORT
   python -m esptool --chip esp32s3 --port PORT write_flash 0 release/gander-esp32s3.bin
   ```

6. Unplug the cable and plug it in again, without BOOT. Now PWR flashes three times every two seconds, and a short chirp comes every ten. That is right: Gander runs, and it misses its battery. Nothing on the computer shows any more, because Gander keeps its USB data switched off. Unplug it and go on with the case.

If it doesn't go as planned:

* **No port appears.** Try another cable. Many only charge. Then repeat step 3.
* **The port is refused** on Linux. Type `sudo usermod -a -G dialout $USER`, log out and in again, and repeat step 3.
* **"This Gander already has a setup password."** Somebody has done step 5 before. If you know the password, leave the first command out. If it is lost, and only then, erase it with `python -m esptool --chip esp32s3 --port PORT erase_region 0x310000 0x4000` and run both commands again.
* **PAIR does nothing later.** The password is missing. Do steps 3 to 6 again.

**To update a Gander** that is in use, disarm it and load the application only. Settings, event log and password stay. With a battery connected, step 3 is different: plug in the cable, hold BOOT, touch the pads RUN and GND, 8 mm above it, with tweezers for a moment, and let go of BOOT. Unplug the cable before you switch the computer off. Never load a test build or an old copy of the memory onto a working panel.

```sh
python -m esptool --chip esp32s3 --port PORT write_flash 0x10000 release/gander-esp32s3-app.bin
```

To build the files yourself, see [BENCH.md](BENCH.md).

## Wire the board with power off

Wire zones 1–8 in order across J1–J4, two per connector. Give each loop its own return. At the detector put 2.20 kΩ in series and 6.80 kΩ across the normally closed contact. Use 1% resistors and up to 50 m each way with at most 30 Ω total wire and contact resistance. A short or cut indicates tamper. A bridge across the contact can look closed.

* J6 drives a 12 V electronic siren that draws 0.15 to 1 A. With a smaller one the battery test can't tell whether the battery is good, and Gander doesn't arm. Fit two 1 kΩ resistors in series across it at the siren.
* J7 supplies detectors through separate pairs, up to 300 mA total. J8 pulses the gate and J9 switches a light for up to an hour. These normally open dry contacts take resistive loads up to 0.4 A at 12 V DC, each behind a fuse that resets itself.
* Use an isolated, regulated 12.0–13.8 V DC adapter rated for at least 2 A on J5, or a USB-C charger that offers 15 V at 1.5 A or more on J10. Both together are fine too. The transformer of your old panel usually gives 16 V AC. Gander does not run from it. On a revision A board it destroys the input: never connect it there.
* Connect a finished, independently protected 2S pack rated for at least 3 Ah and 4 A continuous to J13. Check polarity with a meter. Fix the insulated 10 kΩ NTCLE100E3103JB0 bead to the cells and connect it to J14. The pack must accept 8.30 V and 0.6 A. On a revision A board the charger can start before the firmware runs, and the pack must then accept 8.40 V nominal, up to 8.455 V with tolerance, and 1 A. Read the board power notes and [bench checks](BENCH.md) first.

## Set up and check the pack

1. While disarmed, release PAIR and hold it for five seconds. Join **Gander-xxxx** with the setup password and open [192.168.4.1](http://192.168.4.1/). The first setup stays open until you save. After that, setup closes after ten minutes. Arming closes it too.
2. Enter your 2.4 GHz WPA2 network, MQTT host and port, country and a six to eight digit panel code. The country is its two capital letters, such as GB, DE or ZA. If the Wi-Fi chip doesn't know it, Gander keeps to what is allowed everywhere. Choose eight unpredictable digits. The optional MQTT login lets Gander use its own broker account. Without a broker, enter the address of your router. The page shows what is stored. Leave a password or key empty to keep it. If you change the network, the broker or the radio identity, enter its secret again. Saving restarts Gander. Only on a revision A board: under **Power supply** choose **USB only**, or **12 V adapter, with or without USB** when an adapter is wired to J5.

   Gander takes plain English letters, digits and signs only. Letters with accents don't work, also not in the name of the Wi-Fi. Enter the MQTT host without `mqtt://`. At least one zone needs a type and a name.
3. For the first battery test keep the suggested limits: **largest dip** 500 mV and **largest drop left after 2 s** 100 mV. This allows a brief dip but requires most of it to recover. Verify both limits with your pack supplier before relying on them. Name and select each loop type. Tick Home for night protection. Set entry, exit and detector warm-up times. Always-on contacts ignore Home and entry delay. Unused zones get no supervision.
4. Let the battery charge first. The setup page shows its voltage in mV: go on from about 7600. A new battery charges slowly until it has passed its test, at 120 mA, so that can take a day.
5. With the settings saved, warn everyone and protect hearing. Unplug the power, so that Gander runs from its battery. Hold PAIR for five seconds again, open the page and press **Test the battery with the siren**. It sounds for one second, and two seconds later the page says **Battery test passed**. Plug the power in again. If the page says that the siren drew too little, it draws less than 0.15 A: take another one. Repeat after complete power loss and every 30 days. Gander sends a reminder seven days before the test is due and again on the day. If you miss it, it shows trouble and goes on working. Until a test has passed, Gander runs from the supply, reports trouble and refuses to arm. Test reserve life separately.

## Arm and disarm

Open the numeric IPv4 address from your router’s DHCP list. The public page shows panel state. Each action needs the code. **Show details** lists zones, battery, faults and recent events. Check that each command took effect.

**Arm away** covers all used zones. **Arm home** includes the zones you ticked and always-on contacts. Close immediate and always-on contacts first. On reserve, motion detectors lose their power 15 minutes after the outage began. You can still arm: Gander bypasses them, reports it and watches the doors. You can pass motion detectors and use the entry door during exit. Three chirps mean an open zone is bypassed until it closes. For a long refusal chirp, see **Show details**.

**Disarm** cancels the delays or silences the siren. An immediate contact during entry triggers at once. The lid, a box taken off the wall, damaged loops, failed detector supply and siren wire raise tamper while armed. An always-on contact can trigger even while disarmed. If a reset interrupts exit, Gander arms immediately. If it interrupts entry, the alarm sounds.

The first siren period lasts up to 15 minutes. Ten minutes after it ends, a new opening can sound it for five minutes. Gander allows four repeats in a rolling day and one alarm event per zone every ten seconds. Below 5.8 V on SYS the siren stops, so that the radio can go on sending. It may sound again only after Gander has read 6.1 V or more. Losing the reading keeps it off.

## Lights and sounds

| Indicator | What it means |
|---|---|
| PWR | Steady means qualified power. One, two or three flashes every two seconds mean reserve, limited supply or trouble respectively. |
| CHG | Steady means charging. Flashing indicates suspension on a fault. Darkness alone does not establish a full pack. |
| ARM | It is dark when disarmed and steady during arming and watch. In setup it is on for a second and off for a second, and in an alarm it flashes four times a second. PAIR also lights it. |
| Buzzer | A short chirp confirms a change. One or two chirps a second mark exit or entry. A chirp every ten seconds means trouble or tamper. A longer tone every two seconds signals an active alarm. |

## Home Assistant

Give the router, access point and broker backup power. **Without your Wi-Fi you can't disarm Gander or silence its siren**, except over LoRaWAN, and a mains cut stops the MQTT message. LoRaWAN can still work with an independently powered gateway and backhaul.

Enable [MQTT discovery](https://www.home-assistant.io/integrations/mqtt/). Discovery adds the alarm panel, zone and system sensors, relay states and last trigger. Enter your panel code in the [MQTT text](https://www.home-assistant.io/integrations/text.mqtt/) field **Clear faults with code** to clear repaired faults.

ID is the twelve lowercase hexadecimal digits of the station MAC. Give Gander read access to both command topics. Only Home Assistant should publish to `gander/ID/ha`. Other controllers use `gander/ID/set`, which has a separate retry timer.

Check `gander/ID/availability` before trusting retained `gander/ID/state`. Events arrive on `gander/ID/event`. Deduplicate by ID and seq. Send ARM_HOME, ARM_AWAY, DISARM, CLEAR, GATE, LIGHT_ON or LIGHT_OFF followed by one space and the code to `gander/ID/set`. Never retain commands. An acknowledgement does not prove anyone saw the alarm.

## LoRaWAN

Enable radio only after checking antenna selection and local approval. Use private Class A OTAA, LoRaWAN 1.0.x, EU868, 868.1, 868.3 and 868.5 MHz only, with a +10 dBm conducted ceiling. Enter JoinEUI and DevEUI as 16 hexadecimal digits each, most significant first, and AppKey as 32. Install [the decoder](lorawan-decoder.js) on FPort 10. Provide independent power and backhaul for the gateway.

Gander tries radio when MQTT disconnects or a message goes five seconds without acknowledgement. Alarms and tamper bypass ordinary delays and retry about every 15 seconds while airtime remains. Other joins slow to once a day. Gander also checks in daily. Only an uplink opens receive windows. [BENCH.md](BENCH.md) gives the message formats.

## When something is wrong

* Check wiring, lid, supply and pack before clearing faults. Repaired faults clear after ten healthy minutes. **Clear faults** keeps the event log. Triggers 1–8 are loops, 9 is the lid or the wall, 10 is detector power and 11 is the siren.
* A zone that you no longer use, or whose cable is broken, can be set to **Unused** in setup. Its old fault goes with it, and the rest can be armed.
* To take the box off the wall yourself, disarm, take it down and use **Clear faults**. Gander then waits until it sees the magnet again.
* If the battery is pulled out or its protection has tripped, Gander notices within a minute or so, at the latest after a quarter of an hour, and reports trouble. It gives a pack whose protection has tripped a small current for a few seconds, and again every quarter of an hour. That brings most of them back.
* With a wrong supply at 12 V IN and neither USB nor a battery, the board gets no power at all. It stays dark and can't say why.
* If Gander can't read its own memory when it starts, it sounds the alarm, because it can't know whether it was armed. Hold PAIR for five seconds to silence it. It needs repair.
* **Show details** ends with the recent events. After *refused* it says why arming was refused.
* Detector power retries after 30 seconds. On reserve it turns off about 15 minutes after the outage began or below 6.6 V, also when the readings stop. An automatic restart keeps that timer running. After complete power loss during a recorded outage, detector power stays off until the supply recovers. Relays drop on supply failure.
* A suitable supply allows slow recovery at 120 mA from 5.8 V to below 7.2 V without a pack check. After a check Gander can request up to 600 mA at 8.30 V. An untested pack above that charges at 120 mA until it is full or passes the check, for 24 hours at most. A sound pack of 3 Ah is usually full by then. If not, Gander reports trouble, and the next battery test starts the charge again. So does any pack on a USB charger that offers only 9 V, or 5 V at 3 A. A charger with less than that runs Gander but never fills the battery. The page says so (or **Weak supply**, if it gives less than 1.5 A at 5 V), and it becomes trouble once the battery is no longer full. Charging runs between about 10 and 42 °C at the bead. Above about 37 °C the charger lowers voltage and current by itself. **Show details** says when the pack is too cold, too hot or its bead is missing. For a deeply discharged, damaged, hot or unresponsive pack, disconnect it safely and consult the supplier. Never bypass protection.
* Once configured, Gander restarts if neither route confirms an alarm or tamper within one minute. It can restart again after another 5, 15 and 60 minutes. The siren timer keeps running. Automatic restarts wait until setup and USB data are off and any exit or entry delay has ended. Without a broker or gateway these restarts are normal.
* A wrong code delays that address or MQTT topic for 2 to 32 seconds. After repeated failures all unknown addresses share one attempt a minute. Someone who keeps guessing can hold you up for hours. Then use Home Assistant or a phone that got in during the last 30 days, and take the guest off your network.
* If you forget the code while disarmed, replace the settings in setup. While armed, PAIR cannot help. Arrange alternate protection and have the installer isolate the loads and recommission with fresh radio credentials. A lost setup password also requires installer recovery.

## Security

Isolate HTTP and MQTT on a trusted network. Both carry secrets in clear text. Restrict broker access and logging. USB data is off during normal use. Setup can enable it for ten disarmed minutes. Physical access to BOOT permits flash reads and firmware replacement. For irreversible hardening on a fresh unit, read [Espressif's ESP32-S3 procedure](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/security/security-features-enablement-workflows.html) before enabling flash encryption or Secure Boot V2. These supplied images and recovery steps assume an unfused board.

## Evidence and limits

[The build report](build-report.txt) covers the release boot, emulated faults and host models. Follow the [bench checks](BENCH.md) for the power supply, battery, siren and radios. Version 1.2 has no BLE setup, signed remote update, rollback, UTC history or capacity gauge. If the processor hangs with the siren on, a timer on the revision B board ends it after 16 to 31 minutes. A failed switch, processor, supply or communication path can defeat an alarm.
