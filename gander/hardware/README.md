Design example, not built yet.

# Gander · Rev B

Gander supervises eight indoor alarm loops. It uses Wi-Fi and an 868 MHz radio. It runs from USB-C or an isolated 12 V adapter. A protected two-cell pack supplies backup power. Read [the operating limits](REQUIREMENTS.md) before choosing a supply or pack. Keep mains off every terminal. The 12 V input takes direct current only. The transformer of an old panel gives alternating current: the input stays shut for it, and the setup page says so.

## Open the design

Open `Gander.kicad_pro` in KiCad 10. Keep the local libraries and models beside the project. [Gander.pdf](Gander.pdf) contains all nine schematic sheets.

[DESIGN](DESIGN.md) explains the circuits. [POWER](POWER.md) gives the supply and battery limits. [ZONES](ZONES.md) shows the detector wiring. [ANTENNAS](ANTENNAS.md) covers radio selection and tuning.

[LAYOUT](LAYOUT.md) describes the board, and [solver/](solver) what its copper does. [CASE-INTERFACE](CASE-INTERFACE.md) gives the enclosure and harness dimensions. [FIRMWARE](FIRMWARE.md) describes the pins, registers and alarm behaviour. The case and the firmware are packages of their own.

## Order and assemble

1. Zip the contents of `gerbers/` together. Include both drill files. Follow [LAYOUT](LAYOUT.md) for the four-layer stack, impedance, rails and via tenting.
2. Upload [BOM.csv](BOM.csv) and [CPL.csv](CPL.csv) together. Check in the assembler’s preview that every part sits the right way round: [PIN1.csv](PIN1.csv) and [assembly.pdf](assembly.pdf) say where each pin 1 is. Leave CL1, CL2, CW2, CW3, RL2 and RW2 empty.
3. Use the supplied front paste layer. Reflow J10 and solder its four shell tabs. Fit J1–J9, J13, J14 and SW2 by hand or order through-hole assembly. Seat the headers squarely.
4. A board house doesn't make a single board. Five bare ones and two assembled ones are usual. [LAYOUT](LAYOUT.md) has a table for the order form.
5. Order the loose parts below separately. The table gives quantities for one installation. The pack, supply, siren, cables and tools are in HOWTO.txt of the case package.

|Use|Part|Quantity|
|---|---|---:|
|J1–J4|KF2EDGKN-3.5-4P|4|
|J5, the 12 V supply|KF2EDGKN-3.5-3P|1|
|J6–J9|KF2EDGKN-3.5-2P|4|
|J13, 0.33–0.82 mm² wire (22–18 AWG)|VHR-2N-BK housing and SVH-21T-P1.1 contacts|1 housing, 2 contacts|
|J14|PHR-2 housing and SPH-002T-P0.5S contacts|1 housing, 2 contacts|
|Pack sensor|NTCLE100E3103JB0|1|
|Detectors|Resistors with wires, 0.25 W, 1%: 2.2 kΩ and 6.8 kΩ|8 of each|
|Siren|Resistors with wires, 0.25 W, 1%: 1 kΩ|2|
|Wall sensor|Magnet, 10 mm wide and 3 mm thick, N35|1|

Disconnect all power before wiring. Fit both resistors at each detector and the two 1 kΩ resistors at the siren. Attach the insulated temperature bead to the pack. Check pack polarity with a meter. J13 pin 1 is positive. Keep mains away from every terminal.

Licence and credits: [LICENSE.txt](LICENSE.txt)
