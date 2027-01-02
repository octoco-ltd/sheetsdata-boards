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
* **Without a battery Gander keeps going**, also when one supply replaces the other. That works with a USB charger that offers 15 V. While the siren sounds it then switches the detectors off, so that the siren has enough.

This needs board revision B. On revision A the same file works as version 1.1 did.

An update from 1.0 or 1.1 keeps your settings and the event log. Test the battery once after it.

## Load the firmware

Do this with the bare board on the table, before it goes into the case and before it has a battery. You need a computer with a USB-A socket, a USB-A to USB-C cable that also carries data, and [Python](https://www.python.org/downloads/) 3.10 or later. Open a terminal in this folder, the one with `provision.py` in it.

1. Install the two tools. On a Mac or on Linux first make a place for them. Type the second of these lines again in every new terminal:

   ```sh
   python3 -m venv ~/gander-tools
   . ~/gander-tools/bin/activate
   ```

   Then, on every computer:

   ```sh
   python -m pip install esptool==5.7.0 esp-idf-nvs-partition-gen==0.4.0
   ```

2. Check that the files arrived whole. Compare the two long numbers with `release/SHA256SUMS`. Stop if one differs.

   ```sh
   cd release
   shasum -a 256 -c SHA256SUMS                         # Mac and Linux
   certutil -hashfile gander-esp32s3.bin SHA256        # Windows, one file at a time
   cd ..
   ```

3. Connect nothing else to the board. Hold the small button **BOOT** on the board, plug in the USB cable, and let go of the button after a second. The lights stay dark, except that CHG may flash: the chip is waiting for its program.

4. Find the name of the new port. On a Mac it looks like `/dev/cu.usbmodem101`, on Linux like `/dev/ttyACM0`, and on Windows like `COM5`, in the Device Manager under Ports. Put it in place of PORT below.

5. Give the board its password and its program. The first command prints a **setup password** of 16 characters once. Write it down and keep it: you need it on your phone, and it can't be read back. It writes only into an empty place.

   ```sh
   python provision.py PORT
   python -m esptool --chip esp32s3 --port PORT write-flash 0 release/gander-esp32s3.bin
   ```

6. Unplug the cable and plug it in again, without BOOT. Now PWR flashes three times every two seconds, and a short chirp comes every ten. That is right: Gander runs, and it misses its battery. Nothing on the computer shows any more, because Gander keeps its USB data switched off. Unplug it and go on with the case.

If it doesn't go as planned:

* **No port appears.** Try another cable. Many only charge. Then repeat step 3.
* **`python3 -m venv` is refused** on Linux. Install the package `python3-venv` first. **`python` is not found** on Windows: type `py` instead.
* **The port is refused** on Linux. Type `sudo usermod -a -G dialout $USER`, log out and in again, and repeat step 3.
* **"This Gander already has a setup password."** Somebody has done step 5 before. If you know the password, leave the first command out. If it is lost, and only then, erase it with `python -m esptool --chip esp32s3 --port PORT erase-region 0x310000 0x4000` and run both commands again.
* **PAIR does nothing later.** The password is missing. Do steps 3 to 6 again. If the battery is connected by then, get the chip to wait as described below for an update, and at the end touch RUN and GND once more without BOOT, in place of step 6.

**To update a Gander** that is in use, disarm it and load the application only. Settings, event log and password stay. With a battery connected, step 3 is different: plug in the cable, hold BOOT, touch the pads RUN and GND, 8 mm above it, with tweezers for a moment, and let go of BOOT. When the command has finished, touch RUN and GND once more, this time **without** BOOT. Gander doesn't run again until you do. PWR has to light or flash within a few seconds. If all lights stay dark, do it again. Only then unplug the cable, and test the battery. Never load a test build or an old copy of the memory onto a working panel.

```sh
python -m esptool --chip esp32s3 --port PORT write-flash 0x10000 release/gander-esp32s3-app.bin
```

To build the files yourself, see [BENCH.md](BENCH.md).

## Wire the board with power off

Wire zones 1–8 in order across J1–J4, two per connector. Give each loop its own return. At the detector put 2.20 kΩ in series and 6.80 kΩ across the normally closed contact. Use 1% resistors and up to 50 m each way with at most 30 Ω total wire and contact resistance. A short or cut indicates tamper. A bridge across the contact can look closed.

* J6 drives a 12 V electronic siren that draws 0.15 to 1 A. With a smaller one the battery test can't tell whether the battery is good, and Gander doesn't arm. Fit two 1 kΩ resistors in series across it at the siren.
* J7 supplies detectors through separate pairs, up to 300 mA total. J8 pulses the gate and J9 switches a light for up to an hour. These normally open dry contacts take resistive loads up to 0.4 A at 12 V DC, each behind a fuse that resets itself. Revision A has no such fuses: fit one of 0.5 A in each of the two circuits there.
* Use an isolated, regulated 12.0–13.8 V DC adapter rated for at least 2 A on J5, or a USB-C charger that offers 15 V at 1.5 A or more on J10. Both together are fine too. The transformer of your old panel usually gives 16 V AC. Gander does not run from it. On a revision A board it destroys the input: never connect it there.
* Connect a finished, independently protected 2S pack rated for at least 3 Ah and 4 A continuous to J13. Check polarity with a meter. Fix the insulated 10 kΩ NTCLE100E3103JB0 bead to the cells and connect it to J14. The pack must accept 8.30 V and 0.6 A. On a revision A board the charger can start before the firmware runs, and the pack must then accept 8.40 V nominal, up to 8.455 V with tolerance, and 1 A. Read the board power notes and [bench checks](BENCH.md) first.

## Set up and test the battery

1. Hold the **PAIR** button on the left side for five seconds. On your phone, join the Wi-Fi **Gander-xxxx** with the setup password and open [192.168.4.1](http://192.168.4.1/). The first setup stays open until you save. Later ones close ten minutes after you held PAIR, or when you arm. If the phone says that this Wi-Fi has no internet, stay on it. Only one phone at a time can join.
2. Fill in the form and press **Save and restart**. The page shows later what is stored, except for passwords and codes. Leave those empty to keep them, and type them again if you change the network, the broker or the radio they belong to.

   |Field|What it means|
   |---|---|
   |Wi-Fi name, Wi-Fi password|Your home network, 2.4 GHz with WPA2. The chip doesn't see 5 GHz networks.|
   |MQTT host, port, user, password|The broker of your Home Assistant. Only the name or address, without `mqtt://`. Without a broker, enter the address of your router.|
   |Panel code|Six to eight digits to arm and disarm. Choose ones that nobody would guess.|
   |Country|Its two capital letters, such as GB, DE or ZA. If the chip doesn't know it, Gander keeps to what is allowed everywhere.|
   |Seconds to leave after arming|Time to get out before Gander watches.|
   |Seconds to disarm after coming in|Time to open the page on your phone and type the code. Try it, and don't make it too short.|
   |Gate pulse|How long the GATE contact closes.|
   |Power supply|Only for a revision A board. Revision B finds out by itself.|
   |Largest dip, largest drop left after 2 s|Limits for the battery test. Keep 500 and 100 mV, unless the maker of your battery says otherwise.|
   |LoRaWAN radio|See [below](#lorawan). Leave it off if you don't have a gateway.|

   For each zone that has a cable, give a name and a type:

   |Field|What it means|
   |---|---|
   |Type|**Door or window** and **Motion** are watched while armed. **Always on** raises an alarm at any time, such as a panic button. Set such a zone up last, once you have opened the page in your home network (step 5). **Unused** has no cable.|
   |You come in here|Tick it for the front door, and for a motion detector that sees you on your way to the phone. All other zones sound the siren at once.|
   |Also watched in Arm home|Tick it for the doors and windows that should be watched while you sleep. Gander refuses **Arm home** as long as no such zone is ticked.|
   |Motion detector ready after|How long a motion detector needs after it gets power. 60 seconds suit most.|

   Use plain English letters, digits and signs only. Letters with accents don't work, also not in the name of the Wi-Fi.
3. Let the battery charge. Hold PAIR again for five seconds and open the page: it shows the voltage in mV. Wait for 7600 or more. A new battery charges slowly until it has passed its test, so that can take a day.
4. Now test the battery. Warn everyone and protect your ears. Unplug the power, so that Gander runs from its battery, wait ten seconds and press **Test the battery with the siren**. The siren sounds for one second, and two seconds later the page says **Battery test passed**. Plug the power in again.
   * **The siren drew too little**: it draws less than 0.15 A. Take another one.
   * **The siren stayed silent**: Gander found another fault and didn't sound it. The page names it. Nothing is known about the battery yet.
   * **Battery test failed**: the battery gave way too far. Gander charges it slowly up to 7800 mV. Test again above 7600. Replace the battery if it fails again.
5. Find the panel in your home network: most routers list it as **Gander-xxxx**. If it isn't there after a minute, hold PAIR again for five seconds and type the name and password of your Wi-Fi once more. Let the router always give it the same address, and keep that address as a bookmark on every phone that should arm and disarm. Then practise, with the siren covered: arm, come in, disarm, and open each door and window once.

Until the test has passed, Gander runs from the supply, reports trouble and refuses to arm. Repeat the test every 30 days, and after the battery was unplugged or ran empty. Gander sends a reminder seven days before it is due and again on the day. If you miss it, it shows trouble and goes on working. How long your battery really lasts only a trial can tell.

## Arm and disarm

Open the page at the panel's address. Anybody in your network sees whether it is armed. Everything else needs the code. **Show details** lists zones, battery, faults and the last events. Look at the page after each command: it shows what Gander did.

* **Arm away** watches all zones in use. **Arm home** watches the zones that you ticked for it, and the ones that are always on. Close the doors and windows first that have no time to disarm. While you leave you can pass the motion detectors and use the door you come in by. Three chirps mean that a zone was open. It isn't watched until it closes. After one long chirp Gander refused, and **Show details** says why.
* **Disarm** ends every delay and silences the siren. If you open a zone without time to disarm while you come in, the siren sounds at once.
* An alarm lasts until somebody disarms, also when the siren has long stopped. Gander goes on watching, charges its battery and reports new openings.
* **Tamper**: while armed, the lid, the box leaving the wall, a cut or shorted cable, and a fault of the detector supply or the siren's wire raise an alarm too.
* In a power cut, motion detectors lose their power after 15 minutes, to save the battery. You can still arm: Gander leaves them out, says so and watches the doors.
* If Gander restarts while you leave, it is armed at once. If it restarts while you come in, the siren sounds.
* If you get a new router while you are away or armed, give it the name and password of the old one.

The siren sounds for up to 15 minutes. Ten minutes after it ends, a new opening can sound it for five minutes, four times in 24 hours. Each zone reports at most once in ten seconds. When the battery is nearly empty (below 5.8 V) the siren stops, so that the radio can go on sending. It may sound again once Gander has read 6.1 V or more.

## Lights and sounds

| Indicator | What it means |
|---|---|
| PWR | Steady means qualified power. One, two or three flashes every two seconds mean reserve, limited supply or trouble respectively. |
| CHG | Steady means charging. Flashing indicates suspension on a fault. Darkness alone does not establish a full pack. |
| ARM | It is dark when disarmed and steady during arming and watch. In setup it is on for a second and off for a second, and in an alarm it flashes four times a second. PAIR also lights it. |
| Buzzer | A short chirp confirms a change. One or two chirps a second mark exit or entry. A chirp every ten seconds means trouble or tamper. A longer tone every two seconds signals an active alarm. |

## Home Assistant

Give the router, access point and broker backup power. **Without your Wi-Fi you can't disarm Gander or silence its siren**, and a mains cut stops the MQTT message. Over LoRaWAN you can, but it takes a while: see below. LoRaWAN can still work with an independently powered gateway and backhaul.

Enable [MQTT discovery](https://www.home-assistant.io/integrations/mqtt/). Discovery adds the alarm panel, zone and system sensors, relay states and last trigger. Enter your panel code in the [MQTT text](https://www.home-assistant.io/integrations/text.mqtt/) field **Clear faults with code** to clear repaired faults.

ID is the twelve lowercase hexadecimal digits of the station MAC. Give Gander read access to both command topics. Only Home Assistant should publish to `gander/ID/ha`. Other controllers use `gander/ID/set`, which has a separate retry timer.

Check `gander/ID/availability` before trusting retained `gander/ID/state`. Events arrive on `gander/ID/event`. Deduplicate by ID and seq. Send ARM_HOME, ARM_AWAY, DISARM, CLEAR, GATE, LIGHT_ON or LIGHT_OFF followed by one space and the code to `gander/ID/set`. Never retain commands. An acknowledgement does not prove anyone saw the alarm.

## LoRaWAN

Enable radio only after checking antenna selection and local approval. Use private Class A OTAA, LoRaWAN 1.0.x, EU868, with a +10 dBm conducted ceiling. Gander sends at 868.1, 868.3 and 868.5 MHz only, also when your server offers more channels. That is fine: every EU868 gateway listens there. Enter JoinEUI and DevEUI as 16 hexadecimal digits each, most significant first, and AppKey as 32. Install [the decoder](lorawan-decoder.js) on FPort 10. Provide independent power and backhaul for the gateway.

Gander tries radio when MQTT disconnects or a message goes five seconds without acknowledgement. Alarms and tamper bypass ordinary delays and retry about every 15 seconds while airtime remains. Other joins slow to once a day. A command from you can reach Gander only in the two seconds after Gander has sent something. So, while the broker is away, it also sends a short check-in every two minutes as long as the siren sounds, and every half hour otherwise. Expect to wait that long to arm, disarm or silence it by radio, and longer if messages get lost on the way. Where you can't accept that, you need Wi-Fi at the panel. With the broker online Gander checks in by radio once a day. [BENCH.md](BENCH.md) gives the message formats.

## When something is wrong

* Check wiring, lid, supply and pack before clearing faults. Repaired faults clear ten minutes after Gander last saw them. **Clear faults** keeps the event log. Triggers 1–8 are loops, 9 is the lid or the wall, 10 is detector power and 11 is the siren.
* A zone that you no longer use, or whose cable is broken, can be set to **Unused** in setup. Its old fault goes with it, and the rest can be armed.
* To take the box off the wall yourself, disarm, take it down and use **Clear faults**. Gander then waits until it sees the magnet again.
* If the battery is pulled out or its protection has tripped, Gander notices within a minute or so, at the latest after a quarter of an hour, and reports trouble. It gives a pack whose protection has tripped a small current for a few seconds, and again every quarter of an hour. That brings most of them back.
* If the page says that the radio or the network doesn't work, restart Gander: disarm it, hold PAIR, open the setup page and press **Save and restart**. If you can't disarm or the page doesn't open, open the case, unplug its supply and its battery for ten seconds, and test the battery afterwards. If the fault comes back, the board needs repair. The zones and the siren go on working. With a broken radio, switch LoRaWAN off in setup, or the battery test stays blocked. The gate and the light wait until you press **Clear faults**.
* With a wrong supply at 12 V IN and neither USB nor a battery, the board gets no power at all. It stays dark and can't say why.
* If Gander can't read its own memory when it starts, it sounds the alarm, because it can't know whether it was armed. Hold PAIR for five seconds to silence it. It needs repair.
* If you set Gander up again in your LoRaWAN server, give it a new AppKey, there and in Gander's setup. Otherwise it goes on with the old connection, which the server has forgotten.
* **Show details** also says whether the MQTT broker is connected, and ends with the recent events. After *refused* it says why arming was refused.
* The gate and the light wait until stored trouble is cleared.
* If a detector's supply is overloaded, Gander tries again after 30 seconds. On battery it turns off about 15 minutes after the outage began or below 6.6 V, also when the readings stop. An automatic restart keeps that timer running. After complete power loss during a recorded outage, detector power stays off until the supply recovers. Relays drop on supply failure.
* A tested battery charges with up to 600 mA to 8.30 V. An untested one charges with 120 mA until it is full or passes its test, for 24 hours at most. One that failed its test charges with 120 mA up to 7.8 V. A sound pack of 3 Ah is usually full by then. If not, Gander reports trouble, and the next battery test starts the charge again. So does any pack on a USB charger that offers only 9 V, or 5 V at 3 A. A charger with less than that runs Gander but never fills the battery. The page says so (or **Weak supply**, if it gives less than 1.5 A at 5 V), and it becomes trouble once the battery is no longer full. Charging runs between about 10 and 42 °C at the bead. Above about 37 °C the charger lowers voltage and current by itself. **Show details** says when the pack is too cold, too hot or its bead is missing. For a deeply discharged, damaged, hot or unresponsive pack, disconnect it safely and consult the supplier. Never bypass protection.
* Once configured, Gander restarts if neither route confirms an alarm or tamper within one minute. It can restart again after another 5, 15 and 60 minutes. The siren timer keeps running. Automatic restarts wait until setup and USB data are off and any exit or entry delay has ended. Without a broker or gateway these restarts are normal. After each one the motion detectors need their warm-up again.
* A wrong code delays that address or MQTT topic for 2 to 32 seconds. After repeated failures all unknown addresses share one attempt a minute. Someone who keeps guessing can hold you up for hours. Then use Home Assistant or a phone that got in during the last 30 days, and take the guest off your network.
* If you forget the code while disarmed, replace the settings in setup. While armed, PAIR cannot help. Arrange alternate protection and have the installer isolate the loads and recommission with fresh radio credentials. A lost setup password also requires installer recovery.

## Security

Isolate HTTP and MQTT on a trusted network. Both carry secrets in clear text. Restrict broker access and logging. USB data is off during normal use. Setup can enable it for ten disarmed minutes. Physical access to BOOT permits flash reads and firmware replacement. For irreversible hardening on a fresh unit, read [Espressif's ESP32-S3 procedure](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/security/security-features-enablement-workflows.html) before enabling flash encryption or Secure Boot V2. These supplied images and recovery steps assume an unfused board.

## Evidence and limits

[The build report](build-report.txt) covers the release boot, emulated faults and host models. Follow the [bench checks](BENCH.md) for the power supply, battery, siren and radios. Version 1.2 has no BLE setup, signed remote update, rollback, UTC history or capacity gauge. If the processor hangs with the siren on, a timer on the revision B board ends it after 16 to 31 minutes. A failed switch, processor, supply or communication path can defeat an alarm.
