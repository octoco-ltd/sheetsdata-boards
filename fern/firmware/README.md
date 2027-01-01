# Fern firmware 2.0 · Rev C

The firmware has run in an emulator, never on a board. Its tests run on any computer. [build-report.txt](build-report.txt) says what they cover.

Fern wakes every 15 minutes to read light, air, soil and battery. It sends one report to your local MQTT broker and sleeps. If delivery fails, Fern keeps measuring and retries after 15, 30, 60 and then 120 minutes, every two hours thereafter. Only the newest reading goes through.

**This version is for revision C of the board.** On a revision B board it finds no valid battery voltage, so Fern stays dark: no radio, no probe, no light. Version 1 does the same on a revision C board. Nothing breaks. Load the right version and Fern works.

**New in 2.0:** Fern can stay in its pot while it charges, and it goes on sending the soil moisture. It measures its battery more exactly, to about ±0.07 V instead of ±0.16 V. It is awake for a shorter time, which saves a little energy. These are calculated figures.

## Build and load

**Load the firmware before you close the case.** You need the WAKE button and the battery's plug for it.

You need a charged protected pack, a USB-C data cable and a Mac or Linux computer. Run these commands in the firmware directory. The two ready-made images need only Python 3 and these tools.

```sh
python3 -m venv ~/.fern-tools
. ~/.fern-tools/bin/activate
python -m pip install 'esptool>=4.8,<5' esp-idf-nvs-partition-gen
(cd release && shasum -a 256 -c *.sha256)
```

Stop if either checksum fails. On Linux you can use `sha256sum -c` instead.

**Enter the loader.** Check with a meter that the pack's plus is on the side marked +. Unplug USB and the pack. Hold WAKE, connect the pack, release WAKE and plug in USB. If the pack is already connected, you can also hold WAKE, touch the pads EN and GND with a piece of wire for a moment, and then release WAKE.

**Find the port.** `ls /dev/ttyACM*` on Linux or `ls /dev/cu.usbmodem*` on a Mac shows it, for example `/dev/ttyACM0`. Write it below in place of PORT. Nothing there? Then the cable carries only power, or Fern isn't in the loader. If Linux says "Permission denied", run `sudo usermod -aG dialout $USER`, log out and in again.

**First load only.** Run the provisioner once. Keep the 16-character setup password it shows after verification. Stay in the loader for the second command. The full image erases network settings and calibration but leaves the password alone.

```sh
python provision.py PORT
python -m esptool --chip esp32c3 --port PORT write_flash 0 release/fern-esp32c3.bin
```

**Update a Fern with this same flash layout.** Enter the loader and use only the application image at 0x10000 to keep your settings. After either load, reset: unplug USB and the pack, and connect the pack again without holding WAKE.

```sh
python -m esptool --chip esp32c3 --port PORT write_flash 0x10000 release/fern-esp32c3-app.bin
```

**Does it run?** A new Fern stays dark until you tap WAKE. On battery it then flashes twice, because it has no settings yet. On USB the charger has the light, so a tap shows nothing there. If it stays dark on battery, reset it once more. If that doesn't help, check the pack with a meter and load again.

**Lost password or interrupted provisioning?** The installer refuses to overwrite an identity. Enter the loader and erase just the 16 KiB identity area below. This also removes any custom battery meter correction. Re-enter the loader, run `python provision.py PORT` again and reset. Your network and probe settings survive.

```sh
python -m esptool --chip esp32c3 --port PORT erase_region 0x310000 0x4000
```

To build from source instead, use an active ESP-IDF v5.5.7 environment. Run `idf.py set-target esp32c3`, then `cmake --build build --parallel 2`. Provision new boards as above and load with `idf.py -p PORT flash`.

## Set up a pot

