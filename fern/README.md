# Fern, a plant monitor

![Fern in its case](../pictures/fern-cover.webp)

Fern reports soil, light, temperature and humidity to Home Assistant, and lasts about three months on a charge. How it
was made: https://sheetsdata.com/blog/astra-designs-a-plant-monitor

GPT-6.3 Astra designed the board and wrote the firmware, and Claude designed the case and reviewed the rest. **It hasn't
been built yet**, and the firmware has run in an emulator, not on a board. AI can make mistakes: use it at your own risk.

## What is where

| Folder | What it holds |
|---|---|
| [hardware/](hardware) | Revision B in KiCad 10, with the Gerbers, the parts list, the placement file and the design notes. Start with its [README](hardware/README.md). |
| [firmware/](firmware) | Version 1.0, with finished files in `release/`, the tests, and how to load and set it up: [README](firmware/README.md). |
| [case/](case) | The printed parts as STL and STEP, their source, and how to put it together: [HOWTO.txt](case/HOWTO.txt). |
| [current/](current) | Results: how the battery's current runs through the copper while Fern is awake and while it sleeps, as SheetsData's own solver worked it out ([README](current/README.md)). You can wake Fern up on [the board's page](https://sheetsdata.com/blog/astra-designs-a-plant-monitor#current). |

![Fern opened: the board and the soil probe in the case, the lid beside it](../pictures/fern-inside.webp)

## Licence

The board and the case: [hardware/LICENSE.txt](hardware/LICENSE.txt) and [case/LICENSE.txt](case/LICENSE.txt). The
firmware: MIT, in [firmware/LICENSE.txt](firmware/LICENSE.txt). The results in `current/`: [LICENSE.txt](../LICENSE.txt)
at the top. Symbols, footprints and 3D models from the KiCad libraries keep their own licence, as the `hardware/`
and `case/` licence files say.
