# Fern, a plant monitor

![Fern in the soil while it charges, with the USB-C cable in its left side](../pictures/fern-charging.webp)

Fern reports soil, light, temperature and humidity to Home Assistant, and lasts about three months on a charge. How it
was made: https://sheetsdata.com/blog/astra-designs-a-plant-monitor (if that page still shows an older revision, build from
the files here)

GPT-6.3 Astra designed the board and wrote the firmware. Claude designed the case, reviewed the rest and made
revision C. **It hasn't been built yet**, and the firmware has run in an emulator, not on a board. AI can make mistakes:
use it at your own risk.

## New in revision C

- **Fern stays in its pot while it charges.** The USB-C port moved from the bottom to the left side, 5 cm above the soil
  and under a small gutter.
- **The soil probe's own cable fits.** In revision B you had to cut it and put another plug on.
- **The battery is watched while it charges.** A thermistor on it allows charging only between about 3 and 39 °C.
- **Any USB port will do.** Fern takes less than 100 mA, so a charge takes about a night.
- **A wet or broken probe does less harm.** The current into it is limited to about 40 mA.
- **The battery's voltage is measured twice as exactly**, to about ±0.07 V by calculation.

Revision C needs firmware 2.0. The wrong version stays dark on the board and breaks nothing. The older revision is in this
repository's history.

## What is where

| Folder | What it holds |
|---|---|
| [hardware/](hardware) | Revision C in KiCad 10, with the Gerbers, the parts list, the placement file, a list of where pin 1 has to be, and the design notes. Start with its [README](hardware/README.md). |
| [firmware/](firmware) | Version 2.0, with finished files in `release/`, the tests, and how to load and set it up: [README](firmware/README.md). |
| [case/](case) | The printed parts as STL and STEP, their source, and how to put it together: [HOWTO.txt](case/HOWTO.txt). |
| [current/](current) | How the battery's current runs through the copper of the board, and how much of it gets lost ([README](current/README.md)). |

![Fern opened: the board, the soil probe and its folded cable in the case, the front beside it](../pictures/fern-inside.webp)

**To build one**, you need the board with its parts, a printed case, a DFRobot SEN0193 soil probe, a small battery, a
thermistor and a soldering iron for its two wires. [HOWTO.txt](case/HOWTO.txt) has the shopping list and takes you
through it.

## Licence

The board and the case: [hardware/LICENSE.txt](hardware/LICENSE.txt) and [case/LICENSE.txt](case/LICENSE.txt). The
firmware: MIT, in [firmware/LICENSE.txt](firmware/LICENSE.txt). The results in `current/`: [LICENSE.txt](../LICENSE.txt)
at the top. Symbols, footprints and 3D models from the KiCad libraries keep their own licence, as the `hardware/`
and `case/` licence files say.
