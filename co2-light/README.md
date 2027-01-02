# CO2 light

![The CO2 light](../pictures/co2-light-cover.webp)

A desk light that goes from green to red as the air gets stale. Its files call it the air dial. How it was made:
https://sheetsdata.com/blog/claude-designs-a-co2-light

Claude designed it and its case, and other Claude sessions reviewed it. **It hasn't been built yet.** The firmware
is tested on a computer and in an emulator, but not on a board. AI can make mistakes: use it at your own
risk.

**Revision 0.7.** In the folder is everything to build one: order the board and its parts from the files in
[hardware/](hardware), print the [case/](case), load the [firmware/](firmware).

## What it does

- One light for every 100 ppm of CO2: green below 1,000, amber from 1,000, red from 2,000.
- It works on its own as soon as it has power. Wi-Fi is off unless you set it up; then it has a page of its own, and
  numbers for a home system.
- It runs on a phone charger with 5 V and at least 1 A, or on a computer. A USB-C port tells it how much it gives, and
  from 1.5 A on it stays awake when the computer sleeps.
- **Air the room once a week.** The sensor sets itself by the freshest air it meets. If it runs for a week without fresh
  air, the first light turns blue and asks for a window.
- If the sensor fails, hangs or reads less than outdoor air can have, the dial goes out and one light blinks. It
  doesn't go on showing an old number.

It is not a safety device. If it ever gets hot or smells, unplug it.

## What you need

| | |
|---|---|
| Boards, with all parts soldered on | JLCPCB makes at least 5 boards, and solders the parts on at least 2 of them. The parts are about 27 US dollars a board, 16 of them for the CO2 sensor; board, assembly and shipping come on top. **Get the sensor first:** it's often sold out there ([hardware/README.txt](hardware/README.txt)) |
| Printed case | about 35 g of white PETG, two and a half hours on an ordinary printer |
| Four screws M2 x 6 | cheese head or pan head, 4.4 mm wide at most, and the screwdriver for them |
| Four rubber feet that stick | round, 10 mm across, 3 mm high |
| A USB-C data cable | thin and soft, so that it doesn't pull at the light. Its plug may be 12.3 mm wide and 6.5 mm thick at most |
| A charger with 5 V and at least 1 A, or a computer | and a computer once, to load the firmware |
| Tools | side cutters and a small file for the board's frame, tweezers, a permanent marker for the scale |

## In which order

1. Get the sensors, then order the boards: [hardware/README.txt](hardware/README.txt).
2. Print the case, try the lid, and let the parts air for some days: [case/README.md](case/README.md).
3. Cut a board out of its frame and load the firmware: [firmware/README.md](firmware/README.md).
4. Put it together: [case/README.md](case/README.md#put-it-together).
5. Hold the lid for three seconds and enter your height above sea level: [firmware/README.md](firmware/README.md#set-it-up).

## New in 0.7

- The supply carries the radio, the sensor and the lights at the same time. In 0.6 the firmware had to keep them apart.
- The light measures what the USB-C port offers.
- The USB plug is soldered with longer tabs, its two control contacts are protected like the data lines, and the radio's converter
  has a shorter way for its current.
- The blue light, calibration in fresh air, and a correction of temperature and humidity that follows the light's own
  warmth.
- Gerbers, placement file and order note are here.

## What is where

| Folder | What it holds |
|---|---|
| [hardware/](hardware) | The board in KiCad 10 and [as a PDF](hardware/air-dial.pdf), the files to order it (Gerbers, `BOM.csv`, `CPL.csv`, `order/`), second choices for the parts, the design notes ([NOTES.md](hardware/NOTES.md)), the sums behind them as scripts in `calc/`, the questions to our field solvers in `solver/`, and the checks in `reports/`. Start with its [README.txt](hardware/README.txt). |
| [firmware/](firmware) | The finished files to load, the source, the tests, and how to set the light up: [README](firmware/README.md). |
| [case/](case) | The printed parts as STL, 3MF and STEP, the program that made them, and how to put it together: [README](case/README.md). |
| [current/](current) | Results: how the current of the 21 lights runs through the copper at every CO2 level, as SheetsData's own solver worked it out ([README](current/README.md)). You can make the air worse on [the board's page](https://sheetsdata.com/blog/claude-designs-a-co2-light#current). |

## Licence

The board, the case and the firmware: [hardware/LICENSE.txt](hardware/LICENSE.txt), [case/LICENSE.txt](case/LICENSE.txt)
and [firmware/LICENSE.txt](firmware/LICENSE.txt), all the same terms. The results in `current/`:
[LICENSE.txt](../LICENSE.txt) at the top. Symbols, footprints and 3D models from the KiCad libraries keep their own
licence, as each `LICENSE.txt` says.
