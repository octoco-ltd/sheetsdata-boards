# CO2 light

![The CO2 light](../pictures/co2-light-cover.webp)

A desk light that goes from green to red as the air gets stale. Its files call it the air dial. How it was made:
https://sheetsdata.com/blog/claude-designs-a-co2-light

Claude designed it and its case, and other Claude sessions reviewed it. **It hasn't been built yet.** The firmware
compiles and its rules are tested on a computer, but it hasn't run on a board. AI can make mistakes: use it at your own
risk.

The [hardware loop](../loop-log/CO2-LIGHT-LOOP.md) shows the measurements to make on the first board, including a simulated dip below the radio regulator’s input limit.

## What is where

| Folder | What it holds |
|---|---|
| [hardware/](hardware) | Revision 0.6 in KiCad 10, with the parts list and their alternatives, the design notes ([NOTES.md](hardware/NOTES.md)), the sums behind them as scripts in `calc/`, and the checks in `reports/`. Start with its [README.txt](hardware/README.txt). The Gerbers and the placement file are not in this repository. |
| [firmware/](firmware) | The source, the tests, and how to build and load it: [README](firmware/README.md). |
| [case/](case) | The printed parts as STL, 3MF and STEP, and how to put it together: [README](case/README.md). |
| [current/](current) | Results: how the current of the 21 lights runs through the copper at every CO2 level, as SheetsData's own solver worked it out ([README](current/README.md)). You can make the air worse on [the board's page](https://sheetsdata.com/blog/claude-designs-a-co2-light#current). |

## Licence

The board, the case and the firmware: [hardware/LICENSE.txt](hardware/LICENSE.txt), [case/LICENSE.txt](case/LICENSE.txt)
and [firmware/LICENSE.txt](firmware/LICENSE.txt), all the same terms. The results in `current/`:
[LICENSE.txt](../LICENSE.txt) at the top. Symbols, footprints and 3D models from the KiCad libraries keep their own
licence, as each `LICENSE.txt` says.
