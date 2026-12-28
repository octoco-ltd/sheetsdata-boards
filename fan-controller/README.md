# Fan controller

![The fan controller in its case](../pictures/fan-controller-cover.webp)

A 24 V thermostat with a 5 V supply for a cabinet, on a DIN rail. It needs no firmware. How it was made:
https://sheetsdata.com/blog/astra-designs-a-fan-controller

GPT-6.3 Astra designed the board, and Claude designed the case and reviewed the rest. **It hasn't been built yet.** AI
can make mistakes: use it at your own risk.

## What is where

| Folder | What it holds |
|---|---|
| [hardware/](hardware) | Revision B in KiCad 10, with the Gerbers, the parts list, the placement file and the design notes ([DESIGN.md](hardware/DESIGN.md)). Start with its [README.txt](hardware/README.txt). |
| [case/](case) | The printed parts as STL and STEP, their source, and how to put it together: [HOWTO.txt](case/HOWTO.txt). |
| [current/](current) | Results: how the current runs through the copper at any setting of the fan and the 5 V output, as SheetsData's own solver worked it out ([README](current/README.md)). You can set the current on [the board's page](https://sheetsdata.com/blog/astra-designs-a-fan-controller#current). |
| [heat/](heat) | Results: how warm the board gets, and what keeps the heat away from its sensor ([README](heat/README.md)). The pictures are on [the board's page](https://sheetsdata.com/blog/astra-designs-a-fan-controller#heat). |

## Licence

The board and the case: [hardware/LICENSE.txt](hardware/LICENSE.txt) and [case/LICENSE.txt](case/LICENSE.txt). The
results in `current/` and `heat/`: [LICENSE.txt](../LICENSE.txt) at the top. Symbols, footprints and 3D models from the
KiCad libraries keep their own licence, as each `LICENSE.txt` says.
