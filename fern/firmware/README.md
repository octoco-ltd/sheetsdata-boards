# Fern firmware 1.1 · Rev B

The firmware runs in an emulator, and its tests run on any computer. [build-report.txt](build-report.txt) says what they cover.

Fern wakes every 15 minutes to read light, air, soil and battery. It sends one report to your local MQTT broker and sleeps. If delivery fails, Fern keeps measuring and retries after 15, 30, 60 and then 120 minutes, every two hours thereafter. Only the newest reading goes through.

**New in 1.1:** Fern sends no soil percentage on USB power, because it comes out of the pot to charge and its probe then hangs in the air. After a cold start it sends no air readings for 15 minutes, because the battery may just have been charged and the case may still be warm. If the router gives Fern no address, its message always says so.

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

**Enter the loader.** Check with a meter that the pack's plus is on the side marked +. With USB and the cell disconnected, hold WAKE, connect the pack, release WAKE and plug in USB. With power already connected, hold WAKE, briefly join EN on TP1 to ground on TP4, remove the link and wait at least 3 ms before releasing WAKE. Replace PORT below with the serial device, for example `/dev/cu.usbmodem101` or `/dev/ttyACM0`.

**First load only.** Run the provisioner once. Keep the 16-character setup password it shows after verification. Stay in the loader for the second command. The full image erases network settings and calibration but leaves the password alone.

```sh
python provision.py PORT
python -m esptool --chip esp32c3 --port PORT write_flash 0 release/fern-esp32c3.bin
```

**Update a Fern with this same flash layout.** Enter the loader and use only the application image at 0x10000 to keep your settings. After either load, reset with WAKE released. No reaction after connecting the pack? Reset once more with WAKE released.

```sh
python -m esptool --chip esp32c3 --port PORT write_flash 0x10000 release/fern-esp32c3-app.bin
```

**Lost password or interrupted provisioning?** The installer refuses to overwrite an identity. Enter the loader and erase just the 16 KiB identity area below. This also removes any custom battery meter correction. Re-enter the loader, run `python provision.py PORT` again and reset. Your network and probe settings survive.

```sh
python -m esptool --chip esp32c3 --port PORT erase_region 0x310000 0x4000
```

To build from source instead, use an active ESP-IDF v5.5.7 environment. Run `idf.py set-target esp32c3`, then `cmake --build build --parallel 2`. Provision new boards as above and load with `idf.py -p PORT flash`.

## Set up a pot

1. Hold WAKE on the running board for five seconds and release. Join `Fern-` followed by four letters or digits with the setup password. The password is the one `provision.py` showed. Stay connected despite the no-internet warning. Open [192.168.4.1](http://192.168.4.1/) with JavaScript enabled. Setup lasts five minutes. For a long session, use USB with a healthy pack while Fern is out of the pot.
2. Enter your 2.4 GHz WPA2 network and password, the address of your MQTT broker (a name or an IPv4 address), its port (usually 1883) and its login, if it has one. Home Assistant can run a broker as an add-on. A blank password keeps the old one for the same Wi-Fi network or the same broker host, port and user. Tick **Clear** to remove the broker login. Network and plant names accept UTF-8 up to 32 and 48 bytes respectively. Use printable ASCII elsewhere.
3. Name the pot and choose SEN0193 or resistive. A resistive probe needs a 10 kΩ resistor between pins 3 and 1 in the lead and electrodes on 2 and 3.
4. Put the probe into dry soil as deep as it will stay, with the case 15 mm above the soil and USB unplugged. Press **Dry** and wait for five readings. Water the pot and let it drain, then press **Wet**. You can save Dry and come back later. If the readings are close or noisy, check the probe and repeat. Check both marks when you put Fern back after charging, and take them again after moving the probe or changing the soil.
5. Press **Save** to close setup and try a report. **Cancel** or letting the timer expire leaves the previous settings alone.

Setup uses HTTP over the protected Wi-Fi link. Flash stores settings unencrypted. MQTT sends readings and credentials in clear text. Keep the broker on a trusted private network and allow each Fern to publish only to its own topics.

## Button and light

Tap WAKE to try now without moving the next reading. If Fern resets unexpectedly, it stops sending for 15 minutes, and for up to two hours if that keeps happening. On battery WAKE then only gives two flashes and setup stays closed. To send or open setup sooner, connect USB and press again. After a brownout, USB does not shorten the hour described below. Holding WAKE during reset puts the chip in the loader. Reset again with WAKE released to run.

| Red light | Meaning |
|---|---|
| One flash | The broker has the report. |
| Two flashes | Reporting failed, a tap found no settings, setup failed to open or Fern is waiting after an unexpected reset. |
| Three flashes | Low battery takes priority over the report result. |
| One flash every two seconds | Setup is open. Flashes pause during probe readings. |
| Steady on USB | Charging. A dark LED cannot confirm a full or connected cell. |

**After two flashes**, hold WAKE again and read **Last error**. Check the Wi-Fi password, signal and router DHCP, then broker address, port, credentials and publish permissions. Re-enter a changed password and save. If setup never opens, check the pack and provisioning. For stage messages listen to UART0 TX on TP3 at 115200 baud with a 3.3 V adapter and common ground on TP4.

Leave the pack fitted. Below 3.60 V Fern rests the probe and radio until 3.70 V. Below 3.30 V it waits in the dark for USB, checking hourly if connected. Invalid readings get a second try, then a three-hour wait. An unexpected reset pauses reporting for at least one regular interval. After brownout the radio needs an hour and 3.75 V.

On USB the charger controls the light. Voltage is measured at the charger, and Fern sends no battery percentage, no soil percentage and no air readings. Air readings start again 15 minutes after Fern notices that you unplugged it. The same 15 minutes pass after a cold start. A new cable or tap on USB gives about a minute of Serial/JTAG service on a healthy pack.

## Readings and Home Assistant

Enable [MQTT discovery](https://www.home-assistant.io/integrations/mqtt/#mqtt-discovery). Fern announces eight sensors and two binary sensors. They [expire](https://www.home-assistant.io/integrations/sensor.mqtt/#expire_after) after 9,000 seconds without an update. The broker retains the last report at QoS 1, so restarting Home Assistant can replay an old reading.

Listen on `fern/+/state`. Each Fern uses its 12-digit station MAC as the middle part of the topic.

```json
{"v":1,"id":"aabbccdd03af","session":"5a893dc1","seq":42,"ts":null,"soil_pct":54,"soil_mv":870,"temp_c":22.5,"rh_pct":51.2,"lux":432.8,"als_raw":805,"als_gain":0.125,"bat_mv":3850,"bat_pct":50,"low":false,"usb":false,"rssi_dbm":-61,"flags":["no_time"]}
```

Use `id`, `session` and `seq` together to spot duplicates. The router itself must serve NTP for `ts` to show UTC seconds since 1970. Missing numbers are `null`. Check `flags` for the reason. Soil percentage runs between your two marks. Without both, and on USB, you still get the ADC voltage, about half the probe output, so you can test the probe on the bench. The light sensor looks out of the front, so turn the front to the window. The value isn't corrected for the printed window: use it to compare days and places. Above 100,000 lx Fern reports `light_sat` and keeps the raw count and gain. Temperature and humidity are those of the air just above the soil, not of the room. Battery percentage is approximate. The low warning starts below 3.70 V and clears above 3.80 V.

**To remove Fern**, turn it off. In an MQTT client find its ID and publish an empty retained message to each of its ten `homeassistant/<component>/fern_<id>_<key>/config` topics and to `fern/<id>/state`. Use the exact topics shown by the broker.
