# Firmware of the CO2 light

Version 0.3.0, for board revision 0.7. It also runs on revision 0.6 and finds out by itself which one it is on.

Small on purpose: the dial, the sensor, the lid, the night, and Wi-Fi that stays off unless you set it up. "Air dial" is the light's own name: its Wi-Fi network and its page are called that.

**The ready image is in `release/`.** Its rules are tested on a computer. On your first board, work through "Try these first" below.

## Load it

You need a USB-C data cable, a computer and Python 3. The board shows up as a serial port by itself; there is no driver to install.

1. Plug a new board into the computer. It has no firmware yet, so it can be loaded straight away, best before you put it in its case.
2. If there is firmware on it already, hold the lid down (or the button on the board) while you plug in the cable, and let go after about three seconds. The light stays dark: it waits for firmware.
3. In the folder of this file (replace PORT: `/dev/cu.usbmodem...` on a Mac, `/dev/ttyACM0` on Linux, `COM3` or similar on Windows):

```
python3 -m pip install "esptool>=4.8,<5"
(cd release && shasum -a 256 -c SHA256SUMS)
python3 -m esptool --chip esp32c6 -p PORT write_flash 0x0 release/co2-light-esp32c6.bin
```

4. Unplug it and plug it in where it will live: a phone charger with 5 V and at least 1 A, or a computer's USB-C port. A hub without its own supply is too weak.

**If the light goes dark while the computer is on:** some computers, above all Linux laptops with a power-saving tool, put a quiet USB device to sleep, and the light takes that for the computer's own sleep. Use a charger, or a USB-C port with a USB-C cable: most newer ones offer 1.5 A, and there it stays on.

If the light no longer listens to its lid, open the case and join the pads BOOT and GND on the underside of the board while you plug in the cable. It then waits for firmware too.

Stop if a checksum doesn't agree. On Linux use `sha256sum -c`. The full image erases your Wi-Fi and height. To load a new version and keep them, write only the program: `write_flash 0x10000 release/co2-light-esp32c6-app.bin`.

## Set it up

**Set your height above sea level, also if you don't want Wi-Fi.** The air is thinner higher up, and without the height the sensor reads too low: by the gas law about 1 % for every 100 m. Until it is set, the last light of the dial glows pale. At the sea, enter 0.

1. Hold the lid for three seconds and let go. A blue dot runs round the dial.
2. Join the open Wi-Fi network **Air dial** with a phone and open **http://192.168.4.1**. If the phone complains that there is no internet, stay connected.
3. Give your height in metres. Give the name and password of your Wi-Fi (2.4 GHz) too, or leave them empty and the radio stays off.
4. Press Store. If you do nothing, the network closes after five minutes.

The page shows what is stored, except the password. Leave the password empty to keep it. The network is open, so somebody nearby could read your Wi-Fi password while you send it.

"Degrees the light warms its sensor" starts at 12, our calculated value (`calc/warmth.txt` in the hardware folder). Once the light has run for an hour, compare its page with a good thermometer beside it: if the page reads 2 degrees too warm, write 14. The light follows its own brightness and radio from there. Until you have compared it, the temperature may be wrong by up to 5 degrees, and after that by about 2: it's a hint and no thermometer. The setting changes temperature and humidity, not the CO2.

Afterwards the light has a page in your network: **http://air-dial**, or the address that your router shows for "air-dial". The page asks for new values every half a minute. `/values` gives the same as JSON:

```
{"state":"ok","co2_ppm":812,"temperature_c":22.4,"humidity_percent":46,"age_s":3,"unaired_h":14}
{"state":"no reading yet","co2_ppm":null,"unaired_h":14}
{"state":"sensor fault","co2_ppm":null,"unaired_h":14}
{"state":"reads too low","co2_ppm":null,"unaired_h":14}
```

`unaired_h` counts the hours of measuring since it last met fresh air. Ask as often as you like, but a new reading comes only every five seconds.

## Give it fresh air once a week

A CO2 sensor drifts, by a little every month. This one corrects itself: it takes the freshest air of a week for outdoor air. That works only if the room really is aired now and then.

- **Once a week at least, open the window wide until only one or two lights are left on the dial.** That takes about a quarter of an hour, and it's the better the longer. The light notices it by itself.
- **The first light turns blue** when it hasn't met fresh air for a week. It goes on measuring, but it has stopped correcting itself, so that it can't take stale air for fresh. Air the room, and the blue goes away.
- **Blue and blinking, without an arc:** it reads less than outdoor air can have. Then calibrate it by hand.

**Calibrate it by hand** when it blinks blue, or after a month in a room that is never aired:

1. The sensor has to be at least five days old. Put the running light outdoors in the shade, or at a wide-open window, and wait ten minutes. Keep people's breath away from it.
2. Hold the lid for three seconds, join **Air dial**, open http://192.168.4.1, tick "The light stands in fresh air now" and press Store.
3. Leave it alone. A blue arc grows for five minutes. When it is full, the sensor has been told that this is outdoor air, 430 ppm.