1. Hold WAKE on the running board for five seconds and release. Join `Fern-` followed by four letters or digits with the setup password. The password is the one `provision.py` showed. Stay connected despite the no-internet warning. Open [192.168.4.1](http://192.168.4.1/) with JavaScript enabled. Setup lasts five minutes. For a long session plug in USB. Fern can stay in its pot.
2. Enter your 2.4 GHz WPA2 network and password, the address of your MQTT broker (a name or an IPv4 address), its port (usually 1883) and its login, if it has one. Home Assistant can run a broker as an add-on. A blank password keeps the old one for the same Wi-Fi network or the same broker host, port and user. Tick **Clear** to remove the broker login. Network and plant names accept UTF-8 up to 32 and 48 bytes respectively. Use printable ASCII elsewhere.
3. Name the pot and choose SEN0193 or resistive. A resistive probe needs a 10 kΩ resistor between pins 3 and 1 in the lead and electrodes on 2 and 3. Push the probe's plug onto the three pins marked G V S: black on G, red on V, blue on S.
4. Put the probe into dry soil as deep as it will stay, with the case 15 mm above the soil and, if the battery allows, USB unplugged. Press **Dry** and wait for five readings. Water the pot and let it drain, then press **Wet**. You can save Dry and come back later. If the readings are close or noisy, check the probe and its plug and repeat. Take both marks again after moving the probe or changing the soil.
5. Press **Save** to close setup and try a report. **Cancel** or letting the timer expire leaves the previous settings alone.

Setup uses HTTP over the protected Wi-Fi link. Flash stores settings unencrypted. MQTT sends readings and credentials in clear text. Keep the broker on a trusted private network and allow each Fern to publish only to its own topics.

### If the probe's plug is the wrong way round

Nothing should break, because the red wire stays in the middle. But the soil reading is wrong, and **it can look real**. By calculation **Probe ADC** then shows somewhere around 0.9 to 1.5 V, which a dry probe shows too, and it hardly moves when you water. In setup, Wet is then usually refused as too close or noisy. If you took the marks before, Fern may keep saying that the soil is dry.

So if the soil stays dry on the screen after you watered, turn the plug round before you water again. That cures it. If you took Dry or Wet with the plug the wrong way, take both again.

## Charging

Plug in USB-C. Fern can stay in its pot. Charging is slow, to be gentle on the battery: from the low warning, one night is usually enough. A full charge from empty takes about 11 to 12 hours, but the charger stops after 10. Unplug Fern for a moment and plug it in again if you want the rest.

Fern charges only while the battery is between about 3 and 39 °C. If it is colder or warmer, charging waits, and the light can stay on. The charger does this by itself. The firmware can't change it and doesn't know the temperature.

If you do take Fern out of its pot, put it back before you unplug it. On battery Fern always sends what the probe feels, and in the air that is 0 %.

## Button and light

Tap WAKE to try now without moving the next reading. If Fern resets unexpectedly, it stops sending for 15 minutes, and for up to two hours if that keeps happening. On battery WAKE then only gives two flashes and setup stays closed. To send or open setup sooner, connect USB and press again. After a brownout, USB does not shorten the hour described below. Holding WAKE during reset puts the chip in the loader. Reset again with WAKE released to run.

| Red light | Meaning |
|---|---|
| One flash | The broker has the report. |
| Two flashes | Reporting failed, a tap found no settings, setup failed to open or Fern is waiting after an unexpected reset. |
| Three flashes | Low battery takes priority over the report result. |
| One flash every two seconds | Setup is open. Flashes pause during probe readings. |
| Steady on USB | Charging, or waiting because the battery is too cold or too warm. Still on after a day in a normal room? Then look at the thermistor: with a bad joint at TEMP or a broken wire Fern doesn't charge. Dark means full, stopped after 10 hours or no battery. |

**After two flashes**, hold WAKE again and read **Last error**. Check the Wi-Fi password, signal and router DHCP, then broker address, port, credentials and publish permissions. Re-enter a changed password and save. If setup never opens, check the pack and provisioning. For stage messages listen to the pad TX at 115200 baud with a 3.3 V serial adapter, its ground on the pad GND.

Leave the pack fitted. Below 3.60 V Fern rests the probe and radio until 3.70 V. Below 3.30 V it waits in the dark for USB, checking hourly if connected. Invalid readings get a second try, then a three-hour wait. An unexpected reset pauses reporting for at least one regular interval. After brownout the radio needs an hour and 3.75 V.

On USB the charger controls the light. Voltage is measured at the charger, and the case gets a little warm, so Fern sends no battery percentage and no air readings. It sends the soil percentage only from 5 % up. Less than that could be a probe in the air, and nobody should water a plant because Fern lies on the table. Air readings start again 15 minutes after Fern notices that you unplugged it. The same 15 minutes pass after a cold start. A new cable or tap on USB gives about a minute of Serial/JTAG service on a healthy pack.

## Readings and Home Assistant

Enable [MQTT discovery](https://www.home-assistant.io/integrations/mqtt/#mqtt-discovery). Fern announces eight sensors and two binary sensors. They [expire](https://www.home-assistant.io/integrations/sensor.mqtt/#expire_after) after 9,000 seconds without an update. The broker retains the last report at QoS 1, so restarting Home Assistant can replay an old reading.

Listen on `fern/+/state`. Each Fern uses its 12-digit station MAC as the middle part of the topic.

```json
{"v":1,"id":"aabbccdd03af","session":"5a893dc1","seq":42,"ts":null,"soil_pct":54,"soil_mv":870,"temp_c":22.5,"rh_pct":51.2,"lux":432.8,"als_raw":805,"als_gain":0.125,"bat_mv":3850,"bat_pct":50,"low":false,"usb":false,"rssi_dbm":-61,"flags":["no_time"]}
```

Use `id`, `session` and `seq` together to spot duplicates. The router itself must serve NTP for `ts` to show UTC seconds since 1970. Missing numbers are `null`. Check `flags` for the reason. Soil percentage runs between your two marks. Without both marks, and below 5 % on USB, it is `null`. You still get the ADC voltage, about half the probe output, so you can test the probe on the bench. In an automation that waters, treat `null` as "don't know", not as dry. **Limit how much it may water in a day, and let it stop if the soil doesn't get wetter:** a probe cable that is broken or plugged in the wrong way round can read as dry. The light sensor looks out of the front, so turn the front to the window. The value isn't corrected for the printed window: use it to compare days and places. Above 100,000 lx Fern reports `light_sat` and keeps the raw count and gain. Temperature and humidity are those of the air just above the soil, not of the room. Battery percentage is approximate. The low warning starts below 3.70 V and clears above 3.80 V.

**To remove Fern**, turn it off. In an MQTT client find its ID and publish an empty retained message to each of its ten `homeassistant/<component>/fern_<id>_<key>/config` topics and to `fern/<id>/state`. Use the exact topics shown by the broker.
