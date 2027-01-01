# The current through Fern, awake and asleep

How the battery's current gets through the copper of Fern, revision C, on the way there and back. It is calculated from
the KiCad board with the open [board solvers](https://github.com/octoco-ltd/board-solvers). The question and the answers
are in [hardware/solver/](../hardware/solver), so you can ask again or change something. The board is a design example and
hasn't been built yet. AI can make mistakes: use these results at your own risk ([LICENSE.txt](../../LICENSE.txt)).

The page https://sheetsdata.com/blog/astra-designs-a-plant-monitor has a picture of the current that you can play with.

## What flows

One report, as the design notes estimate it:

| Fern | Seconds | Current | Out of the battery |
|---|---|---|---|
| starts and reads its sensors | 0.56 | 35 mA | 20 mA·s |
| is on the Wi-Fi | 1.25 | 100 mA | 125 mA·s |
| sends, in short bursts | 0.10 | 345 mA | 34.5 mA·s |
| flashes its light once | 0.05 | 30 mA | 1.5 mA·s |
| **awake, together** | **1.96** | | **181 mA·s** |
| sleeps | the rest of 15 minutes | 0.064 mA | 58 mA·s |

One report costs as much as 47 minutes of sleep. With 700 mAh to spend, the battery lasts
700 / (24 x (0.064 + 181 / seconds between two reports)) days. The 15 minutes are fixed in the firmware. The other rows
show what another interval would do to the battery:

| A report every | The battery lasts |
|---|---|
| 1 minute | 9 days |
| 5 minutes | 44 days |
| 15 minutes | 110 days |
| 30 minutes | 177 days |
| 60 minutes | 255 days |

## What the copper takes

While Fern sends, at 345 mA, 8.5 mV get lost between the battery's plug and the radio, there and back. In revision B it
was 20 mV. The parts on the way take more: Q1 29 mV and the regulator at least 100 mV.

| Way | Lost in the copper at 345 mA |
|---|---|
| RAW, from the battery's plug to Q1 | 0.6 mV |
| BAT, from Q1 to the regulator | 2.7 mV |
| 3.3 V, from the regulator to the module | 4.5 mV |
| ground, from the module to the plug | 0.7 mV |

## What is simplified

- The seconds and the currents are the design's assumptions. A real Wi-Fi can take longer.
- All current is drawn into the radio module. In truth a little of it goes to the sensors, the soil probe and the light.
- Copper is 35 µm thick, at 20 °C. The wall of a via is 18 µm thick.