If the first light turns blue for a minute instead, the air didn't keep still or wasn't fresh, and nothing was changed. Try again.

## What you do, what it does

| You | The light |
|---|---|
| plug it in | asks the port how much it gives. A USB-C port that offers 1.5 A or more: it starts at once. Otherwise it waits until it has seen a computer for a second, or two seconds without one (a charger). First number about five seconds later |
| press the lid | day, evening, off, day. In the evening every light is about an eighth as bright |
| hold it for 3 seconds, let go | sets up height and Wi-Fi, and calibrates in fresh air |
| hold it while plugging in, let go after 1 to 9 seconds | waits for new firmware over USB |

| A light | means |
|---|---|
| the arc | one light for every 100 ppm: green below 1000, amber from 1000, red from 2000 |
| only the first one, pale and steady | no reading yet |
| only the first one, blinking slowly, white | the sensor doesn't answer, or it hangs. It is switched off and on again until it works |
| **the first one blue, with the arc** | **no fresh air for a week: open the window** |
| only the first one, blinking slowly, blue | it reads less than outdoor air has: calibrate it in fresh air |
| a blue arc that grows | it is being calibrated: leave it alone |
| a blue dot that runs round | its own Wi-Fi network is open for setting up |
| the middle one blinks | three short starts in a row, so probably a weak supply: the radio stays off |
| the last one, pale and steady | nobody has set the height above sea level yet. Higher up the number is too low, so the air looks better than it is |
| the last one blinks | the lid is stuck; everything else goes on |

## Rules it keeps, and why

- **It never shows an old or an unbelievable number.** After 20 seconds without a reading, if the sensor doesn't start, if all three values stay the same to the last digit for a quarter of an hour, if the CO2 alone stays the same for an hour, or if it reads less than 300 ppm for a minute, the arc goes out and the first light blinks. The lights keep their last colour by themselves, so if the program hangs, a watchdog restarts it after ten seconds. After a pause of a minute, for example while you set up Wi-Fi, it waits for a new reading.
- **The sensor measures without a break**, because its self-calibration needs four hours in one piece. Outdoor air is set to 430 ppm, today's value; the sensor's own setting is 400. The firmware switches self-calibration off after 144 hours without fresh air (less than 580 ppm for three minutes), twelve hours before the sensor would correct itself.
- **Pages leave in short pieces**, 240 bytes every 25 ms. Board 0.6 needs that. Board 0.7 carries radio and sensor together for as long as they like (`calc/power.txt` in the hardware folder), and the pieces only keep the current of an old 500 mA port lower.
- **At such a port, joining a network and setting up stop the sensor**: they are a lot of sending. At a port that offers 1.5 A or more, nothing stops it. If the network is away, the light tries again after 30 seconds, then ever more rarely, down to once in five hours.
- What the program can't stop is the radio's own short messages that keep the connection alive.
- 802.11b is off, 15 dBm at most, set in two places. Bluetooth isn't used.
- The lights take 50 mA on average, worked out before every message, and 16 mA in the evening. If a current limiter reports, they go darker for ten minutes.
- The first instruction after a reset takes IO6 and IO7 off their pull-ups, because the sensor has no supply yet.
- When a computer goes to sleep, the light goes dark and comes back with it. The chip itself stays awake, or it would leave the USB and miss the computer's return: that takes 13 to 22 mA by calculation, more than the 2.5 mA of the USB rules. At a port that offers 1.5 A or more it stays on.
- A reading taken while the lid is pressed is thrown away.

## The tests, and what they can't show

`test/run.sh` needs only a C compiler. It checks the rules one by one. Then it runs the whole of `main.c` against a made-up port, lid, sensor and radio: a computer, a charger, a sleeping computer, a lid that is jammed or held through the start, a sensor that is dead, falls silent, hangs or drifts, a room that is never aired, a limiter, and two hours of radio traffic. It tries the drivers of the sensor, the lights and the USB-C contacts against models written from the datasheets. At last it asks for the web pages and checks every piece they send.

Somebody else planted 81 faults in the program to see whether the tests notice; where they didn't, a test was added. The same program also ran in an emulator, built for the ESP32-C3, a relative of this chip (`qemu-log.txt`): it started, counted its starts in flash, reported the missing sensor, and restarted by itself when it was made to hang. There is no emulator for the ESP32-C6 that runs the finished image, so these need the board: the real timings, joining a network, a computer that goes to sleep, and the way into the loader.

**Try these first,** with an oscilloscope on TP10 if you have one: the 5 V while it joins your Wi-Fi and while a page loads, the way into the loader with the case closed, and a computer that goes to sleep.

## Build it yourself

ESP-IDF v5.5.7:

```
idf.py set-target esp32c6
idf.py build
idf.py -p PORT flash
```

`build-report.txt` has sizes and checksums, `air-dial.map.xz` the map. The build is repeatable: the same source and tools give the same files.

Good to know: the pages are plain HTTP and open to everybody in your network, and the Wi-Fi password is stored unencrypted in the chip.
