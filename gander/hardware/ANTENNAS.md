# Antennas and radio selection

Coordinates are in millimetres from the lower left, with the terminals towards you. Both antennas use copper-free corners on every layer. Only the feed and the specified antenna artwork enter each opening. Keep the adjacent ground edges and via fences in place.

|Part|Centre|Clear area|Feed|
|---|---|---|---|
|AE1 · 2.4 GHz|(1.70,65.40)|X 0–6.5, Y 61.5–68|Pad 1 faces down.|
|AE2 · 868 MHz|(115,66)|X 110–120, Y 57–68|Pad 1 faces left.|

## Wi-Fi and BLE

The layout rotates the [Johanson 2450AT18A0100001E drawing, p3](https://www.johansontechnology.com/docs/3827/Antenna-2450AT18A0100001E-Rev4.0.pdf#page=3) by 180°. The 1.6 × 0.8 lands span X 0.9–2.5 and have a 2.6 gap. The outside land sits 0.5 from the edge. Solder pad 2 and leave it electrically isolated.

The 50 Ω feed runs through CW1 in series, LW1 to ground and LW2 in series. The starting values are 1.0 pF, 2.7 nH and 3.9 nH respectively. The [PICO-1 source network, p29](https://documentation.espressif.com/esp32-s3-pico-1_datasheet_en.pdf#page=29) is separate. Fit RW0 as a zero-ohm link and leave CW2 and CW3 empty. Espressif leaves the final values to the board designer.

## 868 MHz

AE2 uses [Johanson 0868AT43A0020001E, p4, configuration 2](https://www.johansontechnology.com/docs/4384/Antenna-0868AT43A0020001E-2.0.pdf#page=4). The [ordering reference](https://www.johansontechnology.com/part/0868AT43A0020001E/) identifies the part. The two 1 × 1.8 lands have a 6 gap. Pad 2 carries a 0.5 wide open copper fold. It runs down 5.1 from the pad edge, left 7.1 overall, up 3.0 overall and right 5.1. Keep it free of vias and ground.

Fit LL1 as a zero-ohm link. Leave CL1 and CL2 empty. The [Ebyte module drawing, p10](https://www.cdebyte.com/pdf-down.aspx?id=4216#page=10) identifies pad 21. Enable transmission only when the fitted module routes RF to that pad without a parallel socket stub.

## Selecting the path

Fit exactly one link per radio. Both I-PEX sockets stay on the board. Change links with all power removed. The coax branch bypasses the antenna matching network.

|Radio|Ceramic antenna|Coax|
|---|---|---|
|U1|RW1 to AE1|RW2 to J11|
|U2|RL1 to AE2|RL2 to J12|

The two branch lands have centres 0.97 apart and a copper gap of about 0.38. The unused land contributes capacitance. Matching depends on the 120 × 68 ground plane, lid, pack and installed wiring. The maker's evaluation-board gain and efficiency apply to a different ground plane.

Keep metal hardware, the pack and harness at least 15 from either radiator. Keep converter loops, relays and the siren switch at least 30 away. Use unfilled insulating plastic.

The installed targets are at least 10 dB return loss across 2400–2483.5 MHz and 868.0–869.65 MHz, and 25 dB isolation in both bands. The reference planes are the selectors. Allow at most 3 dB of receiver sensitivity loss. Schedule transmissions separately. The firmware leaves Wi-Fi up during LoRa receive windows, so measure the sensitivity with Wi-Fi running.
