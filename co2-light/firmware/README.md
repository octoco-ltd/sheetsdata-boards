# Firmware of the air dial

**It compiles, and its rules are tested on a computer. It hasn't run on a board yet.** Small on purpose: dial, sensor, lid, night, and Wi-Fi that stays off unless you set it up.

## What it does

| You | The light |
|---|---|
| plug it in | waits until it has seen the computer for a second, or two seconds without one (a charger), then starts sensor and lights. First number after about seven seconds |
| press the lid | day, evening, off, day |
| hold it for 3 seconds, let go | sets up Wi-Fi: a blue dot runs round. Join the open network "Air dial", open http://192.168.4.1. Five minutes, then it closes |
| hold it while plugging in, let go after 1 to 9 seconds | waits for new firmware over USB |

| A light | means |
|---|---|
| one pale light at the start | no reading yet |
| the first one blinks | the sensor doesn't answer; its supply is switched off and on again |
| the middle one blinks | three short starts in a row, so probably a weak port: the radio stays off |
| the last one blinks | the lid is stuck; everything else goes on |

With Wi-Fi there is a page with the values, and `/values` as JSON for a home system. Ask it once a minute or less: every answer pauses the sensor.

## Rules it keeps, and why

- **Pause measurements for Wi-Fi.** Before joining a network, serving a reading or opening the setup network, the firmware allows at least 500 ms after the stop command finishes on I²C (SCD4x v1.7, pp. 8, 10). If the command fails, it switches off the sensor supply. After about a second without a request it resumes measurements. The radio can still send background packets. Check TP10 for dips below 4.0 V during these bursts ([power tests](../../loop-log/CO2-LIGHT-LOOP.md#4-simulation)).
- 802.11b is off, 15 dBm at most, set in two places. No Bluetooth.
- The lights: 50 mA on average, worked out before every message; 16 mA in the evening. If a current limiter reports, they go darker for ten minutes.
- The first instruction after a reset takes IO6 and IO7 off their pull-ups, because the sensor has no supply yet.
- The computer goes quiet: lights, sensor and radio off, a look for USB once a second. Not in the first five seconds, so that it can always be programmed.
- A reading taken while the lid is pressed is thrown away.

## Tested, and not

`test/run.sh` needs only a C compiler. It checks the rules one by one, then runs the whole of `main.c` against a made-up port, lid, sensor and radio: a computer, a charger, a sleeping computer, a jammed lid, a dead sensor, a limiter, and a page asked for all the time for two hours. The simulated stop takes 13 ms so a timer started before the I²C transfer will fail the test. A separate check exercises the 500 ms boundary across clock wrap.

Not tested: anything that needs the chip. That includes the pins and timings of the drivers, everything in `radio.c`, sleep and its current, and the way into the loader. Try these first on a board, with an oscilloscope on TP10 while it answers.

## Build and load

ESP-IDF v5.5.7:

```
idf.py set-target esp32c6
idf.py build
idf.py -p PORT flash
```

Unplug it afterwards and plug it in again. `build-report.txt` has the sizes and checksums of our build, `air-dial.map.xz` its map. The build is repeatable: the same source and tools give the same file.

Good to know: the set-up network is open and its page is plain HTTP, so the password of your Wi-Fi travels unprotected for that moment, and it is stored unencrypted in the chip. The page with the values is open to everybody in your network.
