# Contributing

These boards are design examples: none of them has been built yet. So the most useful help is a report from someone who
builds, prints or flashes one, and every mistake someone finds in a design.

## Issues

Open an issue for a mistake, a question, or how your build went. The forms ask for the board, and the mistake form for
the folder too. For a mistake in a design, name the datasheet and the page that shows it, as the notes do.

A security problem in the firmware goes by email instead: see [SECURITY.md](SECURITY.md).

## Pull requests

- Keep each pull request to one change, and say why it is needed.
- Hardware: change the KiCad 10 project, not only the files made from it, and run the design rule and electrical rule
  checks before you send it.
- Firmware: build it and run its tests. The CO2 light's [README](co2-light/firmware/README.md) says how. For
  Fern and Gander, `build-report.txt` lists the commands.
- Case: change the source, `case.py` where there is one, together with the STL and STEP files made from it.
- Notes: plain, short sentences, with the datasheet page behind each value.

## The results in current/ and heat/

They were worked out by SheetsData's own solver, which is not part of this repository. If a result looks wrong, open an
issue and say what you expected, and why.

## Code of conduct

Everyone who takes part follows our [code of conduct](CODE_OF_CONDUCT.md).

## Licence

The `LICENSE.txt` in a folder says what you may do with its files, and [LICENSE.txt](LICENSE.txt) at the top covers the
rest.
