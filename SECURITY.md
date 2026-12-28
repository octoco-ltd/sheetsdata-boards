# Security

Gander, Fern and the CO2 light run firmware that uses Wi-Fi, and Gander also LoRa. Gander is an alarm controller, so a
way to get into one of them, or to keep Gander from raising an alarm, matters even on a design example.

## How to report

Email support@sheetsdata.com. Say which board and firmware version it concerns, what you found, and how to repeat it.
Please don't open a public issue for it before we have answered.

## What this covers

- The firmware in each board's `firmware/` folder, with `provision.py` for Fern and Gander.
- Gander's LoRaWAN decoder, [gander/firmware/lorawan-decoder.js](gander/firmware/lorawan-decoder.js).

Problems in RadioLib, which Gander's firmware bundles, go to RadioLib. See its
[security policy](gander/firmware/components/RadioLib/SECURITY.md).

Only the latest version on `main` is looked after. None of the boards has been built yet. A mistake in the electronics
that isn't about security is welcome as a normal issue: see [CONTRIBUTING.md](CONTRIBUTING.md).
