# Boards designed by AI, with every file

Four small products, designed by AI agents that read the datasheets with [SheetsData](https://sheetsdata.com) and drew in KiCad. Everything to make one is here: schematic, board, factory files, case, 3D models and firmware.

| | |
|---|---|
| [![Gander](pictures/gander-cover.webp)](gander) | **[Gander](gander)**: an alarm controller. Eight wired zones, siren, Wi-Fi, LoRa as the second way out, USB-C and a battery inside. Four layers, two chip antennas. [How it was made](https://sheetsdata.com/blog/astra-designs-an-alarm-controller) |
| [![Fern](pictures/fern-cover.webp)](fern) | **[Fern](fern)**: a plant monitor for Home Assistant. Soil, light, temperature and humidity, about three months on a charge. [How it was made](https://sheetsdata.com/blog/astra-designs-a-plant-monitor) |
| [![CO2 light](pictures/co2-light-cover.webp)](co2-light) | **[CO2 light](co2-light)**: a desk light that goes from green to red as the air gets stale. [How it was made](https://sheetsdata.com/blog/claude-designs-a-co2-light) |
| [![Fan controller](pictures/fan-controller-cover.webp)](fan-controller) | **[Fan controller](fan-controller)**: a 24 V thermostat with a 5 V supply for a cabinet, on a DIN rail. No firmware. [How it was made](https://sheetsdata.com/blog/astra-designs-a-fan-controller) |

## What is where

Each folder has the same three:

- `hardware/`: the KiCad project with its own libraries, the Gerbers, the parts list and the placement file, and notes with the datasheet page behind each value.
- `case/`: the printed parts as STL and STEP, their source, and how to put it together.
- `firmware/`: source, tests and a guide to load it and set it up. Gander and Fern come with a finished file.

The fan controller needs no firmware.

- `current/`: how the current runs through the board's copper, as SheetsData's own solver worked it out, how it was checked and what was simplified. On the boards' pages you can play with what it found: [set the current of the fan controller](https://sheetsdata.com/blog/astra-designs-a-fan-controller#current), [make the air worse for the CO2 light](https://sheetsdata.com/blog/claude-designs-a-co2-light#current), [wake Fern up](https://sheetsdata.com/blog/astra-designs-a-plant-monitor#current) or [change the frequency on Gander](https://sheetsdata.com/blog/astra-designs-an-alarm-controller#current).
- `heat/`, for the fan controller: how warm the board gets, and what keeps the heat away from its sensor, also worked out by SheetsData's own solver.

## Good to know

These are design examples. **None of them has been built yet.** They were checked against the makers' datasheets by separate AI sessions, and the firmware ran in an emulator, not on a board. AI can make mistakes, so use them at your own risk. If you build one, we'd love to hear how it went: open an issue.

GPT-6.3 Astra designed Gander, Fern and the fan controller, and wrote their firmware. Claude designed the CO2 light and the cases, and reviewed the rest.

## Licence

Use, change, make and sell them, without asking and without naming us: see [LICENSE.txt](LICENSE.txt). The firmware is under the MIT licence in its own folder. Symbols, footprints and 3D models from the KiCad libraries keep theirs, CC BY-SA 4.0 with KiCad's exception for designs.
