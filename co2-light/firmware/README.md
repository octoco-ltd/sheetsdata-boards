# Firmware of the CO2 light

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

4. Unplug it, and plug it into a phone charger with 5 V and at least 1 A. Use a computer's port only to load firmware: while it waits for that, lights, sensor and radio are off and it needs little current.

If the light no longer listens to its lid, open the case and join the pads BOOT and GND on the underside of the board while you plug in the cable. It then waits for firmware too.

Stop if a checksum doesn't agree. On Linux use `sha256sum -c`. The full image erases your Wi-Fi and height. To load a new version and keep them, write only the program: `write_flash 0x10000 release/co2-light-esp32c6-app.bin`.

## Set it up

**Set your height above sea level, also if you don't want Wi-Fi.** The air is thinner higher up, and without the height the sensor reads too low: by the gas law about 1 % for every 100 m.

1. Hold the lid for three seconds and let go. A blue dot runs round the dial.
2. Join the open Wi-Fi network **Air dial** with a phone and open **http://192.168.4.1**. If the phone complains that there is no internet, stay connected.
3. Give your height in metres. Give the name and password of your Wi-Fi (2.4 GHz) too, or leave them empty and the radio stays off.
4. Press Store. If you do nothing, the network closes after five minutes.

The page shows what is stored, except the password. Leave the password empty to keep it. The network is open, so somebody nearby could read your Wi-Fi password while you send it.

"Degrees the sensor reads too warm" starts at 4, the sensor maker's own value. Once the light has run for an hour, compare it with a good thermometer beside it and correct the number. It changes temperature and humidity, not the CO2.

Afterwards the light has a page in your network: **http://air-dial**, or the address that your router shows for "air-dial". The page asks for new values every half a minute. `/values` gives the same as JSON:

```
{"state":"ok","co2_ppm":812,"temperature_c":22.4,"humidity_percent":46,"age_s":3}
{"state":"no reading yet","co2_ppm":null}
{"state":"sensor fault","co2_ppm":null}
```

Ask as often as you like, but a new reading comes only every five seconds.

## What you do, what it does

| You | The light |
|---|---|
| plug it in | waits until it has seen a computer for a second, or two seconds without one (a charger), then starts sensor and lights. First number after about seven seconds |
| press the lid | day, evening, off, day. In the evening every light is about an eighth as bright |
| hold it for 3 seconds, let go | sets up height and Wi-Fi |
| hold it while plugging in, let go after 1 to 9 seconds | waits for new firmware over USB |

| A light | means |
|---|---|
| the arc | one light for every 100 ppm: green below 1000, amber from 1000, red from 2000 |
| only the first one, pale and steady | no reading yet |
| only the first one, blinking slowly | the sensor doesn't answer. It is switched off and on again until it does |
| the middle one blinks | three short starts in a row, so probably a weak supply: the radio stays off |
| the last one blinks | the lid is stuck; everything else goes on |

## Rules it keeps, and why

- **It never shows an old number.** After 20 seconds without a reading, or if the sensor doesn't start, the arc goes out and the first light blinks. After a pause of a minute, for example while you set up Wi-Fi, it waits for a new reading.
- **The sensor measures without a break**, because its self-calibration needs four hours in one piece and takes the freshest air of a week for outdoor air. That is set to 430 ppm, today's outdoor air; the sensor's own setting is 400.
- **Pages leave in short pieces.** The sensor and the radio together could draw more than the board's limiter lets through. A piece of 240 bytes lasts 0.47 ms, and the next one follows 25 ms later. The reservoir on the board covers that (`calc/power.txt` in the KiCad archive).
- **Only joining a network and setting up stop the sensor**: they are a lot of sending. If the network is away, the light tries again after 30 seconds, then ever more rarely, down to once in five hours.
- What the program can't stop is the radio's own short messages that keep the connection alive.
- 802.11b is off, 15 dBm at most, set in two places. Bluetooth isn't used.
- The lights take 50 mA on average, worked out before every message, and 16 mA in the evening. If a current limiter reports, they go darker for ten minutes.
- The first instruction after a reset takes IO6 and IO7 off their pull-ups, because the sensor has no supply yet.
- When a computer goes quiet, the light goes dark and looks for USB once a second. Not in the first five seconds, so that it can always be programmed.
- A reading taken while the lid is pressed is thrown away.

## The tests, and what they can't show

`test/run.sh` needs only a C compiler. It checks the rules one by one. Then it runs the whole of `main.c` against a made-up port, lid, sensor and radio: a computer, a charger, a sleeping computer, a lid that is jammed or held through the start, a sensor that is dead or falls silent, a limiter, and two hours of radio traffic. At last it asks for the web pages and checks every piece they send.

No emulator covers this chip together with its sensor and radio, so these need the board: the pins and timings of the drivers, joining a real network, sleep and its current, and the way into the loader.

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
