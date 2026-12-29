# Boards designed by AI

Four small products, designed by AI agents that read the makers' datasheets with [SheetsData](https://sheetsdata.com) and drew in KiCad. Each comes with its schematic, board, case, 3D models and notes with the datasheet page behind each value. Most also have factory files and firmware, and all have results from SheetsData's own solver: see [what is where](#what-is-where).

| | |
|---|---|
| [![Gander](pictures/gander-cover.webp)](gander) | **[Gander](gander)**: an alarm controller. Eight wired zones, siren, Wi-Fi, LoRa as the second way out, USB-C and a battery inside. Four layers, two chip antennas. [How it was made](https://sheetsdata.com/blog/astra-designs-an-alarm-controller) |
| [![Fern](pictures/fern-cover.webp)](fern) | **[Fern](fern)**: a plant monitor for Home Assistant. Soil, light, temperature and humidity, about three months on a charge. [How it was made](https://sheetsdata.com/blog/astra-designs-a-plant-monitor) |
| [![CO2 light](pictures/co2-light-cover.webp)](co2-light) | **[CO2 light](co2-light)**: a desk light that goes from green to red as the air gets stale. [How it was made](https://sheetsdata.com/blog/claude-designs-a-co2-light) |
| [![Fan controller](pictures/fan-controller-cover.webp)](fan-controller) | **[Fan controller](fan-controller)**: a 24 V thermostat with a 5 V supply for a cabinet, on a DIN rail. No firmware. [How it was made](https://sheetsdata.com/blog/astra-designs-a-fan-controller) |

## What is where

Each board has a folder of its own, with a README that says what is in it.

- `hardware/` holds the KiCad 10 project with its own libraries, a parts list, and notes with the datasheet page behind each value. Gander, Fern and the fan controller also have the Gerbers and the placement file.
- `case/`: the printed parts as STL and STEP, and how to put it together. Gander, Fern and the fan controller also have its source.
- `firmware/`: source, tests and a guide to load it and set it up. Gander and Fern come with finished files. The fan controller needs no firmware.
- `current/`: how the current runs through the board's copper, as SheetsData's own solver worked it out, how it was checked and what was simplified. On the boards' pages you can play with what it found: [set the current of the fan controller](https://sheetsdata.com/blog/astra-designs-a-fan-controller#current), [make the air worse for the CO2 light](https://sheetsdata.com/blog/claude-designs-a-co2-light#current), [wake Fern up](https://sheetsdata.com/blog/astra-designs-a-plant-monitor#current) or [change the frequency on Gander](https://sheetsdata.com/blog/astra-designs-an-alarm-controller#current).
- `heat/`, for the fan controller: how warm the board gets, and what keeps the heat away from its sensor, also worked out by SheetsData's own solver.

`current/` and `heat/` hold results only. The solver itself is not part of this repository.

## Good to know

These are design examples. **None of them has been built yet.** They were checked against the makers' datasheets by separate AI sessions. Gander's and Fern's firmware ran in an emulator, and the rules of the CO2 light's firmware were tested on a computer, but none of it has run on a board. AI can make mistakes, so use them at your own risk.

GPT-6.3 Astra designed Gander, Fern and the fan controller, and wrote their firmware. Claude designed the CO2 light and the cases, and reviewed the rest.

## Contributing

If you build one, we'd love to hear how it went: [open an issue](https://github.com/octoco-ltd/sheetsdata-boards/issues). Mistakes, questions and pull requests are welcome too: see [CONTRIBUTING.md](CONTRIBUTING.md). Everyone who takes part follows the [code of conduct](CODE_OF_CONDUCT.md). Please report a security problem in the firmware by email instead, as [SECURITY.md](SECURITY.md) says.

## Licence

Use, change, make and sell them, without asking and without naming us: see [LICENSE.txt](LICENSE.txt). That covers the designs, the cases, the pictures and the notes, the results in `current/` and `heat/` included. Each board's `hardware/` and `case/` folders have their own `LICENSE.txt` with the same terms. The firmware of Gander and Fern is under the MIT licence, in its own folder, and RadioLib inside Gander's firmware keeps its own. The CO2 light's firmware has the same terms as its design. Symbols, footprints and 3D models from the KiCad libraries keep theirs, CC BY-SA 4.0 with KiCad's exception for designs.
