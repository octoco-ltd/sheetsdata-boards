# Gander, an alarm controller

![Gander in its case](../pictures/gander-cover.webp)

Eight wired zones, a siren, Wi-Fi, LoRa as the second way out, USB-C and a battery inside, on a four-layer board with
two chip antennas. How it was made: https://sheetsdata.com/blog/astra-designs-an-alarm-controller

GPT-6.3 Astra designed the board and wrote the firmware. Claude designed the case, reviewed the rest and made revision
B. **It hasn't been built yet**, and the firmware has run in an emulator, not on a board. AI can make mistakes: use it
at your own risk.

## New in revision B

- **The old panel's transformer at the 12 V terminals can't destroy it.** Many old alarm panels run from 16 V
  alternating current. Connected there by mistake, that would have destroyed revision A. Now a switch keeps it out, and
  Gander says what is wrong.
- **It picks its own supply.** 12 V, USB-C or both: there is nothing to choose. If one goes, it takes the other.
- **It notices when somebody takes it off the wall.** A magnet sits behind the case, and a sensor on the board looks
  for it.
- **The siren always stops.** The firmware ends it after 15 minutes. If the processor hangs, a timer on the board does it
  after about 25, 31 at the latest.
- **It knows whether the siren is there**, and whether it got any voltage.
- **The battery waits for the firmware** before it is charged. A missing battery is noticed, and one that has switched
  itself off is woken.
- **Wrong wiring does less harm**: the zones stand 12 V, and each relay contact has a fuse that resets itself.

The case belongs to revision B. Firmware 1.2 also runs on a board of revision A.

## What is where

| Folder | What it holds |
|---|---|
| [hardware/](hardware) | Revision B in KiCad 10, with the Gerbers, the parts list, the placement file and the design notes. Start with its [README](hardware/README.md). What its copper does, as two solvers worked it out: [solver/](hardware/solver). |
| [firmware/](firmware) | Version 1.2, with finished files in `release/`, the tests, and how to load and set it up: [README](firmware/README.md). |
| [case/](case) | The printed parts as STL and STEP, their source, board and case together as STEP, and how to put it together: [HOWTO.txt](case/HOWTO.txt). |
| [current/](current) | Results: where the current of the 4 MHz clock comes back through the ground, as SheetsData's own solver worked it out ([README](current/README.md)). You can change the frequency on [the board's page](https://sheetsdata.com/blog/astra-designs-an-alarm-controller#current). |

![Gander opened: the board, the battery and the wires of the zones in the case](../pictures/gander-opened.webp)

## Licence

The board and the case: [hardware/LICENSE.txt](hardware/LICENSE.txt) and [case/LICENSE.txt](case/LICENSE.txt). The
firmware: MIT, in [firmware/LICENSE.txt](firmware/LICENSE.txt); RadioLib, in `firmware/components/`, keeps its own. The
results in `current/`: [LICENSE.txt](../LICENSE.txt) at the top. Symbols, footprints and 3D models from the KiCad
libraries keep their own licence, as the `hardware/` and `case/` licence files say.
