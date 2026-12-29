# Gander, an alarm controller

![Gander in its case](../pictures/gander-cover.webp)

Eight wired zones, a siren, Wi-Fi, LoRa as the second way out, USB-C and a battery inside, on a four-layer board with
two chip antennas. How it was made: https://sheetsdata.com/blog/astra-designs-an-alarm-controller

GPT-6.3 Astra designed the board and wrote the firmware, and Claude designed the case and reviewed the rest. **It hasn't
been built yet**, and the firmware has run in an emulator, not on a board. AI can make mistakes: use it at your own risk.

## What is where

| Folder | What it holds |
|---|---|
| [hardware/](hardware) | Revision A in KiCad 10, with the Gerbers, the parts list, the placement file and the design notes. Start with its [README](hardware/README.md). |
| [firmware/](firmware) | Version 1.0, with finished files in `release/`, the tests, and how to load and set it up: [README](firmware/README.md). |
| [case/](case) | The printed parts as STL and STEP, their source, and how to put it together: [HOWTO.txt](case/HOWTO.txt). |
| [current/](current) | Results: where the current of the 4 MHz clock comes back through the ground, as SheetsData's own solver worked it out ([README](current/README.md)). You can change the frequency on [the board's page](https://sheetsdata.com/blog/astra-designs-an-alarm-controller#current). |

![Gander opened: the board, the battery and the wires of the zones in the case](../pictures/gander-opened.webp)

## Licence

The board and the case: [hardware/LICENSE.txt](hardware/LICENSE.txt) and [case/LICENSE.txt](case/LICENSE.txt). The
firmware: MIT, in [firmware/LICENSE.txt](firmware/LICENSE.txt); RadioLib, in `firmware/components/`, keeps its own. The
results in `current/`: [LICENSE.txt](../LICENSE.txt) at the top. Symbols, footprints and 3D models from the KiCad
libraries keep their own licence, as the `hardware/` and `case/` licence files say.
